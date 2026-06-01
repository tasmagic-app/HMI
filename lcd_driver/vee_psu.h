#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * vee_psu.h — -15 V VEE Step-Up/Inverting DCDC Controller
 *
 * GP28 (PWM6-A) → gate driver → N-FET → inductor → Schottky → -Vout cap
 * GP26 (ADC0)   ← feedback divider (R1=10k GND-side, R2=68k -Vout-side)
 *
 * Regulation: bang-bang ±1 LSB duty per call, 200 Hz loop
 * Soft-start:  60 steps × 5 ms = 300 ms ramp before handing to regulation
 * Fault:        over-voltage, open-circuit, timeout → PWM off
 */
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    VEE_STATUS_OFF        = 0,
    VEE_STATUS_SOFTSTART  = 1,
    VEE_STATUS_OK         = 2,
    VEE_STATUS_FAULT      = 3,
} vee_status_t;

void         vee_init(void);
void         vee_enable(void);
void         vee_disable(void);
void         vee_update(void);       /* call every VEE_REGULATE_MS */

vee_status_t vee_get_status(void);
uint16_t     vee_get_adc_raw(void);
int32_t      vee_get_vout_mv(void);  /* e.g. -14850 mV */
uint8_t      vee_get_duty(void);

#ifdef __cplusplus
}
#endif
