/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * 
 * lcd_hd44780_i2c.c — HD44780 Character LCD Driver (I2C via PCF8574)
 * 
 * Supports: 16x2, 20x4 character displays via I2C I/O expander
 * Interface: I2C (2-wire: SDA, SCL) connected to PCF8574 8-bit I/O expander
 * 
 * PCF8574 Pinout (8 I/O pins):
 * P0-P3: Data pins D4-D7 (4-bit mode)
 * P4:    Enable (E)
 * P5:    Read/Write (RW)
 * P6:    Register Select (RS)
 * P7:    Backlight control (optional, active high)
 */

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "include/lcd_config.h"

/* Only compile this file if HD44780 I2C is selected */
#if defined(LCD_TYPE_HD44780_I2C)

#include "lcd_char.h"
#include <string.h>

/* ────────────────────────────────────────────────────────────
 * HD44780 Commands
 * ───────────────────────────────────────────────────────────── */

#define HD44780_CLEAR           0x01
#define HD44780_HOME            0x02
#define HD44780_ENTRY_MODE      0x04
#define HD44780_DISPLAY_CTRL    0x08
#define HD44780_SHIFT           0x10
#define HD44780_FUNC_SET        0x20
#define HD44780_CGRAM_ADDR      0x40
#define HD44780_DDRAM_ADDR      0x80

/* Entry mode bits */
#define ENTRY_INCREMENT         0x02
#define ENTRY_SHIFT             0x01

/* Display control bits */
#define DISPLAY_ON              0x04
#define CURSOR_ON               0x02
#define CURSOR_BLINK            0x01

/* Function set bits (4-bit mode) */
#define FUNC_4BIT               0x00
#define FUNC_2LINE              0x08
#define FUNC_5x8                0x00

/* ────────────────────────────────────────────────────────────
 * PCF8574 Port Bits
 * ───────────────────────────────────────────────────────────── */

#define PCF8574_D4              0   /* Data bit 4 (P0) */
#define PCF8574_D5              1   /* Data bit 5 (P1) */
#define PCF8574_D6              2   /* Data bit 6 (P2) */
#define PCF8574_D7              3   /* Data bit 7 (P3) */
#define PCF8574_E               4   /* Enable (P4) */
#define PCF8574_RW              5   /* Read/Write (P5) */
#define PCF8574_RS              6   /* Register Select (P6) */
#define PCF8574_BL              7   /* Backlight (P7) */

/* ────────────────────────────────────────────────────────────
 * Timing Constants
 * ───────────────────────────────────────────────────────────── */

#define E_PULSE_US              500     /* Enable pulse width */
#define SETUP_TIME_US           200     /* Data setup time */
#define HOLD_TIME_US            200     /* Data hold time */
#define CMD_EXEC_US             100     /* Command execution time */

/* ────────────────────────────────────────────────────────────
 * Static State
 * ───────────────────────────────────────────────────────────── */

static uint8_t _port_state = (1 << PCF8574_BL);  /* Backlight on by default */
static uint8_t _display_ctrl = 0;
static uint8_t _entry_mode = 0;
static uint8_t _current_line = 0;

/* ────────────────────────────────────────────────────────────
 * I2C Helpers
 * ───────────────────────────────────────────────────────────── */

static void _i2c_write_byte(uint8_t byte) {
    i2c_write_blocking(LCD_I2C_PORT, LCD_I2C_ADDR, &byte, 1, false);
}

static void _pcf8574_set_bit(uint8_t bit, bool value) {
    if (value) {
        _port_state |= (1 << bit);
    } else {
        _port_state &= ~(1 << bit);
    }
    _i2c_write_byte(_port_state);
}

static void _pcf8574_set_port(uint8_t value) {
    _port_state = (value & 0x7F) | (1 << PCF8574_BL);  /* Keep backlight on */
    _i2c_write_byte(_port_state);
}

/* ────────────────────────────────────────────────────────────
 * 4-Bit Mode Write (high nibble first, then low nibble)
 * ───────────────────────────────────────────────────────────── */

static void _write_nibble(uint8_t rs_level, uint8_t data) {
    /* Set RS, RW=0 (write), and data lines (high nibble) */
    uint8_t port = 0;
    port |= (rs_level << PCF8574_RS);
    port |= (0 << PCF8574_RW);  /* Write mode */
    port |= ((data >> 4) & 0x0F);  /* High nibble on D4-D7 */
    port |= (1 << PCF8574_BL);  /* Backlight on */
    
    _pcf8574_set_port(port);
    sleep_us(SETUP_TIME_US);
    
    /* Pulse enable */
    _pcf8574_set_bit(PCF8574_E, 1);
    sleep_us(E_PULSE_US);
    _pcf8574_set_bit(PCF8574_E, 0);
    sleep_us(HOLD_TIME_US);
}

static void _write_byte_4bit(uint8_t rs_level, uint8_t data) {
    /* High nibble */
    _write_nibble(rs_level, data);
    sleep_us(SETUP_TIME_US);
    
    /* Low nibble */
    _write_nibble(rs_level, data << 4);
    sleep_us(CMD_EXEC_US);
}

/* ────────────────────────────────────────────────────────────
 * Busy Wait
 * ───────────────────────────────────────────────────────────── */

static void _wait_busy(void) {
    sleep_us(100);  /* Simplified: just wait */
}

/* ────────────────────────────────────────────────────────────
 * Public API - Low Level
 * ───────────────────────────────────────────────────────────── */

void lcd_write_cmd(uint8_t cmd) {
    _wait_busy();
    _write_byte_4bit(0, cmd);  /* RS=0 for command */
}

uint8_t lcd_read_status(void) {
    return 0;  /* Not implemented for I2C mode */
}

/* ────────────────────────────────────────────────────────────
 * Public API - Initialization & Control
 * ───────────────────────────────────────────────────────────── */

void lcd_init(void) {
    /* Initialize I2C */
    i2c_init(LCD_I2C_PORT, LCD_I2C_FREQ);
    gpio_set_function(LCD_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(LCD_I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(LCD_I2C_SDA);
    gpio_pull_up(LCD_I2C_SCL);
    
    /* Initialize PCF8574 port state (backlight on) */
    _port_state = (1 << PCF8574_BL);
    _i2c_write_byte(_port_state);
    
    /* Power-up sequence (per HD44780 datasheet) */
    sleep_ms(15);
    
    /* Function set for 4-bit mode (must be sent as 3-byte sequence)
     * First two times in 8-bit mode (high nibble only)
     * Third time in 4-bit mode
     */
    
    /* First attempt */
    _write_nibble(0, 0x30);
    sleep_ms(5);
    
    /* Second attempt */
    _write_nibble(0, 0x30);
    sleep_us(100);
    
    /* Third attempt - switch to 4-bit mode */
    _write_nibble(0, 0x20);
    sleep_us(100);
    
    /* Now set function: 4-bit, 2-line, 5x8 */
    uint8_t func_set = FUNC_4BIT | FUNC_2LINE | FUNC_5x8;
    lcd_write_cmd(HD44780_FUNC_SET | func_set);
    
    /* Entry mode: increment address, no shift */
    _entry_mode = ENTRY_INCREMENT;
    lcd_write_cmd(HD44780_ENTRY_MODE | _entry_mode);
    
    /* Display control: on, no cursor, no blink */
    _display_ctrl = DISPLAY_ON;
    lcd_write_cmd(HD44780_DISPLAY_CTRL | _display_ctrl);
    
    /* Clear display */
    lcd_clear();
}

void lcd_clear(void) {
    lcd_write_cmd(HD44780_CLEAR);
    sleep_ms(2);
    _current_line = 0;
}

void lcd_display_on(void) {
    _display_ctrl |= DISPLAY_ON;
    lcd_write_cmd(HD44780_DISPLAY_CTRL | _display_ctrl);
}

void lcd_display_off(void) {
    _display_ctrl &= ~DISPLAY_ON;
    lcd_write_cmd(HD44780_DISPLAY_CTRL | _display_ctrl);
}

/* ────────────────────────────────────────────────────────────
 * Public API - Cursor & Writing
 * ───────────────────────────────────────────────────────────── */

void lcd_set_cursor(uint8_t row, uint8_t col) {
    if (row >= LCD_CHAR_ROWS || col >= LCD_CHAR_COLS) {
        return;
    }
    
    _current_line = row;
    
    /* DDRAM addresses for common configurations:
     * 16x2: line 0 @ 0x00, line 1 @ 0x40
     * 20x4: line 0 @ 0x00, line 1 @ 0x40, line 2 @ 0x14, line 3 @ 0x54
     */
    uint8_t addr = col;
    if (row == 1) {
        addr += 0x40;
    } else if (row == 2) {
        addr += 0x14;
    } else if (row == 3) {
        addr += 0x54;
    }
    
    lcd_write_cmd(HD44780_DDRAM_ADDR | addr);
}

void lcd_write_char(char ch) {
    _wait_busy();
    _write_byte_4bit(1, ch);  /* RS=1 for data */
}

void lcd_write_string(const char *str) {
    while (*str) {
        lcd_write_char(*str++);
    }
}

void lcd_write_bytes(const uint8_t *data, uint16_t len) {
    for (uint16_t i = 0; i < len; i++) {
        lcd_write_char(data[i]);
    }
}

void lcd_set_contrast(uint8_t level) {
    (void)level;  /* HD44780 doesn't support contrast adjustment */
}

void lcd_create_char(uint8_t pos, const uint8_t *bitmap) {
    if (pos >= 8) {
        return;
    }
    
    /* Set CGRAM address */
    lcd_write_cmd(HD44780_CGRAM_ADDR | (pos << 3));
    
    /* Write 8 bytes of bitmap */
    for (int i = 0; i < 8; i++) {
        lcd_write_char(bitmap[i]);
    }
    
    /* Return to DDRAM */
    lcd_write_cmd(HD44780_DDRAM_ADDR);
}

#endif  /* LCD_TYPE_HD44780_I2C */
