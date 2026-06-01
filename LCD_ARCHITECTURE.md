# LCD Driver Module Architecture

## Overview

The HMI project now supports multiple LCD display types through a modular driver architecture. Each display type has its own implementation while sharing a common API where applicable.

---

## Supported Display Types

### 1. Monochrome Graphical LCD (240×128)
**Type ID**: `LCD_TYPE_MONOCHROME_240x128`

**File**: `lcd_driver/lcd_driver.c` + `lcd_driver/lcd_driver.h`

**Controller**: HD61830B

**Features**:
- 240×128 pixel monochrome display
- Page-based memory organization (16 pages × 8 rows)
- Full graphics rendering support
- Parallel 8-bit interface with 5 control signals

**API**:
```c
void lcd_init(void);
void lcd_flush(const uint8_t *fb);        /* Write full framebuffer */
void lcd_write_cmd(uint8_t cmd);
void lcd_write_data(uint8_t data);
uint8_t lcd_read_status(void);
void lcd_set_page(uint8_t page);
void lcd_set_column(uint16_t col);
void lcd_set_contrast(uint8_t level);     /* 0-63 */
void lcd_display_on(void);
void lcd_display_off(void);
```

**Integration**: Used by `gfx_engine/` for graphics rendering and UI

---

### 2. ST7920 Character LCD (Parallel)
**Type ID**: `LCD_TYPE_ST7920_PARALLEL`

**File**: `lcd_driver/lcd_st7920.c` + `lcd_driver/lcd_char.h`

**Controller**: ST7920

**Features**:
- 16×2 or 20×4 character display
- 5×8 character matrix
- Custom character support (8 slots)
- Parallel 8-bit interface (3 control signals)

**API** (Common for all character LCDs):
```c
void lcd_init(void);
void lcd_clear(void);
void lcd_display_on(void);
void lcd_display_off(void);
void lcd_set_cursor(uint8_t row, uint8_t col);
void lcd_write_char(char ch);
void lcd_write_string(const char *str);
void lcd_write_bytes(const uint8_t *data, uint16_t len);
void lcd_set_contrast(uint8_t level);
void lcd_create_char(uint8_t pos, const uint8_t *bitmap);
void lcd_write_cmd(uint8_t cmd);
uint8_t lcd_read_status(void);
```

**DDRAM Addressing**:
- Row 0: Address 0x00–0x0F (16-char) or 0x00–0x13 (20-char)
- Row 1: Address 0x40–0x4F
- Row 2: Address 0x14–0x27 (20x4 only)
- Row 3: Address 0x54–0x67 (20x4 only)

---

### 3. HD44780 Character LCD (I2C via PCF8574)
**Type ID**: `LCD_TYPE_HD44780_I2C`

**File**: `lcd_driver/lcd_hd44780_i2c.c` + `lcd_driver/lcd_char.h`

**Controller**: HD44780 + PCF8574 I/O Expander

**Interface**: I2C (100 kHz or 400 kHz)

**Features**:
- 16×2 or 20×4 character display
- 4-bit mode operation (8 I/O pins → 4 data + 3 control + 1 backlight)
- I2C expandable (multiple displays on same I2C bus)
- Backlight control via P7 pin

**PCF8574 Pin Mapping**:
| Pin | Function | Notes |
|-----|----------|-------|
| P0–P3 | D4–D7 | Data bits (4-bit mode) |
| P4 | E | Enable signal |
| P5 | RW | Read/Write (usually 0) |
| P6 | RS | Register Select |
| P7 | BL | Backlight (active high) |

**API**: Same as ST7920 (common `lcd_char.h`)

**I2C Configuration** (in `lcd_config.h`):
```c
#define LCD_I2C_ADDR    0x27    /* PCF8574 address */
#define LCD_I2C_PORT    i2c0    /* or i2c1 */
#define LCD_I2C_SDA     4       /* GPIO SDA pin */
#define LCD_I2C_SCL     5       /* GPIO SCL pin */
#define LCD_I2C_FREQ    100000  /* Hz */
```

---

### 4. HD44780 Character LCD (Parallel)
**Type ID**: `LCD_TYPE_HD44780_PARALLEL`

**Files**: Not yet implemented (template structure in place)

**Features**:
- 16×2 or 20×4 character display
- Parallel 8-bit or 4-bit interface
- Direct GPIO control (no I2C)

**Planned API**: Same as other character LCDs (`lcd_char.h`)

---

## File Organization

```
lcd_driver/
├── lcd_driver.h               # Monochrome graphical API
├── lcd_driver.c               # HD61830 driver (240×128)
├── lcd_char.h                 # Character LCD common API
├── lcd_st7920.c               # ST7920 driver (parallel)
├── lcd_hd44780_i2c.c          # HD44780 driver (I2C)
│                              # HD44780 parallel (future)
└── vee_psu.c/.h               # VEE PSU monitoring (unrelated)

include/
└── lcd_config.h               # LCD type & pin configuration

gfx_engine/
└── gfx_engine.c/.h            # Graphics rendering (uses lcd_driver.h)

ui_system/
└── ui_system.c/.h             # UI screens & state machine
                               # (Can use either API depending on LCD type)
```

---

## Configuration System (`include/lcd_config.h`)

### Type Selection
Uncomment exactly one `LCD_TYPE_*` macro:

```c
#define LCD_TYPE_MONOCHROME_240x128    1    /* Graphical */
//#define LCD_TYPE_ST7920_PARALLEL       2    /* Character */
//#define LCD_TYPE_HD44780_I2C           3    /* Character I2C */
//#define LCD_TYPE_HD44780_PARALLEL      4    /* Character Parallel */
```

### Conditional Compilation
Each driver file includes guards:

```c
#if defined(LCD_TYPE_ST7920_PARALLEL)
/* ... ST7920 implementation ... */
#endif
```

This prevents compilation errors for unselected LCD types.

### Pin Configuration
Pins are grouped by LCD type:

```c
#ifdef LCD_TYPE_MONOCHROME_240x128
  #define LCD_D0          0
  /* ... */
  #define LCD_CS          8
  #define LCD_RST         13
#endif

#ifdef LCD_TYPE_HD44780_I2C
  #define LCD_I2C_ADDR    0x27
  #define LCD_I2C_PORT    i2c0
  #define LCD_I2C_SDA     4
  #define LCD_I2C_SCL     5
#endif
```

---

## Build System Integration

### CMakeLists.txt
All LCD driver sources are listed unconditionally:

```cmake
add_executable(HMI
    lcd_driver/lcd_driver.c
    lcd_driver/lcd_st7920.c
    lcd_driver/lcd_hd44780_i2c.c
    ...
)
```

**Why?** Preprocessor conditionals in the source files prevent compilation errors for unselected types.

### Compile-Time Selection
The selected LCD type affects:
1. Which functions are compiled (via `#if defined(LCD_TYPE_*)`)
2. Which `#include` paths are active
3. Memory layout (page-based for graphical, character-based for text)

---

## Usage Patterns

### For Graphical LCD (240×128)

```c
#include "lcd_driver/lcd_driver.h"

// In initialization:
lcd_init();

// In main loop:
lcd_flush(framebuffer);

// For contrast:
lcd_set_contrast(32);
```

### For Character LCD (16×2, 20×4)

```c
#include "lcd_driver/lcd_char.h"

// In initialization:
lcd_init();

// Display text:
lcd_set_cursor(0, 0);
lcd_write_string("Hello CNC!");

lcd_set_cursor(1, 0);
lcd_write_string("Ready");

// Custom character:
const uint8_t custom[] = {
    0b00111,  0b01110,  0b11100,  0b11000,
    0b11100,  0b01110,  0b00111,  0b00011
};
lcd_create_char(0, custom);
lcd_set_cursor(0, 0);
lcd_write_char(0);  // Display custom character
```

---

## Adding New Display Support

To add a new LCD type:

1. **Create driver file**: `lcd_driver/lcd_newtype.c`

2. **Add type ID** to `include/lcd_config.h`:
   ```c
   //#define LCD_TYPE_NEWTYPE  5
   ```

3. **Implement required API**:
   - For graphical: Implement `lcd_driver.h` interface
   - For character: Implement `lcd_char.h` interface

4. **Add conditional compilation**:
   ```c
   #if defined(LCD_TYPE_NEWTYPE)
   /* ... implementation ... */
   #endif
   ```

5. **Add pin definitions** to `lcd_config.h`:
   ```c
   #ifdef LCD_TYPE_NEWTYPE
   #define LCD_PIN1  12
   /* ... */
   #endif
   ```

6. **Update CMakeLists.txt** (add source file)

7. **Test** against the appropriate API

---

## Known Limitations

### ST7920
- No read operations (write-only in some modules)
- Limited custom character support (8 slots)
- Timing requirements stricter than HD44780

### HD44780 I2C
- 4-bit mode only (I2C expander constraint)
- Requires PCF8574 module
- I2C limited to ~100 kHz for reliability
- Backlight may be active-low on some modules (edit driver)

### HD44780 Parallel
- Not yet implemented (driver template exists)
- Would support either 4-bit or 8-bit modes
- Parallel performance better than I2C

---

## Performance Characteristics

| Operation | Graphical | ST7920 | HD44780 I2C |
|-----------|-----------|--------|------------|
| **Init Time** | ~50 ms | ~20 ms | ~100 ms |
| **Write Char** | N/A | ~1 ms | ~5 ms |
| **Full Screen Clear** | N/A | ~50 ms | ~100 ms |
| **Framebuffer Flush** | ~200 ms | N/A | N/A |
| **Interface Speed** | Parallel | Parallel 8-bit | I2C 100 kHz |
| **Max Baud** | Async | Parallel | 100–400 kHz |

---

## Testing

To test a new LCD configuration:

1. Enable verbose logging in driver initialization
2. Verify all control signal transitions
3. Check timing margins (add delays if needed)
4. Validate character addresses match physical display
5. Test with minimal code before full integration

Example test code:
```c
lcd_init();
lcd_display_on();
lcd_clear();
lcd_set_cursor(0, 0);
lcd_write_string("Test");
sleep_ms(2000);
lcd_display_off();
```

---

## Debugging Tips

- Use `lcd_write_cmd()` for low-level control
- Add timing delays before operations
- Verify I2C address with `i2cdetect` (I2C models)
- Check all pins in hardware multimeter (parallel models)
- Enable GPIO debugging in CMake for signal tracing

---

**Version**: 1.0  
**Last Updated**: June 2026  
**Target Platform**: Raspberry Pi Pico 2 (RP2350)
