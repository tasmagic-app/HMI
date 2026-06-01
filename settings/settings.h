#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * settings.h — Non-Volatile Settings Storage
 *
 * Uses the last 4 KB sector of RP2350 internal Flash.
 * Flash is erased to 0xFF, written with 32-bit words.
 * A magic number + CRC16 protect against corruption.
 *
 * On boot:
 *   1. Read flash sector at NVS_FLASH_OFFSET.
 *   2. Check magic == NVS_MAGIC and CRC16 valid.
 *   3. If valid → load into RAM copy.
 *   4. If invalid → apply factory defaults, mark dirty.
 *
 * On save (settings_save()):
 *   1. Erase 4 KB sector.
 *   2. Compute CRC16 over settings struct.
 *   3. Program flash with header + struct.
 */

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Persistent settings structure ───────────────────────────── */

typedef struct __attribute__((packed)) {
    /* Display */
    uint8_t  contrast;          /* LCD contrast  0-63              */
    uint8_t  backlight;         /* future backlight 0-100          */

    /* Machine */
    uint8_t  machine_type;      /* 0=MILL 1=LASER                  */
    uint8_t  units;             /* 0=MM   1=INCH                   */

    /* Mill defaults */
    float    mill_feed;
    uint16_t mill_spindle_rpm;
    uint8_t  mill_tool;

    /* Laser defaults */
    float    laser_feed;
    uint16_t laser_power;
    uint8_t  laser_dynamic;     /* 0=M3 1=M4                       */

    /* CNC comms */
    uint32_t cnc_baud;          /* stored but informational only   */

    /* Work coordinate offset (G54) stored in HMI for display only */
    float    wco_x, wco_y, wco_z;

    /* UI */
    uint8_t  last_screen;       /* screen to restore on boot        */
    uint8_t  jog_step_idx;      /* last jog step index 0-3          */

    /* Padding to 64-byte alignment */
    uint8_t  _pad[2];
} hmi_settings_t;

/* ── API ──────────────────────────────────────────────────────── */

/* Load from Flash (or apply defaults on first boot / corruption) */
void settings_init(void);

/* Get pointer to live RAM copy */
hmi_settings_t *settings_get(void);

/* Write RAM copy to Flash (erases + programs) */
hmi_err_t settings_save(void);

/* Reset to factory defaults (does NOT save automatically) */
void settings_reset(void);

/* Convenience setters that mark dirty */
void settings_set_contrast(uint8_t v);
void settings_set_machine_type(uint8_t t);
void settings_set_units(uint8_t u);
void settings_set_mill_feed(float f);
void settings_set_mill_spindle(uint16_t rpm);
void settings_set_laser_feed(float f);
void settings_set_laser_power(uint16_t pw);
void settings_set_wco(float x, float y, float z);
void settings_set_jog_step(uint8_t idx);

#ifdef __cplusplus
}
#endif
