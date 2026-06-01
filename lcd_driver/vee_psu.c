/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * vee_psu.c — -15 V VEE DCDC Controller
 *
 * PWM:  GP28 = PWM6 channel A
 *       RP2350 sys_clk = 150 MHz
 *       wrap = 255  →  divider = 150e6 / (100e3 × 256) = 5.859
 *       int=5, frac=14  →  freq = 150e6 / (256 × 5.875) ≈ 99.7 kHz
 *
 * ADC:  GP26 = ADC0, 12-bit, Vref = 3.3 V
 *       target code 2387 ≈ 1.923 V → |Vout| = 1.923 × (10+68)/10 = 15.0 V
 */

#include "vee_psu.h"
#include "hardware/pwm.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

#define PWM_CLK_INT   5u
#define PWM_CLK_FRAC 14u

static vee_status_t _status   = VEE_STATUS_OFF;
static uint8_t      _duty     = 0;
static uint16_t     _adc_raw  = 0;
static uint8_t      _ss_step  = 0;
static uint32_t     _start_ms = 0;
static uint         _slice    = 0;
static uint         _chan     = 0;

static void _set_duty(uint8_t d) {
    if (d > VEE_DUTY_MAX) d = VEE_DUTY_MAX;
    if (d < VEE_DUTY_MIN && d != 0) d = VEE_DUTY_MIN;
    _duty = d;
    pwm_set_chan_level(_slice, _chan, d);
}

static uint16_t _read_adc(void) {
    adc_select_input(ADC_VEE_FB_CH);
    /* Average 4 samples to reduce noise */
    uint32_t acc = 0;
    for (int i = 0; i < 4; i++) acc += adc_read();
    return (uint16_t)(acc >> 2);
}

void vee_init(void) {
    /* ADC */
    adc_init();
    adc_gpio_init(ADC_VEE_FB_PIN);

    /* PWM */
    gpio_set_function(PWM_VEE_PIN, GPIO_FUNC_PWM);
    _slice = pwm_gpio_to_slice_num(PWM_VEE_PIN);
    _chan  = pwm_gpio_to_channel(PWM_VEE_PIN);

    pwm_config cfg = pwm_get_default_config();
    pwm_config_set_wrap(&cfg, VEE_PWM_WRAP);
    pwm_config_set_clkdiv_int_frac(&cfg, PWM_CLK_INT, PWM_CLK_FRAC);
    pwm_init(_slice, &cfg, false);
    pwm_set_chan_level(_slice, _chan, 0);
    _status = VEE_STATUS_OFF;
}

void vee_enable(void) {
    if (_status == VEE_STATUS_SOFTSTART || _status == VEE_STATUS_OK) return;
    _duty    = 0;
    _ss_step = 0;
    _status  = VEE_STATUS_SOFTSTART;
    _start_ms = to_ms_since_boot(get_absolute_time());
    pwm_set_chan_level(_slice, _chan, 0);
    pwm_set_enabled(_slice, true);
}

void vee_disable(void) {
    pwm_set_enabled(_slice, false);
    pwm_set_chan_level(_slice, _chan, 0);
    _duty   = 0;
    _status = VEE_STATUS_OFF;
}

void vee_update(void) {
    if (_status == VEE_STATUS_OFF || _status == VEE_STATUS_FAULT) return;

    _adc_raw = _read_adc();
    uint32_t now = to_ms_since_boot(get_absolute_time());

    /* Over-voltage fault */
    if (_adc_raw > VEE_ADC_FAULT_HI) {
        vee_disable();
        _status = VEE_STATUS_FAULT;
        return;
    }

    /* Timeout fault — never reached regulation */
    if (_status != VEE_STATUS_OK &&
        (now - _start_ms) > VEE_FAULT_MS) {
        vee_disable();
        _status = VEE_STATUS_FAULT;
        return;
    }

    /* Soft-start ramp */
    if (_ss_step < VEE_SOFTSTART_STEPS) {
        uint8_t ramp = (uint8_t)((uint32_t)VEE_DUTY_MIN +
            ((uint32_t)(VEE_DUTY_MAX - VEE_DUTY_MIN) * _ss_step /
             VEE_SOFTSTART_STEPS));
        _set_duty(ramp);
        _ss_step++;
        return;
    }

    /* Closed-loop regulation: ±1 LSB per tick */
    if (_adc_raw < (VEE_ADC_TARGET - VEE_ADC_HYST)) {
        if (_duty < VEE_DUTY_MAX) _set_duty(_duty + 1);
    } else if (_adc_raw > (VEE_ADC_TARGET + VEE_ADC_HYST)) {
        if (_duty > VEE_DUTY_MIN) _set_duty(_duty - 1);
    } else {
        _status = VEE_STATUS_OK;
    }
}

vee_status_t vee_get_status(void)  { return _status;  }
uint16_t     vee_get_adc_raw(void) { return _adc_raw; }
uint8_t      vee_get_duty(void)    { return _duty;    }

int32_t vee_get_vout_mv(void) {
    /* |Vout| = Vadc × (R1+R2)/R1 = Vadc × 7.8
     * Vadc(mV) = _adc_raw × 3300 / 4096
     * |Vout|(mV) = _adc_raw × 3300 × 78 / (4096 × 10) */
    int32_t abs_mv = (int32_t)((uint32_t)_adc_raw * 25740u / 4096u);
    return -abs_mv;
}
