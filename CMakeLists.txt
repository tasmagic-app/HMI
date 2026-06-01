# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(HMI C CXX ASM)

set(PICO_CXX_ENABLE_EXCEPTIONS 1)

set(PICO_CXX_ENABLE_RTTI 1)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(HMI 
    HMI.cpp
    lcd_driver/lcd_driver.c
    lcd_driver/vee_psu.c
    lcd_driver/lcd_st7920.c
    lcd_driver/lcd_hd44780_i2c.c
    gfx_engine/gfx_engine.c
    input_driver/input_driver.c
    cnc_backend/cnc_backend.c
    ui_system/ui_system.c
    gcode_streamer/gcode_streamer.c
    settings/settings.c
    sd_card/sd_card.c
    machine_profiles/machine_profiles.c
    fatfs/ff.c
    fatfs/ffsystem.c
    fatfs/ffunicode.c
    fatfs/diskio.c
)

pico_set_program_name(HMI "HMI")
pico_set_program_version(HMI "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(HMI 0)
pico_enable_stdio_usb(HMI 0)

# Add the standard library to the build
target_link_libraries(HMI
        pico_stdlib
        pico_multicore
        pico_stdio_uart
        pico_stdio_usb
        hardware_pwm
        hardware_uart
        hardware_spi
        hardware_i2c
        hardware_adc
        hardware_gpio
        hardware_flash)

# Add the standard include files to the build
target_include_directories(HMI PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/include
        ${CMAKE_CURRENT_LIST_DIR}/lcd_driver
        ${CMAKE_CURRENT_LIST_DIR}/gfx_engine
        ${CMAKE_CURRENT_LIST_DIR}/input_driver
        ${CMAKE_CURRENT_LIST_DIR}/machine_profiles
        ${CMAKE_CURRENT_LIST_DIR}/cnc_backend
        ${CMAKE_CURRENT_LIST_DIR}/ui_system
        ${CMAKE_CURRENT_LIST_DIR}/gcode_streamer
        ${CMAKE_CURRENT_LIST_DIR}/settings
        ${CMAKE_CURRENT_LIST_DIR}/sd_card
        ${CMAKE_CURRENT_LIST_DIR}/fatfs
)

pico_add_extra_outputs(HMI)

