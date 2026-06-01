/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 *  
 * lcd_config.h — LCD Type and Display Selection
 * 
 * Configure which LCD display and interface to use.
 * Uncomment the desired LCD_TYPE and set its configuration.
 */

#ifndef __LCD_CONFIG_H__
#define __LCD_CONFIG_H__

/* ────────────────────────────────────────────────────────────
 * LCD TYPE SELECTION
 * ───────────────────────────────────────────────────────────
 * 
 * Choose one of the following LCD types:
 */

/* 240x128 Monochrome Graphical LCD (HD61830 Controller) */
#define LCD_TYPE_MONOCHROME_240x128     1

/* ST7920 Character LCD (16x2 or 20x4) - Parallel Interface */
//#define LCD_TYPE_ST7920_PARALLEL        2

/* HD44780 Character LCD (16x2 or 20x4) - I2C via PCF8574 Expander */
//#define LCD_TYPE_HD44780_I2C            3

/* HD44780 Character LCD (16x2 or 20x4) - Parallel Interface */
//#define LCD_TYPE_HD44780_PARALLEL       4

/* ST7667 Monochrome 128x64 (SED1330/SED1335 compatible) */
//#define LCD_TYPE_MONOCHROME_128x64      5

/* Default to 240x128 if not specified */
#ifndef LCD_TYPE_MONOCHROME_240x128
  #ifndef LCD_TYPE_ST7920_PARALLEL
    #ifndef LCD_TYPE_HD44780_I2C
      #ifndef LCD_TYPE_HD44780_PARALLEL
        #ifndef LCD_TYPE_MONOCHROME_128x64
          #define LCD_TYPE_MONOCHROME_240x128 1
        #endif
      #endif
    #endif
  #endif
#endif

/* ────────────────────────────────────────────────────────────
 * CHARACTER LCD CONFIGURATION (for types 2, 3, 4)
 * ───────────────────────────────────────────────────────────
 * Define if using character LCD
 */

/* Character LCD Dimensions */
#ifdef LCD_TYPE_ST7920_PARALLEL
  #define LCD_CHAR_COLS   16      /* or 20 for 20x4 */
  #define LCD_CHAR_ROWS   2       /* or 4 for 20x4 */
#endif

#ifdef LCD_TYPE_HD44780_PARALLEL
  #define LCD_CHAR_COLS   16      /* or 20 for 20x4 */
  #define LCD_CHAR_ROWS   2       /* or 4 for 20x4 */
#endif

#ifdef LCD_TYPE_HD44780_I2C
  #define LCD_CHAR_COLS   16      /* or 20 for 20x4 */
  #define LCD_CHAR_ROWS   2       /* or 4 for 20x4 */
  #define LCD_I2C_ADDR    0x27    /* Common PCF8574 address (0x20-0x27) */
  #define LCD_I2C_PORT    i2c0    /* i2c0 or i2c1 */
  #define LCD_I2C_SDA     4       /* GPIO pin for SDA */
  #define LCD_I2C_SCL     5       /* GPIO pin for SCL */
  #define LCD_I2C_FREQ    100000  /* 100 kHz or 400 kHz */
#endif

/* ────────────────────────────────────────────────────────────
 * MONOCHROME GRAPHICAL LCD CONFIGURATION
 * ───────────────────────────────────────────────────────────
 * For 240x128 and 128x64 displays
 */

#ifdef LCD_TYPE_MONOCHROME_240x128
  #define LCD_WIDTH       240
  #define LCD_HEIGHT      128
  #define LCD_PAGES       16
  #define FB_SIZE         (LCD_PAGES * LCD_WIDTH)
#endif

#ifdef LCD_TYPE_MONOCHROME_128x64
  #define LCD_WIDTH       128
  #define LCD_HEIGHT      64
  #define LCD_PAGES       8
  #define FB_SIZE         (LCD_PAGES * LCD_WIDTH)
#endif

/* ────────────────────────────────────────────────────────────
 * PIN DEFINITIONS - Parallel Monochrome (240x128 HD61830)
 * ───────────────────────────────────────────────────────────
 * 8-bit data bus + 5 control signals
 * Used by: LCD_TYPE_MONOCHROME_240x128
 */

#ifdef LCD_TYPE_MONOCHROME_240x128
  /* Data Bus (D0-D7) - individual GPIO pins */
  #define LCD_D0          0
  #define LCD_D1          1
  #define LCD_D2          2
  #define LCD_D3          3
  #define LCD_D4          4
  #define LCD_D5          5
  #define LCD_D6          6
  #define LCD_D7          7
  
  /* Control Signals */
  #define LCD_RS          9       /* Register Select */
  #define LCD_RW          10      /* Read/Write */
  #define LCD_E           11      /* Enable/Clock */
  #define LCD_CS          8       /* Chip Select */
  #define LCD_RST         13      /* Reset */
  
  #define LCD_CONTRAST    32      /* 0-63 for HD61830 */
#endif

/* ────────────────────────────────────────────────────────────
 * PIN DEFINITIONS - Parallel Character LCD (ST7920, HD44780)
 * ───────────────────────────────────────────────────────────
 * 8-bit data bus + 3 control signals (RS, RW, E)
 * Used by: LCD_TYPE_ST7920_PARALLEL, LCD_TYPE_HD44780_PARALLEL
 */

#if defined(LCD_TYPE_ST7920_PARALLEL) || defined(LCD_TYPE_HD44780_PARALLEL)
  /* Data Bus (D0-D7) */
  #define LCD_D0          0
  #define LCD_D1          1
  #define LCD_D2          2
  #define LCD_D3          3
  #define LCD_D4          4
  #define LCD_D5          5
  #define LCD_D6          6
  #define LCD_D7          7
  
  /* Control Signals */
  #define LCD_RS          9       /* Register Select */
  #define LCD_RW          10      /* Read/Write */
  #define LCD_E           11      /* Enable/Clock */
#endif

/* ────────────────────────────────────────────────────────────
 * PIN DEFINITIONS - 4-Bit Mode Character LCD (Optional)
 * ───────────────────────────────────────────────────────────
 * Uses only 4 data lines (D4-D7) + 3 control signals
 * More GPIO-efficient for breadboard/simple builds
 * Uncomment to use instead of 8-bit mode
 */

//#define LCD_USE_4BIT_MODE
#ifdef LCD_USE_4BIT_MODE
  #define LCD_D4          4
  #define LCD_D5          5
  #define LCD_D6          6
  #define LCD_D7          7
  #define LCD_RS          9
  #define LCD_RW          10
  #define LCD_E           11
#endif

/* ────────────────────────────────────────────────────────────
 * CONVENIENCE MACROS - Display Dimensions
 * ───────────────────────────────────────────────────────────
 */

#if defined(LCD_TYPE_ST7920_PARALLEL) || defined(LCD_TYPE_HD44780_I2C) || defined(LCD_TYPE_HD44780_PARALLEL)
  #define LCD_IS_CHARACTER 1
  #define LCD_WIDTH       (LCD_CHAR_COLS)
  #define LCD_HEIGHT      (LCD_CHAR_ROWS)
#else
  #define LCD_IS_CHARACTER 0
#endif

#endif /* __LCD_CONFIG_H__ */
