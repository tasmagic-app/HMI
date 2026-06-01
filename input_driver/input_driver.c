/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * 
 * input_driver.c - Rotary Encoder + Button Driver
 *
 * Encoder: quadrature decoded in GPIO ISR, events queued.
 * Buttons: polled every UI tick with debounce + long-press detection.
 */

#include "input_driver.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include "pico/critical_section.h"

/* ─── Event queue ───────────────────────────────────────────────── */

#define EVT_QUEUE_SIZE 16

typedef struct {
    input_event_t buf[EVT_QUEUE_SIZE];
    volatile uint8_t head;
    volatile uint8_t tail;
} evt_queue_t;

static evt_queue_t _q;
static critical_section_t _cs;

static void _enqueue(input_event_t ev) {
    critical_section_enter_blocking(&_cs);
    uint8_t next = (_q.head + 1) % EVT_QUEUE_SIZE;
    if (next != _q.tail) {
        _q.buf[_q.head] = ev;
        _q.head = next;
    }
    critical_section_exit(&_cs);
}

/* ─── Encoder state ─────────────────────────────────────────────── */

static volatile int8_t  _enc_acc   = 0;
static volatile uint8_t _enc_state = 0;

/*
 * Full-step quadrature table.
 * _enc_state = (last_A << 1) | last_B
 * transition → direction
 */
static const int8_t _enc_table[16] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
   -1,  0,  0,  1,
    0,  1, -1,  0
};

static void _enc_isr(uint gpio, uint32_t events) {
    (void)gpio; (void)events;
    uint8_t a = (uint8_t)gpio_get(ENC_A);
    uint8_t b = (uint8_t)gpio_get(ENC_B);
    uint8_t new_state = (a << 1) | b;
    int8_t  delta = _enc_table[(_enc_state << 2) | new_state];
    _enc_state = new_state;
    _enc_acc  += delta;
    if (_enc_acc >= 4) {
        _enqueue(INPUT_ENC_CW);
        _enc_acc = 0;
    } else if (_enc_acc <= -4) {
        _enqueue(INPUT_ENC_CCW);
        _enc_acc = 0;
    }
}

/* ─── Button state machine ──────────────────────────────────────── */

typedef struct {
    uint       pin;
    input_event_t press_ev;
    input_event_t long_ev;
    bool       active_low;
    bool       last_raw;
    bool       debounced;
    bool       pressed;
    uint32_t   press_time_ms;
    uint32_t   debounce_end_ms;
    bool       long_fired;
} btn_state_t;

#define BTN_COUNT 4

static btn_state_t _buttons[BTN_COUNT] = {
    { ENC_BTN,   INPUT_ENC_PRESS,      INPUT_ENC_LONG,       true, false, false, false, 0, 0, false },
    { BTN_START, INPUT_BTN_START,      INPUT_BTN_START_LONG, true, false, false, false, 0, 0, false },
    { BTN_STOP,  INPUT_BTN_STOP,       INPUT_NONE,           true, false, false, false, 0, 0, false },
    { BTN_POWER, INPUT_BTN_POWER,      INPUT_BTN_POWER_LONG, true, false, false, false, 0, 0, false },
};

/* ─── Public ────────────────────────────────────────────────────── */

void input_init(void) {
    critical_section_init(&_cs);

    gpio_init(ENC_A); gpio_set_dir(ENC_A, GPIO_IN); gpio_pull_up(ENC_A);
    gpio_init(ENC_B); gpio_set_dir(ENC_B, GPIO_IN); gpio_pull_up(ENC_B);

    /* Encoder ISR on both edges of A and B */
    gpio_set_irq_enabled_with_callback(ENC_A,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true, _enc_isr);
    gpio_set_irq_enabled(ENC_B,
        GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);

    for (int i = 0; i < BTN_COUNT; i++) {
        gpio_init(_buttons[i].pin);
        gpio_set_dir(_buttons[i].pin, GPIO_IN);
        gpio_pull_up(_buttons[i].pin);
    }

    _enc_state = (uint8_t)(gpio_get(ENC_A) << 1 | gpio_get(ENC_B));
}

void input_update(void) {
    uint32_t now = to_ms_since_boot(get_absolute_time());

    for (int i = 0; i < BTN_COUNT; i++) {
        btn_state_t *b = &_buttons[i];
        bool raw = gpio_get(b->pin) == 0;  /* active-low */

        /* Debounce: start timer on edge */
        if (raw != b->last_raw) {
            b->last_raw      = raw;
            b->debounce_end_ms = now + DEBOUNCE_MS;
        }

        if (now < b->debounce_end_ms) continue;  /* still debouncing */

        bool prev = b->debounced;
        b->debounced = raw;

        if (b->debounced && !prev) {
            /* Falling edge (press) */
            b->pressed       = true;
            b->press_time_ms = now;
            b->long_fired    = false;

        } else if (!b->debounced && prev) {
            /* Rising edge (release) */
            if (b->pressed && !b->long_fired) {
                _enqueue(b->press_ev);
            }
            b->pressed = false;

        } else if (b->pressed && !b->long_fired) {
            /* Held — check long press */
            if (b->long_ev != INPUT_NONE &&
                (now - b->press_time_ms) >= LONG_PRESS_MS) {
                b->long_fired = true;
                _enqueue(b->long_ev);
            }
        }
    }
}

input_event_t input_get_event(void) {
    critical_section_enter_blocking(&_cs);
    if (_q.head == _q.tail) {
        critical_section_exit(&_cs);
        return INPUT_NONE;
    }
    input_event_t ev = _q.buf[_q.tail];
    _q.tail = (_q.tail + 1) % EVT_QUEUE_SIZE;
    critical_section_exit(&_cs);
    return ev;
}

input_event_t input_peek_event(void) {
    critical_section_enter_blocking(&_cs);
    input_event_t ev = (_q.head == _q.tail) ? INPUT_NONE : _q.buf[_q.tail];
    critical_section_exit(&_cs);
    return ev;
}

void input_flush(void) {
    critical_section_enter_blocking(&_cs);
    _q.head = _q.tail = 0;
    critical_section_exit(&_cs);
}
