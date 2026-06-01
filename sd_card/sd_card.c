/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * sd_card.c — SPI SD/MMC Block Driver
 *
 * Protocol summary:
 *   1. Init at 400 kHz, send ≥74 clocks with CS high, then CMD0 → idle.
 *   2. CMD8 → SD v2 probe. ACMD41(HCS=1) → SDHC or SD2. CMD1 → MMC/SD1.
 *   3. If SDHC: CMD58 reads OCR to confirm CCS=1 (block addressing).
 *   4. Raise SPI to SD_BAUD_FAST.
 *   5. CMD16 (SET_BLOCKLEN 512) for SD v1.
 *   6. CMD17/CMD18 for single/multi-block read; CMD24/CMD25 for write.
 *
 * All SPI transfers: MSB first, CPOL=0, CPHA=0 (SPI mode 0).
 */

#include "sd_card.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include <string.h>

/* ── SPI helpers ──────────────────────────────────────────────── */

static inline void _cs_low(void)  { gpio_put(SD_CS, 0); }
static inline void _cs_high(void) { gpio_put(SD_CS, 1); }

static inline uint8_t _spi_byte(uint8_t tx) {
    uint8_t rx;
    spi_write_read_blocking(SD_SPI_ID, &tx, &rx, 1);
    return rx;
}

static void _spi_buf(const uint8_t *tx, uint8_t *rx, size_t n) {
    if (rx)
        spi_write_read_blocking(SD_SPI_ID, tx, rx, n);
    else
        spi_write_blocking(SD_SPI_ID, tx, n);
}

static void _spi_read_buf(uint8_t *rx, size_t n) {
    /* send 0xFF dummy bytes while receiving */
    static const uint8_t FF = 0xFF;
    for (size_t i = 0; i < n; i++) {
        spi_write_read_blocking(SD_SPI_ID, &FF, &rx[i], 1);
    }
}

/* Wait until card releases DO line (R1 != 0xFF) */
static uint8_t _wait_ready(uint32_t timeout_ms) {
    uint32_t start = to_ms_since_boot(get_absolute_time());
    uint8_t r;
    do {
        r = _spi_byte(0xFF);
        if (r != 0xFF) return r;
    } while ((to_ms_since_boot(get_absolute_time()) - start) < timeout_ms);
    return 0xFF;  /* timeout */
}

/* Wait for card to signal data token 0xFE */
static bool _wait_token(uint32_t timeout_ms) {
    uint32_t start = to_ms_since_boot(get_absolute_time());
    uint8_t b;
    do {
        b = _spi_byte(0xFF);
        if (b == 0xFE) return true;
    } while ((to_ms_since_boot(get_absolute_time()) - start) < timeout_ms);
    return false;
}

/* ── SD command ───────────────────────────────────────────────── */

/* Send CMD and return R1 response byte */
static uint8_t _cmd(uint8_t cmd, uint32_t arg) {
    /* CMD frame: 0 1 [cmd6] [arg32] [crc7 1] */
    uint8_t frame[6];
    frame[0] = (uint8_t)(0x40 | cmd);
    frame[1] = (uint8_t)(arg >> 24);
    frame[2] = (uint8_t)(arg >> 16);
    frame[3] = (uint8_t)(arg >>  8);
    frame[4] = (uint8_t)(arg      );
    /* CRC7 needed for CMD0 and CMD8 only; otherwise 0x01 dummy */
    if      (cmd ==  0) frame[5] = 0x95;
    else if (cmd ==  8) frame[5] = 0x87;
    else                frame[5] = 0x01;

    /* Deselect + 1 byte gap, then select */
    _cs_high(); _spi_byte(0xFF);
    _cs_low();

    _spi_buf(frame, NULL, 6);

    /* Skip up to 8 bytes for response */
    uint8_t r = 0xFF;
    for (int i = 0; i < 8; i++) {
        r = _spi_byte(0xFF);
        if (!(r & 0x80)) break;
    }
    return r;
}

/* Send ACMD (CMD55 prefix + cmd) */
static uint8_t _acmd(uint8_t cmd, uint32_t arg) {
    _cmd(55, 0);
    return _cmd(cmd, arg);
}

/* Read 4-byte R3/R7 response (after R1 already received) */
static void _read_r7(uint8_t *buf4) {
    for (int i = 0; i < 4; i++) buf4[i] = _spi_byte(0xFF);
}

/* ── State ────────────────────────────────────────────────────── */

static sd_card_type_t _type     = SD_CARD_NONE;
static uint32_t       _capacity = 0;   /* in 512-byte blocks */

/* ── CSD capacity parser ──────────────────────────────────────── */

static uint32_t _parse_csd_capacity(const uint8_t *csd) {
    if ((csd[0] >> 6) == 1) {
        /* CSD v2 (SDHC): C_SIZE at bits 69:48 */
        uint32_t c_size = (((uint32_t)(csd[7] & 0x3F)) << 16) |
                          ((uint32_t)csd[8] << 8) |
                           (uint32_t)csd[9];
        return (c_size + 1) * 1024u;
    } else {
        /* CSD v1 */
        uint16_t c_size = (uint16_t)(((csd[6] & 0x03) << 10) |
                                      (csd[7] << 2) |
                                     ((csd[8] >> 6) & 0x03));
        uint8_t  c_mult = (uint8_t)(((csd[9] & 0x03) << 1) |
                                     ((csd[10] >> 7) & 0x01));
        uint8_t  bl_len = (uint8_t)(csd[5] & 0x0F);
        return (uint32_t)(c_size + 1) *
               (uint32_t)(1u << (c_mult + 2)) *
               (uint32_t)(1u << bl_len) / 512u;
    }
}

/* ── Public API ───────────────────────────────────────────────── */

bool sd_present(void) {
#ifdef SD_DETECT
    return gpio_get(SD_DETECT) == 0;  /* active LOW */
#else
    return true;
#endif
}

sd_card_type_t sd_init(void) {
    _type     = SD_CARD_NONE;
    _capacity = 0;

    /* ── SPI init at 400 kHz ── */
    spi_init(SD_SPI_ID, SD_BAUD_INIT);
    spi_set_format(SD_SPI_ID, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    gpio_set_function(SD_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(SD_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SD_MISO, GPIO_FUNC_SPI);

    gpio_init(SD_CS);
    gpio_set_dir(SD_CS, GPIO_OUT);
    gpio_put(SD_CS, 1);

#ifdef SD_DETECT
    gpio_init(SD_DETECT);
    gpio_set_dir(SD_DETECT, GPIO_IN);
    gpio_pull_up(SD_DETECT);
#endif

    /* MISO pull-up for open-drain compatibility */
    gpio_pull_up(SD_MISO);

    sleep_ms(10);

    /* ── Send ≥74 clocks with CS high ── */
    _cs_high();
    for (int i = 0; i < 10; i++) _spi_byte(0xFF);

    /* ── CMD0: reset to SPI idle ── */
    uint32_t start = to_ms_since_boot(get_absolute_time());
    uint8_t r;
    do {
        r = _cmd(0, 0);
        if ((to_ms_since_boot(get_absolute_time()) - start) > 2000) {
            _cs_high();
            _type = SD_CARD_ERROR;
            return SD_CARD_ERROR;
        }
    } while (r != 0x01);

    /* ── CMD8: SD v2 probe (voltage range 2.7-3.6 V, check pattern 0xAA) ── */
    bool is_v2 = false;
    r = _cmd(8, 0x000001AAu);
    if (r == 0x01) {
        uint8_t r7[4];
        _read_r7(r7);
        if (r7[3] == 0xAA) is_v2 = true;
    }
    _cs_high(); _spi_byte(0xFF);

    /* ── ACMD41: bring out of idle ── */
    start = to_ms_since_boot(get_absolute_time());
    do {
        r = _acmd(41, is_v2 ? 0x40000000u : 0u);
        _cs_high(); _spi_byte(0xFF);
        if ((to_ms_since_boot(get_absolute_time()) - start) > 3000) {
            _type = SD_CARD_ERROR;
            return SD_CARD_ERROR;
        }
    } while (r != 0x00);

    /* ── CMD58: read OCR → check CCS for SDHC ── */
    if (is_v2) {
        r = _cmd(58, 0);
        uint8_t ocr[4];
        _read_r7(ocr);
        _cs_high(); _spi_byte(0xFF);
        _type = (ocr[0] & 0x40) ? SD_CARD_SDHC : SD_CARD_SD2;
    } else {
        _type = SD_CARD_SD1;
        /* CMD16: set block length 512 for SD v1 */
        _cmd(16, 512);
        _cs_high(); _spi_byte(0xFF);
    }

    /* ── CMD9: read CSD to get capacity ── */
    r = _cmd(9, 0);
    if (r == 0x00 && _wait_token(200)) {
        uint8_t csd[16];
        _spi_read_buf(csd, 16);
        _spi_byte(0xFF); _spi_byte(0xFF); /* discard CRC */
        _capacity = _parse_csd_capacity(csd);
    }
    _cs_high(); _spi_byte(0xFF);

    /* ── Switch to fast SPI ── */
    spi_set_baudrate(SD_SPI_ID, SD_BAUD_FAST);

    return _type;
}

hmi_err_t sd_read_blocks(uint32_t lba, uint8_t *buf, uint32_t n) {
    if (_type == SD_CARD_NONE || _type == SD_CARD_ERROR) return HMI_ERR_SD;

    uint32_t addr = (_type == SD_CARD_SDHC || _type == SD_CARD_SD2)
                    ? lba : lba * 512u;

    uint8_t r;
    if (n == 1) {
        r = _cmd(17, addr);                 /* CMD17: single block read */
        if (r != 0x00) { _cs_high(); return HMI_ERR_SD; }
        if (!_wait_token(500))  { _cs_high(); return HMI_ERR_TIMEOUT; }
        _spi_read_buf(buf, 512);
        _spi_byte(0xFF); _spi_byte(0xFF);   /* CRC */
    } else {
        r = _cmd(18, addr);                 /* CMD18: multi-block read */
        if (r != 0x00) { _cs_high(); return HMI_ERR_SD; }
        for (uint32_t i = 0; i < n; i++) {
            if (!_wait_token(500)) { _cs_high(); return HMI_ERR_TIMEOUT; }
            _spi_read_buf(buf + i * 512, 512);
            _spi_byte(0xFF); _spi_byte(0xFF);
        }
        _cmd(12, 0);                        /* CMD12: stop transmission */
        _wait_ready(200);
    }
    _cs_high(); _spi_byte(0xFF);
    return HMI_OK;
}

hmi_err_t sd_write_blocks(uint32_t lba, const uint8_t *buf, uint32_t n) {
    if (_type == SD_CARD_NONE || _type == SD_CARD_ERROR) return HMI_ERR_SD;

    uint32_t addr = (_type == SD_CARD_SDHC || _type == SD_CARD_SD2)
                    ? lba : lba * 512u;

    uint8_t r;
    if (n == 1) {
        r = _cmd(24, addr);
        if (r != 0x00) { _cs_high(); return HMI_ERR_SD; }
        _spi_byte(0xFF);
        _spi_byte(0xFE);                    /* data token */
        _spi_buf(buf, NULL, 512);
        _spi_byte(0xFF); _spi_byte(0xFF);   /* dummy CRC */
        uint8_t resp = _spi_byte(0xFF);
        if ((resp & 0x1F) != 0x05) { _cs_high(); return HMI_ERR_SD; }
        _wait_ready(500);
    } else {
        /* Pre-erase via ACMD23 for speed */
        _acmd(23, n);
        _cs_high(); _spi_byte(0xFF);

        r = _cmd(25, addr);
        if (r != 0x00) { _cs_high(); return HMI_ERR_SD; }

        for (uint32_t i = 0; i < n; i++) {
            _spi_byte(0xFF);
            _spi_byte(0xFC);                /* multi-block data token */
            _spi_buf(buf + i * 512, NULL, 512);
            _spi_byte(0xFF); _spi_byte(0xFF);
            uint8_t resp = _spi_byte(0xFF);
            if ((resp & 0x1F) != 0x05) { _cs_high(); return HMI_ERR_SD; }
            _wait_ready(500);
        }
        /* Stop token */
        _spi_byte(0xFD);
        _spi_byte(0xFF);
        _wait_ready(500);
    }
    _cs_high(); _spi_byte(0xFF);
    return HMI_OK;
}

uint32_t       sd_capacity_blocks(void) { return _capacity; }
sd_card_type_t sd_get_type(void)        { return _type;     }
