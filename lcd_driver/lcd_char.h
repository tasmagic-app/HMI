/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * 
 * lcd_char.h — Character LCD Driver Interface
 * 
 * Supports HD44780 and ST7920 character displays (16x2, 20x4)
 * Parallel 8-bit or 4-bit interface
 */

#ifndef __LCD_CHAR_H__
#define __LCD_CHAR_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ────────────────────────────────────────────────────────────
 * Character LCD Public API
 * ───────────────────────────────────────────────────────────── */

/**
 * lcd_init() - Initialize character LCD
 * - Sets up GPIO pins for data and control
 * - Sends initialization sequence to controller
 * - Clears display
 */
void lcd_init(void);

/**
 * lcd_display_on() - Turn display on
 */
void lcd_display_on(void);

/**
 * lcd_display_off() - Turn display off
 */
void lcd_display_off(void);

/**
 * lcd_clear() - Clear display and return cursor to home
 */
void lcd_clear(void);

/**
 * lcd_set_cursor() - Position cursor at row, col
 * @row: 0 to (LCD_CHAR_ROWS - 1)
 * @col: 0 to (LCD_CHAR_COLS - 1)
 */
void lcd_set_cursor(uint8_t row, uint8_t col);

/**
 * lcd_write_char() - Write a single character at current cursor position
 * @ch: ASCII character
 */
void lcd_write_char(char ch);

/**
 * lcd_write_string() - Write a null-terminated string
 * @str: pointer to string
 */
void lcd_write_string(const char *str);

/**
 * lcd_write_bytes() - Write raw data bytes (custom characters, etc.)
 * @data: pointer to data
 * @len: number of bytes
 */
void lcd_write_bytes(const uint8_t *data, uint16_t len);

/**
 * lcd_set_contrast() - Set display contrast (if supported)
 * @level: 0-15 (implementation-dependent)
 */
void lcd_set_contrast(uint8_t level);

/**
 * lcd_create_char() - Define a custom character
 * @pos: 0-7 (character memory positions)
 * @bitmap: pointer to 8-byte bitmap defining the character
 */
void lcd_create_char(uint8_t pos, const uint8_t *bitmap);

/**
 * lcd_write_cmd() - Send raw command byte (low-level)
 * @cmd: command byte
 */
void lcd_write_cmd(uint8_t cmd);

/**
 * lcd_read_status() - Read busy flag and address counter
 * @return: status byte (bit 7 = busy flag)
 */
uint8_t lcd_read_status(void);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_CHAR_H__ */
