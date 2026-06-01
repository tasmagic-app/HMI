#pragma once
/*
 * input_driver.h - Rotary Encoder + Button Input Driver
 * Debounced, ISR-driven encoder + polling-based button handler
 */

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ─── Event types ───────────────────────────────────────────────── */

typedef enum {
    INPUT_NONE = 0,
    INPUT_ENC_CW,         /* Encoder clockwise      */
    INPUT_ENC_CCW,        /* Encoder counter-CW     */
    INPUT_ENC_PRESS,      /* Encoder button press   */
    INPUT_ENC_LONG,       /* Encoder long press     */
    INPUT_BTN_START,      /* START/PAUSE button     */
    INPUT_BTN_STOP,       /* STOP (e-stop) button   */
    INPUT_BTN_POWER,      /* POWER button           */
    INPUT_BTN_START_LONG, /* Long press START       */
    INPUT_BTN_POWER_LONG, /* Long press POWER       */
} input_event_t;

/* ─── Public API ────────────────────────────────────────────────── */

/* Initialise GPIOs, register ISR for encoder */
void input_init(void);

/* Call once per UI loop tick — updates button state, queues events */
void input_update(void);

/* Retrieve one event from queue (returns INPUT_NONE if empty) */
input_event_t input_get_event(void);

/* Peek without consuming */
input_event_t input_peek_event(void);

/* Flush the event queue */
void input_flush(void);

#ifdef __cplusplus
}
#endif
