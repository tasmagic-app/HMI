#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * cnc_backend.h — CNC Controller UART Abstraction
 * Supports: GRBL 1.1 (AVR/STM32) and FluidNC (ESP32)
 */
#include "config.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Firmware type ─────────────────────────────────────────────── */
typedef enum {
    FW_UNKNOWN = 0,
    FW_GRBL    = 1,
    FW_FLUIDNC = 2,
} fw_type_t;

/* ── Machine state ─────────────────────────────────────────────── */
typedef enum {
    CNC_STATE_UNKNOWN = 0,
    CNC_STATE_IDLE,
    CNC_STATE_RUN,
    CNC_STATE_HOLD,
    CNC_STATE_JOG,
    CNC_STATE_ALARM,
    CNC_STATE_DOOR,
    CNC_STATE_CHECK,
    CNC_STATE_HOME,
    CNC_STATE_SLEEP,
    CNC_STATE_ESTOP,
} cnc_state_t;

typedef struct {
    cnc_state_t state;
    /* Work position (G54 + WCO) */
    float  wpos_x, wpos_y, wpos_z;
    /* Machine (absolute) position */
    float  mpos_x, mpos_y, mpos_z;
    /* Work coordinate offset */
    float  wco_x, wco_y, wco_z;
    /* Motion */
    float    feed_rate;       /* current feed rate mm/min   */
    uint16_t spindle_rpm;
    uint16_t laser_power;
    /* Override levels (percent: 10–200 feed, 10–200 rapid, 0–200 spindle) */
    uint8_t  ov_feed;         /* 100 = nominal              */
    uint8_t  ov_rapid;
    uint8_t  ov_spindle;
    /* Accessory state */
    bool spindle_on;
    bool spindle_ccw;
    bool coolant_flood;
    bool coolant_mist;
    bool probe_triggered;
    /* Buffer */
    uint8_t  planner_avail;   /* available planner blocks   */
    uint8_t  rx_avail;        /* available RX buffer bytes  */
    /* Alarm / error */
    uint8_t  alarm_code;
    uint8_t  error_code;
    /* Homed flags: bit0=X, bit1=Y, bit2=Z */
    uint8_t  homed_mask;
    /* Raw last line */
    char     raw_status[128];
    uint32_t last_update_ms;
} cnc_machine_state_t;

/* ── Callback ──────────────────────────────────────────────────── */
typedef void (*cnc_line_cb_t)(const char *line);

/* ── Core API ──────────────────────────────────────────────────── */
void      cnc_init(void);
void      cnc_update(cnc_line_cb_t cb);
hmi_err_t cnc_send(const char *cmd);
hmi_err_t cnc_sendf(const char *fmt, ...);
void      cnc_request_status(void);
void      cnc_get_state(cnc_machine_state_t *out);
fw_type_t cnc_get_fw_type(void);
const char *cnc_state_str(cnc_state_t s);

/* ── Motion ────────────────────────────────────────────────────── */
hmi_err_t cnc_home(void);
hmi_err_t cnc_home_axis(char axis);          /* $H (axis)        */
hmi_err_t cnc_unlock(void);                  /* $X               */
hmi_err_t cnc_estop(void);                   /* 0x18             */
hmi_err_t cnc_feed_hold(void);               /* !                */
hmi_err_t cnc_cycle_start(void);             /* ~                */
hmi_err_t cnc_jog(char axis, float dist, float feed);
hmi_err_t cnc_jog_xy(float dx, float dy, float feed);
hmi_err_t cnc_jog_cancel(void);             /* 0x85             */
hmi_err_t cnc_goto_wpos(float x, float y, float z, float feed);
hmi_err_t cnc_set_wpos_zero(void);          /* G10 L20 P1 X0Y0Z0 */
hmi_err_t cnc_set_wpos_axis_zero(char axis);

/* ── Work Coordinates (G54-G59) ────────────────────────────────── */
hmi_err_t cnc_select_wcs(uint8_t n);         /* n=1..6 → G54..G59 */
hmi_err_t cnc_set_wcs_here(uint8_t n, char axis, float val);

/* ── Probing ───────────────────────────────────────────────────── */
hmi_err_t cnc_probe_z(float feed, float max_travel); /* G38.2 Z   */
hmi_err_t cnc_probe_cancel(void);

/* ── Tool ──────────────────────────────────────────────────────── */
hmi_err_t cnc_tool_change(uint8_t tool_num); /* Mxx Txx (M6 Tnn) */
hmi_err_t cnc_set_tool_length(float offset); /* G43.1 Zx         */

/* ── Spindle / Laser ───────────────────────────────────────────── */
hmi_err_t cnc_spindle_on(uint16_t rpm);
hmi_err_t cnc_spindle_on_ccw(uint16_t rpm);  /* M4               */
hmi_err_t cnc_spindle_off(void);
hmi_err_t cnc_laser_on(uint16_t power, bool dynamic);
hmi_err_t cnc_laser_off(void);

/* ── Coolant ───────────────────────────────────────────────────── */
hmi_err_t cnc_coolant_flood_on(void);
hmi_err_t cnc_coolant_mist_on(void);
hmi_err_t cnc_coolant_off(void);

/* ── Realtime Overrides ────────────────────────────────────────── */
/*  GRBL realtime override bytes:
 *    0x90 feed reset 100%    0x91 feed +10%    0x92 feed -10%
 *    0x93 feed +1%           0x94 feed -1%
 *    0x95 rapid 100%         0x96 rapid 50%    0x97 rapid 25%
 *    0x99 spindle reset 100% 0x9A spindle+10%  0x9B spindle-10%
 *    0x9C spindle +1%        0x9D spindle -1%
 */
void cnc_override_feed_reset(void);
void cnc_override_feed_plus10(void);
void cnc_override_feed_minus10(void);
void cnc_override_feed_plus1(void);
void cnc_override_feed_minus1(void);
void cnc_override_rapid_reset(void);
void cnc_override_rapid_half(void);
void cnc_override_rapid_quarter(void);
void cnc_override_spindle_reset(void);
void cnc_override_spindle_plus10(void);
void cnc_override_spindle_minus10(void);

/* ── Parsers (also used by tests) ──────────────────────────────── */
bool cnc_parse_grbl_status(const char *line, cnc_machine_state_t *out);
bool cnc_parse_fluidnc_json(const char *line, cnc_machine_state_t *out);

#ifdef __cplusplus
}
#endif
