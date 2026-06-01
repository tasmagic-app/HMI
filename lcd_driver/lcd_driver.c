// LCD: HD61830B 240 128 16
// PINS: LCD_CS=8 LCD_RS=9 LCD_RW=10 LCD_E=11 LCD_RST=13 D0=1 D1=2 D2=3 D3=4 D4=5 D5=6 D6=7 D7=8
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * 
 * lcd_driver.c — LMG7400PLFC Driver Implementation
 * Single CS pin, 240×128, HD61830 controller
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "config.h"
#include "lcd_driver.h"
#include <string.h>

/* ─────────────────────────────────────────────────
 *  TIMING CONSTANTS
 * ───────────────────────────────────────────────── */

#define E_PULSE_US      1      /* Enable strobe width */
#define SETUP_TIME_US   1      /* Data setup time */
#define HOLD_TIME_US    1      /* Data hold time */

/* ─────────────────────────────────────────────────
 *  DATA BUS CONTROL
 * ───────────────────────────────────────────────── */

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

/* ─────────────────────────────────────────────────
 *  CONTROL SIGNALS
 * ───────────────────────────────────────────────── */

static inline void _cs_assert(void) {
    gpio_put(LCD_CS, 0);  /* CS active LOW */
}

static inline void _cs_release(void) {
    gpio_put(LCD_CS, 1);
}

static inline void _e_pulse(void) {
    gpio_put(LCD_E, 1);
    sleep_us(E_PULSE_US);
    gpio_put(LCD_E, 0);
}

/* ─────────────────────────────────────────────────
 *  LCD READ/WRITE CYCLES
 * ───────────────────────────────────────────────── */

static void _write_cycle(uint8_t rs_level, uint8_t data) {
    gpio_put(LCD_RS, rs_level);      /* Set RS (0=Cmd, 1=Data) */
    gpio_put(LCD_RW, 0);             /* RW = 0 (Write) */
    sleep_us(SETUP_TIME_US);
    
    _set_data_bus_output();
    _write_data_bus(data);
    sleep_us(SETUP_TIME_US);
    
    _cs_assert();
    _e_pulse();
    _cs_release();
    
    sleep_us(HOLD_TIME_US);
}

static uint8_t _read_cycle(uint8_t rs_level) {
    gpio_put(LCD_RS, rs_level);      /* Set RS */
    gpio_put(LCD_RW, 1);             /* RW = 1 (Read) */
    sleep_us(SETUP_TIME_US);
    
    _set_data_bus_input();
    
    _cs_assert();
    _e_pulse();
    _cs_release();
    
    sleep_us(HOLD_TIME_US);
    
    uint8_t data = _read_data_bus();
    _set_data_bus_output();
    
    return data;
}

/* ─────────────────────────────────────────────────
 *  PUBLIC API
 * ───────────────────────────────────────────────── */

void lcd_init(void) {
    /* GPIO setup */
    for (int i = LCD_D0; i <= LCD_D7; i++) {
        gpio_init(i);
        gpio_set_dir(i, GPIO_OUT);
        gpio_put(i, 0);
    }
    
    gpio_init(LCD_RS);
    gpio_set_dir(LCD_RS, GPIO_OUT);
    gpio_put(LCD_RS, 0);
    
    gpio_init(LCD_RW);
    gpio_set_dir(LCD_RW, GPIO_OUT);
    gpio_put(LCD_RW, 0);
    
    gpio_init(LCD_E);
    gpio_set_dir(LCD_E, GPIO_OUT);
    gpio_put(LCD_E, 0);
    
    gpio_init(LCD_CS);
    gpio_set_dir(LCD_CS, GPIO_OUT);
    gpio_put(LCD_CS, 1);            /* CS inactive HIGH */
    
    gpio_init(LCD_RST);
    gpio_set_dir(LCD_RST, GPIO_OUT);
    
    /* Hardware reset */
    gpio_put(LCD_RST, 0);
    sleep_ms(10);
    gpio_put(LCD_RST, 1);
    sleep_ms(100);
    
    /* Initialization sequence (HD61830 datasheet) */
    sleep_ms(50);
    
    /* System set: duty 1/128 */
    lcd_write_cmd(HD_CMD_DUTY_128);
    sleep_ms(10);
    
    /* Power control */
    lcd_write_cmd(HD_CMD_POWER_CTRL);
    sleep_ms(10);
    
    /* Display ON */
    lcd_write_cmd(HD_CMD_DISP_ON);
    sleep_ms(10);
    
    /* Set contrast to mid-range */
    lcd_set_contrast(32);
    
    /* Clear display (set start line to 0) */
    lcd_write_cmd(HD_CMD_SET_START_LINE(0));
    sleep_ms(10);
}

void lcd_write_cmd(uint8_t cmd) {
    _write_cycle(0, cmd);  /* RS=0 for command */
}

void lcd_write_data(uint8_t data) {
    _write_cycle(1, data);  /* RS=1 for data */
}

uint8_t lcd_read_status(void) {
    return _read_cycle(0);  /* RS=0 reads status */
}

void lcd_set_page(uint8_t page) {
    if (page >= LCD_PAGES) return;
    lcd_write_cmd(HD_CMD_SET_PAGE(page));
}

void lcd_set_column(uint16_t col) {
    if (col >= LCD_WIDTH) return;
    
    uint8_t lsb = col & 0x0F;
    uint8_t msb = (col >> 4) & 0x0F;
    
    lcd_write_cmd(HD_CMD_SET_COLUMN_LSB(lsb));
    lcd_write_cmd(HD_CMD_SET_COLUMN_MSB(msb));
}

void lcd_set_contrast(uint8_t level) {
    if (level > 63) level = 63;
    lcd_write_cmd(HD_CMD_SET_CONTRAST_EV1);
    lcd_write_cmd(HD_CMD_SET_CONTRAST_EV2(level));
}

void lcd_display_on(void) {
    lcd_write_cmd(HD_CMD_DISP_ON);
}

void lcd_display_off(void) {
    lcd_write_cmd(HD_CMD_DISP_OFF);
}

void lcd_flush(const uint8_t *fb) {
    if (!fb) return;
    
    /* Iterate through all 16 pages */
    for (uint8_t page = 0; page < LCD_PAGES; page++) {
        lcd_set_page(page);
        lcd_set_column(0);
        
        /* Write all 240 columns for this page */
        const uint8_t *page_data = &fb[page * LCD_WIDTH];
        for (uint16_t col = 0; col < LCD_WIDTH; col++) {
            lcd_write_data(page_data[col]);
        }
    }
}