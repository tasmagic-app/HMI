/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * settings.c — NVS Persistent Settings (RP2350 Internal Flash)
 *
 * Flash layout at NVS_FLASH_OFFSET (last 4 KB):
 *   [0..3]   magic  (NVS_MAGIC = 0xC5A31E2B)
 *   [4..5]   crc16  (over bytes [6..6+sizeof(hmi_settings_t)])
 *   [6..]    hmi_settings_t
 *
 * RP2350 Flash write rules:
 *   - Must disable interrupts during flash_range_erase/program.
 *   - Code executed during flash write must reside in RAM.
 *   - Erase granularity = 4096 bytes; program granularity = 256 bytes.
 *
 * Core 1 must NOT be accessing Flash during save.
 * We use multicore_lockout_start/end to pause Core 1.
 */

#include "settings.h"
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include <string.h>

/* Flash XIP base address (RP2350 internal flash appears at 0x10000000) */
#define FLASH_BASE  0x10000000u

/* ── CRC16 (CCITT-FALSE) ─────────────────────────────────────── */

static uint16_t _crc16(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= ((uint16_t)data[i] << 8);
        for (int b = 0; b < 8; b++) {
            if (crc & 0x8000) crc = (uint16_t)((crc << 1) ^ 0x1021);
            else              crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

/* ── Flash page buffer ───────────────────────────────────────── */

#define HDR_MAGIC_OFF  0
#define HDR_CRC_OFF    4
#define HDR_DATA_OFF   6
#define HDR_TOTAL      (HDR_DATA_OFF + sizeof(hmi_settings_t))

/* ── Factory defaults ────────────────────────────────────────── */

static const hmi_settings_t _defaults = {
    .contrast        = 32,
    .backlight       = 100,
    .machine_type    = 0,     /* MILL */
    .units           = 0,     /* MM   */
    .mill_feed       = 600.0f,
    .mill_spindle_rpm = 12000,
    .mill_tool       = 1,
    .laser_feed      = 3000.0f,
    .laser_power     = 500,
    .laser_dynamic   = 0,
    .cnc_baud        = CNC_BAUD,
    .wco_x           = 0.0f,
    .wco_y           = 0.0f,
    .wco_z           = 0.0f,
    .last_screen     = 0,
    .jog_step_idx    = 1,
};

/* ── RAM copy ────────────────────────────────────────────────── */

static hmi_settings_t _ram;

/* ── Public API ──────────────────────────────────────────────── */

void settings_init(void) {
    /* Read flash */
    const uint8_t *flash = (const uint8_t *)(FLASH_BASE + NVS_FLASH_OFFSET);

    uint32_t magic = ((uint32_t)flash[0]       |
                      ((uint32_t)flash[1] << 8) |
                      ((uint32_t)flash[2] << 16)|
                      ((uint32_t)flash[3] << 24));

    uint16_t stored_crc = (uint16_t)(flash[4] | ((uint16_t)flash[5] << 8));
    uint16_t calc_crc   = _crc16(flash + HDR_DATA_OFF, sizeof(hmi_settings_t));

    if (magic == NVS_MAGIC && stored_crc == calc_crc) {
        memcpy(&_ram, flash + HDR_DATA_OFF, sizeof(hmi_settings_t));
    } else {
        /* First boot or corruption — use defaults */
        _ram = _defaults;
    }
}

hmi_settings_t *settings_get(void) { return &_ram; }

hmi_err_t settings_save(void) {
    /* Build page buffer */
    static uint8_t _page[NVS_SECTOR_SIZE] __attribute__((aligned(4)));
    memset(_page, 0xFF, sizeof(_page));

    /* Magic */
    _page[0] = (uint8_t)(NVS_MAGIC);
    _page[1] = (uint8_t)(NVS_MAGIC >> 8);
    _page[2] = (uint8_t)(NVS_MAGIC >> 16);
    _page[3] = (uint8_t)(NVS_MAGIC >> 24);

    /* Settings data */
    memcpy(_page + HDR_DATA_OFF, &_ram, sizeof(hmi_settings_t));

    /* CRC over data */
    uint16_t crc = _crc16(_page + HDR_DATA_OFF, sizeof(hmi_settings_t));
    _page[4] = (uint8_t)(crc);
    _page[5] = (uint8_t)(crc >> 8);

    /* Pause Core 1 to prevent Flash XIP conflicts */
    multicore_lockout_start_blocking();

    uint32_t irq_state = save_and_disable_interrupts();
    flash_range_erase(NVS_FLASH_OFFSET, NVS_SECTOR_SIZE);
    flash_range_program(NVS_FLASH_OFFSET, _page, NVS_SECTOR_SIZE);
    restore_interrupts(irq_state);

    multicore_lockout_end_blocking();

    return HMI_OK;
}

void settings_reset(void) { _ram = _defaults; }

/* ── Convenience setters ─────────────────────────────────────── */

void settings_set_contrast(uint8_t v)        { _ram.contrast     = v > 63 ? 63 : v; }
void settings_set_machine_type(uint8_t t)    { _ram.machine_type = t & 1; }
void settings_set_units(uint8_t u)           { _ram.units        = u & 1; }
void settings_set_mill_feed(float f)         { _ram.mill_feed    = f; }
void settings_set_mill_spindle(uint16_t rpm) { _ram.mill_spindle_rpm = rpm; }
void settings_set_laser_feed(float f)        { _ram.laser_feed   = f; }
void settings_set_laser_power(uint16_t pw)   { _ram.laser_power  = pw; }
void settings_set_jog_step(uint8_t idx)      { _ram.jog_step_idx = idx; }

void settings_set_wco(float x, float y, float z) {
    _ram.wco_x = x;
    _ram.wco_y = y;
    _ram.wco_z = z;
}
