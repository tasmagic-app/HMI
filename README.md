# HMI — CNC Machine Control Interface

A comprehensive Raspberry Pi Pico 2 (RP2350) based Human-Machine Interface for CNC machines, featuring multi-display support, G-code streaming, real-time machine monitoring, and dual-core architecture.

## Table of Contents

1. [Features](#features)
2. [Hardware Requirements](#hardware-requirements)
3. [Display Configuration](#display-configuration)
4. [Building & Flashing](#building--flashing)
5. [PIN Mapping](#pin-mapping)
6. [Known Issues](#known-issues)

## Features

### Core Features
- **Dual-Core Architecture**: Core 0 runs 50 Hz UI loop, Core 1 handles CNC UART communication
- **Real-Time Machine Monitoring**: Live position, speed, temperature, and tool status
- **G-code Streaming**: Character-counted flow control (GRBL-compatible)
- **File Management**: SD card support with file browser and job management
- **Settings Storage**: Non-volatile settings in onboard flash memory
- **USB & UART Communication**: Dual stdio for debugging and communication

### Display Support
- **240×128 Graphical Monochrome LCD** (HD61830 controller) - Default
- **ST7920 Character LCD** (16×2, 20×4) - Parallel 8-bit interface
- **HD44780 Character LCD** (16×2, 20×4) - I2C via PCF8574 expander
- **HD44780 Character LCD** (16×2, 20×4) - Parallel 8-bit or 4-bit interface

---

## Hardware Requirements

### Microcontroller
- **Raspberry Pi Pico 2** (RP2350, ARM Cortex-M33 dual-core @ 150 MHz)

### Required Peripherals
- **SD Card Module** (SPI interface with CD detect)
- **CNC Machine** (UART, GRBL-compatible controller)
- **Encoder + 3 Buttons** (UI input)
- **VEE PSU Monitor** (ADC feedback)

### Optional
- **Backlight PWM Control** (for graphical LCD)
- **USB Cable** for debugging/monitoring

---

## Display Configuration

The display type and pins are configured in **`include/lcd_config.h`**.

### Quick Start: Change Display Type

Edit `include/lcd_config.h` and uncomment your desired display:

```c
/* Line ~20 in include/lcd_config.h */

/* Currently selected: */
#define LCD_TYPE_MONOCHROME_240x128     1

/* Or change to: */
//#define LCD_TYPE_ST7920_PARALLEL        2      /* 16x2/20x4 parallel */
//#define LCD_TYPE_HD44780_I2C            3      /* 16x2/20x4 I2C */
//#define LCD_TYPE_HD44780_PARALLEL       4      /* 16x2/20x4 parallel */
```

### Display Type Details

#### 1. **240×128 Graphical Monochrome LCD** (Default)
**Type ID**: `LCD_TYPE_MONOCHROME_240x128`

- **Controller**: HD61830B
- **Resolution**: 240 × 128 pixels
- **Colors**: Black & white
- **Interface**: Parallel, 8-bit data bus + 5 control signals
- **Rendering**: Page-based (16 pages × 8 rows each)

**Pin Configuration** (in `lcd_config.h`):
```c
#define LCD_D0 to LCD_D7    0–7      /* Data bus */
#define LCD_RS              9        /* Register Select */
#define LCD_RW              10       /* Read/Write */
#define LCD_E               11       /* Enable */
#define LCD_CS              8        /* Chip Select */
#define LCD_RST             13       /* Reset */
```

**Typical Use**: Full graphical HMI with multi-line text, icons, graphs.

---

#### 2. **ST7920 Character LCD (16×2 or 20×4)**
**Type ID**: `LCD_TYPE_ST7920_PARALLEL`

- **Controller**: ST7920
- **Resolution**: 16×2 or 20×4 characters (5×8 dots each)
- **Interface**: Parallel, 8-bit data bus + 3 control signals (RS, RW, E)
- **Features**: Built-in character ROM, support for custom characters
- **Advantage**: Lower cost, simpler interface than graphical LCD

**Pin Configuration** (in `lcd_config.h`):
```c
#define LCD_CHAR_COLS       16      /* or 20 for 20x4 */
#define LCD_CHAR_ROWS       2       /* or 4 for 20x4 */

#define LCD_D0 to LCD_D7    0–7     /* Data bus */
#define LCD_RS              9       /* Register Select */
#define LCD_RW              10      /* Read/Write */
#define LCD_E               11      /* Enable */
```

**Typical Use**: Simple text-based interface, smaller/budget builds.

---

#### 3. **HD44780 Character LCD with I2C Expander** ⭐ **Recommended for beginners**
**Type ID**: `LCD_TYPE_HD44780_I2C`

- **Controller**: HD44780 (via I2C I/O expander)
- **Expander**: PCF8574 8-bit I/O expander
- **Resolution**: 16×2 or 20×4 characters (5×8 dots each)
- **Interface**: I2C (2-wire: SDA, SCL) — **only 2 GPIO pins!**
- **Data Mode**: 4-bit (high nibble on D4–D7)
- **Backlight**: Controlled via P7 pin of PCF8574

**Pin Configuration** (in `lcd_config.h`):
```c
#define LCD_CHAR_COLS           16      /* or 20 for 20x4 */
#define LCD_CHAR_ROWS           2       /* or 4 for 20x4 */

#define LCD_I2C_ADDR            0x27    /* Typical PCF8574 address */
#define LCD_I2C_PORT            i2c0    /* or i2c1 */
#define LCD_I2C_SDA             4       /* GPIO pin */
#define LCD_I2C_SCL             5       /* GPIO pin */
#define LCD_I2C_FREQ            100000  /* Hz (100 kHz or 400 kHz) */
```

**Finding Your I2C Address**:
The PCF8574 address is set by A0–A2 pins (address selection):
- Jumpers all OFF (open): **0x20**
- Various combinations: **0x20–0x27**

To find your address:
```bash
i2cdetect -y 0      # For Pico i2c0
i2cdetect -y 1      # For Pico i2c1
```

**PCF8574 Pin Mapping**:
| P0–P3 | Data bits D4–D7 (4-bit mode) |
| P4    | Enable (E)                    |
| P5    | Read/Write (RW)               |
| P6    | Register Select (RS)          |
| P7    | Backlight control             |

**Wiring Diagram**:
```
Pico        PCF8574 I2C Module        HD44780 LCD
Pin 4 (SDA) -------- SDA --------- SDA (module)
Pin 5 (SCL) -------- SCL --------- SCL (module)
GND -------- GND ----------- GND
5V --------- VCC ----------- VCC
            (Optional: address jumpers A0-A2)
```

**Advantages**:
- ✅ Only 2 GPIO pins needed
- ✅ Easy integration (standard I2C)
- ✅ Backlight dimming via PWM
- ✅ Common & cheap modules

---

#### 4. **HD44780 Parallel Character LCD**
**Type ID**: `LCD_TYPE_HD44780_PARALLEL`

- **Controller**: HD44780
- **Resolution**: 16×2 or 20×4 characters
- **Interface**: Parallel, 8-bit or 4-bit data bus
- **Interface**: Parallel, 8-bit data + 3 control (RS, RW, E)

**8-Bit Mode Configuration**:
```c
#define LCD_CHAR_COLS       16      /* or 20 for 20x4 */
#define LCD_CHAR_ROWS       2       /* or 4 for 20x4 */

#define LCD_D0 to LCD_D7    0–7     /* Data bus */
#define LCD_RS              9
#define LCD_RW              10
#define LCD_E               11
```

**4-Bit Mode Configuration** (GPIO-efficient):
```c
/* Uncomment in lcd_config.h */
#define LCD_USE_4BIT_MODE

#define LCD_D4              4       /* Data bits D4-D7 only */
#define LCD_D5              5
#define LCD_D6              6
#define LCD_D7              7
#define LCD_RS              9
#define LCD_RW              10
#define LCD_E               11
```

**Advantages**:
- ✅ Uses only 7 GPIO pins in 4-bit mode
- ✅ Parallel interface (no I2C overhead)
- ✅ Direct control

---

## Building & Flashing

### Prerequisites
- **Raspberry Pi Pico 2** connected via USB or CMSIS-DAP debugger
- **Pico SDK** installed (tested with v2.2.0)
- **CMake 3.13+** and **Ninja**
- **VS Code** with Pico extension (recommended)

### Build Steps

1. **Configure Display** (if not using default):
   ```bash
   nano include/lcd_config.h
   # Uncomment desired LCD_TYPE and set pins
   ```

2. **Configure Pin Mapping** (if needed):
   Edit `include/config.h` to match your hardware wiring

3. **Build Project**:
   ```bash
   cd build
   cmake ..
   ninja
   ```

   Or using VS Code:
   - Click **CMake: Configure** 
   - Click **CMake: Build**

4. **Flash to Pico**:

   **Option A: UF2 Drag & Drop** (easiest)
   ```bash
   # Hold BOOTSEL while connecting Pico
   # Drag HMI.uf2 from build/ to the Pico drive
   ```

   **Option B: CMSIS-DAP Debugger**
   ```bash
   cd build
   picotool load -x HMI.uf2
   ```

   **Option C: OpenOCD** (if configured)
   ```bash
   openocd -f interface/cmsis-dap.cfg \
           -f target/rp2350.cfg \
           -c "adapter speed 5000; program build/HMI.elf verify reset exit"
   ```

### Output Files

After successful build:
- **`HMI.elf`** — ELF executable (for debugger)
- **`HMI.uf2`** — UF2 format (drag & drop to Pico)
- **`HMI.hex`** — Intel HEX format
- **`HMI.bin`** — Raw binary

---

## PIN Mapping

### Default Pin Configuration

Edit `include/config.h` to change pin assignments.

#### Data Bus & Control (Graphical LCD - 240×128)
| Pin | Function | GPIO | Notes |
|-----|----------|------|-------|
| D0–D7 | Data Bus | 0–7 | 8-bit parallel data |
| RS | Reg Select | 9 | 0=Command, 1=Data |
| RW | Read/Write | 10 | 0=Write, 1=Read |
| E | Enable | 11 | Clock/latch signal |
| CS | Chip Select | 8 | 0=Active |
| RST | Reset | 13 | 0=Active |

#### Input Controls
| Function | GPIO | Notes |
|----------|------|-------|
| BTN_POWER | 19 | Power/mode button |
| BTN_START | 17 | Start job button |
| BTN_STOP | 18 | Stop button |
| ENC_A | 14 | Rotary encoder A |
| ENC_B | 15 | Rotary encoder B |
| ENC_BTN | 16 | Encoder push button |

#### Communication
| Interface | GPIO | Baud | Notes |
|-----------|------|------|-------|
| CNC UART | TX=20, RX=21 | 115200 | To CNC machine |
| SD SPI | MOSI=23, MISO=24, SCK=22, CS=25 | 25 MHz | SD card |
| VEE PSU | ADC0 (PIN26) | — | PSU feedback |

#### I2C (Character LCD with PCF8574)
| Signal | GPIO | Notes |
|--------|------|-------|
| SDA | 4 | I2C data |
| SCL | 5 | I2C clock |

---

## Known Issues

### Display doesn't initialize
1. **Check pin configuration** in `lcd_config.h` matches your hardware
2. **Check power supply** — LCD needs stable 5V
3. **Check contrast** — Set `LCD_CONTRAST` in config.h (range: 0–63 for graphical LCD)
4. **Use correct I2C address** — Run `i2cdetect -y 0/1` to find PCF8574 address

### I2C display not responding
1. **Check pull-up resistors** — I2C requires 4.7kΩ pull-ups on SDA/SCL
2. **Check I2C frequency** — Start with 100 kHz if unsure
3. **Verify backlight** — PCF8574 P7 controls backlight; ensure it's enabled
4. **Check address jumpers** — Verify A0–A2 match configured address

### Compilation errors
1. **Missing headers** — Ensure `lcd_config.h` is included in source files
2. **Wrong LCD type** — Verify `LCD_TYPE_*` macro is defined
3. **GPIO conflicts** — Ensure no pin is used by multiple peripherals

### Character display shows garbage
1. **Check character LCD dimension** — Ensure `LCD_CHAR_COLS` and `LCD_CHAR_ROWS` match physical display
2. **Check DDRAM addressing** — Different character LCDs have different line addresses
3. **Re-initialize display** — Power cycle and rebuild

---

## Architecture Overview

### Dual-Core Design
- **Core 0**: UI rendering loop (50 Hz), handles input, updates display
- **Core 1**: CNC communication task, UART RX/TX, G-code processing

### Module Structure
```
hmi/
├── HMI.cpp                    # Main entry point
├── lcd_driver/                # Display drivers
│   ├── lcd_driver.c           # Monochrome graphical LCD
│   ├── lcd_st7920.c           # ST7920 character LCD
│   ├── lcd_hd44780_i2c.c      # HD44780 via I2C
│   └── vee_psu.c              # Power supply monitoring
├── gfx_engine/                # Graphics rendering (for graphical LCD)
├── ui_system/                 # HMI screens and state machine
├── input_driver/              # Encoder & button input
├── cnc_backend/               # GRBL communication
├── gcode_streamer/            # G-code file streaming
├── settings/                  # Configuration storage
├── sd_card/                   # SD card file system
├── machine_profiles/          # CNC machine definitions
└── include/
    ├── config.h               # Pin and feature configuration
    └── lcd_config.h           # Display type and pin selection
```

---

## Building for Different Displays

### Example 1: Build with HD44780 I2C (16×2)

```c
// In include/lcd_config.h:
//#define LCD_TYPE_MONOCHROME_240x128     1   // Disable
#define LCD_TYPE_HD44780_I2C            3   // Enable

#define LCD_CHAR_COLS       16
#define LCD_CHAR_ROWS       2
#define LCD_I2C_ADDR        0x27
#define LCD_I2C_PORT        i2c0
#define LCD_I2C_SDA         4
#define LCD_I2C_SCL         5
#define LCD_I2C_FREQ        100000
```

Then build:
```bash
cd build && cmake .. && ninja
```

### Example 2: Build with ST7920 (20×4 parallel)

```c
// In include/lcd_config.h:
//#define LCD_TYPE_MONOCHROME_240x128     1   // Disable
#define LCD_TYPE_ST7920_PARALLEL        2   // Enable

#define LCD_CHAR_COLS       20
#define LCD_CHAR_ROWS       4
// Pins: LCD_D0-7, LCD_RS, LCD_RW, LCD_E (adjust as needed)
```

Build and flash as above.

---

## Getting Help

1. **Check build logs** — CMake output usually indicates missing dependencies
2. **Verify hardware** — Use a multimeter to check power and signal levels
3. **Test with minimal code** — Create a simple test program to isolate issues
4. **Review datasheets** — Consult display controller datasheets for timing details

---

## License

This project is part of the HMI system for CNC machine control.

## Version

- **Firmware**: 0.1
- **SDK**: Pico SDK v2.2.0
- **Target**: Raspberry Pi Pico 2 (RP2350-arm-s)
- **Language**: C/C++17 (mixed mode)
- **Compiler**: GCC arm-none-eabi v14.2.1

---

**Last Updated**: June 2026
