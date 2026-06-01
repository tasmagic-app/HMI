#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * sd_card.h — SPI SD/MMC Card Driver
 *
 * Supports SD v1 (byte addr), SDHC/SDXC v2 (block addr) via SPI mode.
 * Block size fixed at 512 bytes.
 * FatFs diskio bridge: diskio.c in src/fatfs/
 */
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SD_CARD_NONE  = 0,
    SD_CARD_SD1   = 1,   /* Standard capacity, byte addressing  */
    SD_CARD_SD2   = 2,   /* Standard capacity v2, block addr    */
    SD_CARD_SDHC  = 3,   /* High/Extended capacity, block addr  */
    SD_CARD_ERROR = 4,
} sd_card_type_t;

/* Init SPI bus and card — returns card type */
sd_card_type_t sd_init(void);

/* True if card-detect pin active (or no detect pin → assume present) */
bool sd_present(void);

/* Read/write 512-byte blocks */
hmi_err_t sd_read_blocks (uint32_t lba,       uint8_t *buf, uint32_t n);
hmi_err_t sd_write_blocks(uint32_t lba, const uint8_t *buf, uint32_t n);

/* Card capacity in 512-byte blocks (0 on error) */
uint32_t sd_capacity_blocks(void);

sd_card_type_t sd_get_type(void);

#ifdef __cplusplus
}
#endif
