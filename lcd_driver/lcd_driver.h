/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * 
 * lcd_driver.h — LMG7400PLFC Single-CS Driver
 * 240×128 monochrome LCD with 1/128 duty
 */

#ifndef __LCD_DRIVER_H__
#define __LCD_DRIVER_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ──────────────────────────────────────────────────
 *  HD61830 DISPLAY CONTROLLER COMMANDS
 * ────────────────────────────────────────────────── */

/* System set */
#define HD_CMD_SYSTEM_SET       0x40  /* Sets duty, bias, ADC direction */
#define HD_CMD_DUTY_128         0x4E  /* Duty = 1/128 (for 128-row display) */

/* Power control */
#define HD_CMD_POWER_CTRL       0x28  /* Booster on, regulator on, follower on */

/* Display ON/OFF */
#define HD_CMD_DISP_ON          0xAF
#define HD_CMD_DISP_OFF         0xAE

/* Page address (Y) */
#define HD_CMD_SET_PAGE(p)      (0xB0 | ((p) & 0x0F))

/* Column address (X) — split into MSB and LSB */
#define HD_CMD_SET_COLUMN_LSB(c) (0x00 | ((c) & 0x0F))
#define HD_CMD_SET_COLUMN_MSB(c) (0x10 | (((c) >> 4) & 0x0F))

/* Display start line */
#define HD_CMD_SET_START_LINE(l) (0xC0 | ((l) & 0x3F))

/* Contrast (electronic volume) */
#define HD_CMD_SET_CONTRAST_EV1 0x81
#define HD_CMD_SET_CONTRAST_EV2(v) ((v) & 0x3F)  /* 0–63 */

/* Read/Modify/Write */
#define HD_CMD_RMW              0xE0
#define HD_CMD_RMW_END          0xEE

/* Status read (busy flag, etc.) */
#define HD_STATUS_BUSY          0x80
#define HD_STATUS_ADC           0x40
#define HD_STATUS_ON_OFF        0x20

/* ──────────────────────────────────────────────
 *  Driver API
 * ────────────────────────────────────────────── */

/**
 * lcd_init() — Initialize GPIO, timing, controller
 * - Sets up data bus (D0–D7)
 * - Sets up control pins (RS, RW, E, CS, RST)
 * - Performs hardware reset
 * - Sends initialization commands
 */
void lcd_init(void);

/**
 * lcd_flush() — Write entire framebuffer to LCD
 * @fb: pointer to 3840-byte framebuffer
 *      Layout: [page0_0..239][page1_0..239]...[page15_0..239]
 * 
 * Pages are rows of 8 pixels stacked vertically.
 * Page 0 = rows 0–7, Page 1 = rows 8–15, etc.
 */
void lcd_flush(const uint8_t *fb);

/**
 * lcd_write_cmd() — Send command to controller
 * @cmd: command byte
 */
void lcd_write_cmd(uint8_t cmd);

/**
 * lcd_write_data() — Send data byte to current address
 * @data: byte to write
 */
void lcd_write_data(uint8_t data);

/**
 * lcd_read_status() — Read controller status
 * @return: status byte (bit 7 = busy, bit 6 = ADC, bit 5 = on/off)
 */
uint8_t lcd_read_status(void);

/**
 * lcd_set_page() — Set current page (Y address)
 * @page: 0–15
 */
void lcd_set_page(uint8_t page);

/**
 * lcd_set_column() — Set current column (X address)
 * @col: 0–239
 */
void lcd_set_column(uint16_t col);

/**
 * lcd_set_contrast() — Adjust display contrast
 * @level: 0–63 (0 = minimum, 63 = maximum)
 */
void lcd_set_contrast(uint8_t level);

/**
 * lcd_display_on() — Turn display on
 */
void lcd_display_on(void);

/**
 * lcd_display_off() — Turn display off
 */
void lcd_display_off(void);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_DRIVER_H__ */