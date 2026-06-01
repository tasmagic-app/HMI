# LCD Configuration Quick Reference

This file provides a quick reference for selecting and configuring different LCD displays.

## Quick Start

### Step 1: Edit `include/lcd_config.h`

Find the section "LCD TYPE SELECTION" and uncomment your desired LCD type:

```c
/* Line ~20 */
#define LCD_TYPE_MONOCHROME_240x128     1    /* Current default */
//#define LCD_TYPE_ST7920_PARALLEL        2    /* Character LCD parallel */
//#define LCD_TYPE_HD44780_I2C            3    /* Character LCD I2C */
//#define LCD_TYPE_HD44780_PARALLEL       4    /* Character LCD parallel */
```

### Step 2: Configure Pin Mapping

If using a different pin layout, edit the PIN DEFINITIONS section for your LCD type.

### Step 3: Configure Character LCD Settings (if applicable)

For character LCDs (types 2, 3, 4), set dimensions:

```c
#define LCD_CHAR_COLS       16      /* or 20 for 20x4 */
#define LCD_CHAR_ROWS       2       /* or 4 for 20x4 */
```

### Step 4: Build & Flash

```bash
cd build && cmake .. && ninja
# Then flash HMI.uf2 to your Pico
```

---

## Display Comparison Table

| Feature | 240×128 Graph | ST7920 Char | HD44780 I2C | HD44780 Para |
|---------|--------------|------------|-------------|--------------|
| **Type** | Monochrome graphical | Character LCD | Character LCD | Character LCD |
| **Resolution** | 240×128 px | 16×2, 20×4 ch | 16×2, 20×4 ch | 16×2, 20×4 ch |
| **GPIO Pins** | 13 | 11 | 2 | 11 |
| **Interface** | Parallel 8-bit | Parallel 8-bit | I2C (2-wire) | Parallel 8-bit |
| **Cost** | $$ | $ | $ | $ |
| **Graphical Capability** | ✓ Full graphics | ✗ Text only | ✗ Text only | ✗ Text only |
| **Setup Difficulty** | Medium | Easy | **Easiest** | Easy |

---

## Pin Count Comparison

### 240×128 Graphical LCD
- **13 GPIO pins**: D0-D7 (8), RS, RW, E, CS, RST (5)
- No I2C required
- Full graphics support

### Character LCD Options

#### ST7920 or HD44780 Parallel (8-bit)
- **11 GPIO pins**: D0-D7 (8), RS, RW, E (3)
- Simple parallel interface
- Good for dedicated HMI

#### HD44780 I2C (PCF8574) ⭐ **Recommended for new builds**
- **2 GPIO pins**: SDA, SCL
- Standard I2C protocol
- Extra GPIO pins available for other uses
- Requires external PCF8574 module (~$1-2)
- Backlight control included

#### HD44780 Parallel (4-bit mode)
- **7 GPIO pins**: D4-D7 (4), RS, RW, E (3)
- Slower than 8-bit mode
- Still parallel (no I2C overhead)

---

## I2C Address Finder (for PCF8574)

If you don't know your PCF8574 I2C address:

```bash
# Install i2c-tools
sudo apt install i2c-tools

# Scan for devices
i2cdetect -y 1        # For Pico i2c1
```

Common addresses for PCF8574:
- **0x20** – A2=OFF, A1=OFF, A0=OFF
- **0x21** – A2=OFF, A1=OFF, A0=ON
- **0x22** – A2=OFF, A1=ON,  A0=OFF
- **0x27** – A2=ON,  A1=ON,  A0=ON (most common)

Then set in `lcd_config.h`:
```c
#define LCD_I2C_ADDR    0x27    /* Your address here */
```

---

## Typical Wiring Diagrams

### HD44780 I2C (Recommended)
```
Pico          PCF8574+LCD Module
Pin 4 (SDA) ------ SDA
Pin 5 (SCL) ------ SCL
GND ---------- GND
5V ----------- VCC
```

### 240×128 Graphical LCD (Parallel)
```
Pico          LCD Module
Pins 0-7 ----- D0-D7 (data bus)
Pin 9 ------- RS (register select)
Pin 10 ------ RW (read/write)
Pin 11 ------ E (enable)
Pin 8 ------- CS (chip select)
Pin 13 ------ RST (reset)
GND ---------- GND
5V ----------- VCC
```

### Character LCD Parallel (4-bit mode)
```
Pico          LCD Module
Pins 4-7 ----- D4-D7 (high nibble only)
Pin 9 ------- RS
Pin 10 ------ RW
Pin 11 ------ E
GND ---------- GND, VSS
5V ----------- VCC
```

---

## Troubleshooting Quick Tips

| Problem | Solution |
|---------|----------|
| **Nothing appears on display** | Check power (5V), check pin configuration in lcd_config.h |
| **Garbage characters** | Wrong LCD_CHAR_ROWS or LCD_CHAR_COLS, or bad I2C address |
| **I2C device not found** | Check SDA/SCL pins (4, 5 default), check pull-up resistors (4.7kΩ typical) |
| **Compilation error** | Verify LCD_TYPE macro is uncommented, check include paths |
| **No backlight (I2C)** | Verify PCF8574 P7 pin is connected, may be active-low on some modules |

---

## Building Multiple Versions

To build for different displays without editing files each time:

```bash
# Build 1: Default (240×128)
cd build && cmake .. && ninja

# Build 2: For 16×2 I2C HD44780
# (Edit lcd_config.h, then:)
rm -rf build/* && cd build
cmake .. && ninja

# Results in different HMI.uf2 for different hardware
```

---

**For detailed information, see [README.md](README.md)**
