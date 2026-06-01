/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * lcd_st7920.c — ST7920 Character LCD Driver (Parallel Interface)
 * 
 * Supports: 16x2, 20x4 character displays
 * Interface: 8-bit parallel (D0-D7) + RS, RW, E
 * 
 * ST7920 differs from HD44780 in:
 * - Graphic mode support (5x8 dots + 16x8 graphic areas)
 * - Higher speed capability
 * - Similar command set but some extensions
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "include/lcd_config.h"

/* Only compile this file if ST7920 is selected */
#if defined(LCD_TYPE_ST7920_PARALLEL)

#include "lcd_char.h"
#include <string.h>

/* ────────────────────────────────────────────────────────────
 * ST7920 Commands
 * ───────────────────────────────────────────────────────────── */

#define ST7920_CLEAR            0x01   /* Clear display */
#define ST7920_HOME             0x02   /* Return to home */
#define ST7920_ENTRY_MODE       0x04   /* Entry mode set */
#define ST7920_DISPLAY_CTRL     0x08   /* Display control */
#define ST7920_SHIFT            0x10   /* Cursor/shift control */
#define ST7920_FUNC_SET         0x20   /* Function set */
#define ST7920_CGRAM_ADDR       0x40   /* Set CGRAM address */
#define ST7920_DDRAM_ADDR       0x80   /* Set DDRAM address */

/* Entry mode bits */
#define ENTRY_INCREMENT         0x02
#define ENTRY_SHIFT             0x01

/* Display control bits */
#define DISPLAY_ON              0x04
#define CURSOR_ON               0x02
#define CURSOR_BLINK            0x01

/* Function set bits */
#define FUNC_8BIT               0x10
#define FUNC_4BIT               0x00
#define FUNC_2LINE              0x08
#define FUNC_1LINE              0x00
#define FUNC_5x10               0x04
#define FUNC_5x8                0x00
#define FUNC_EXTENDED           0x01   /* ST7920 extended mode */

/* ────────────────────────────────────────────────────────────
 * Timing Constants
 * ───────────────────────────────────────────────────────────── */

#define E_PULSE_US              1       /* Enable pulse width */
#define SETUP_TIME_US           1       /* Data setup time */
#define HOLD_TIME_US            1       /* Data hold time */
#define CMD_EXEC_US             100     /* Command execution time */

/* ────────────────────────────────────────────────────────────
 * Static State
 * ───────────────────────────────────────────────────────────── */

static uint8_t _display_ctrl = 0;
static uint8_t _entry_mode = 0;
static uint8_t _current_line = 0;

/* ────────────────────────────────────────────────────────────
 * Low-Level I/O
 * ───────────────────────────────────────────────────────────── */

static void _set_data_bus_output(void) {
    for (int i = LCD_D0; i <= LCD_D7; i++) {
        gpio_set_dir(i, GPIO_OUT);
    }
}

static void _set_data_bus_input(void) {
    for (int i = LCD_D0; i <= LCD_D7; i++) {
        gpio_set_dir(i, GPIO_IN);
    }
}

static void _write_data_bus(uint8_t value) {
    for (int i = 0; i < 8; i++) {
        gpio_put(LCD_D0 + i, (value >> i) & 1);
    }
}

static uint8_t _read_data_bus(void) {
    uint8_t value = 0;
    for (int i = 0; i < 8; i++) {
        if (gpio_get(LCD_D0 + i)) {
            value |= (1 << i);
        }
    }
    return value;
}

static inline void _e_pulse(void) {
    gpio_put(LCD_E, 1);
    sleep_us(E_PULSE_US);
    gpio_put(LCD_E, 0);
    sleep_us(HOLD_TIME_US);
}

/* ────────────────────────────────────────────────────────────
 * Read/Write Cycles
 * ───────────────────────────────────────────────────────────── */

static void _write_cycle(uint8_t rs_level, uint8_t data) {
    gpio_put(LCD_RS, rs_level);  /* RS: 0=Cmd, 1=Data */
    gpio_put(LCD_RW, 0);          /* RW: 0=Write */
    sleep_us(SETUP_TIME_US);
    
    _set_data_bus_output();
    _write_data_bus(data);
    sleep_us(SETUP_TIME_US);
    
    _e_pulse();
    sleep_us(CMD_EXEC_US);
}

static uint8_t _read_cycle(uint8_t rs_level) {
    gpio_put(LCD_RS, rs_level);
    gpio_put(LCD_RW, 1);          /* RW: 1=Read */
    sleep_us(SETUP_TIME_US);
    
    _set_data_bus_input();
    _e_pulse();
    
    uint8_t result = _read_data_bus();
    _set_data_bus_output();
    return result;
}

/* ────────────────────────────────────────────────────────────
 * Busy Wait
 * ───────────────────────────────────────────────────────────── */

static void _wait_busy(void) {
    uint32_t timeout = 1000;  /* 1ms timeout */
    while ((_read_cycle(0) & 0x80) && timeout--) {
        sleep_us(1);
    }
}

/* ────────────────────────────────────────────────────────────
 * Public API - Low Level
 * ───────────────────────────────────────────────────────────── */

void lcd_write_cmd(uint8_t cmd) {
    _wait_busy();
    _write_cycle(0, cmd);  /* RS=0 for command */
}

uint8_t lcd_read_status(void) {
    return _read_cycle(0);  /* RS=0 for status */
}

/* ────────────────────────────────────────────────────────────
 * Public API - Initialization & Control
 * ───────────────────────────────────────────────────────────── */

void lcd_init(void) {
    /* Initialize GPIO pins */
    for (int i = LCD_D0; i <= LCD_D7; i++) {
        gpio_init(i);
        gpio_set_dir(i, GPIO_OUT);
        gpio_put(i, 0);
    }
    
    gpio_init(LCD_RS);
    gpio_init(LCD_RW);
    gpio_init(LCD_E);
    
    gpio_set_dir(LCD_RS, GPIO_OUT);
    gpio_set_dir(LCD_RW, GPIO_OUT);
    gpio_set_dir(LCD_E, GPIO_OUT);
    
    gpio_put(LCD_RS, 0);
    gpio_put(LCD_RW, 0);
    gpio_put(LCD_E, 0);
    
    /* Power-up sequence (per ST7920 datasheet) */
    sleep_ms(15);
    
    /* Function set: 8-bit, 2-line, 5x8 font */
    uint8_t func_set = FUNC_8BIT | FUNC_2LINE | FUNC_5x8;
    
    _write_cycle(0, ST7920_FUNC_SET | func_set);
    sleep_ms(5);
    
    _write_cycle(0, ST7920_FUNC_SET | func_set);
    sleep_us(100);
    
    _write_cycle(0, ST7920_FUNC_SET | func_set);
    sleep_us(100);
    
    /* Entry mode: increment address, no shift */
    _entry_mode = ENTRY_INCREMENT;
    lcd_write_cmd(ST7920_ENTRY_MODE | _entry_mode);
    
    /* Display control: on, no cursor, no blink */
    _display_ctrl = DISPLAY_ON;
    lcd_write_cmd(ST7920_DISPLAY_CTRL | _display_ctrl);
    
    /* Clear display */
    lcd_clear();
}

void lcd_clear(void) {
    lcd_write_cmd(ST7920_CLEAR);
    sleep_ms(2);
    _current_line = 0;
}

void lcd_display_on(void) {
    _display_ctrl |= DISPLAY_ON;
    lcd_write_cmd(ST7920_DISPLAY_CTRL | _display_ctrl);
}

void lcd_display_off(void) {
    _display_ctrl &= ~DISPLAY_ON;
    lcd_write_cmd(ST7920_DISPLAY_CTRL | _display_ctrl);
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
    
    lcd_write_cmd(ST7920_DDRAM_ADDR | addr);
}

void lcd_write_char(char ch) {
    _wait_busy();
    _write_cycle(1, ch);  /* RS=1 for data */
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
    (void)level;  /* ST7920 typically doesn't support contrast adjustment */
}

void lcd_create_char(uint8_t pos, const uint8_t *bitmap) {
    if (pos >= 8) {
        return;
    }
    
    /* Set CGRAM address */
    lcd_write_cmd(ST7920_CGRAM_ADDR | (pos << 3));
    
    /* Write 8 bytes of bitmap */
    for (int i = 0; i < 8; i++) {
        lcd_write_char(bitmap[i]);
    }
    
    /* Return to DDRAM */
    lcd_write_cmd(ST7920_DDRAM_ADDR);
}

#endif  /* LCD_TYPE_ST7920_PARALLEL */
