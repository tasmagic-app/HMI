#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * ui_system.h — HMI State Machine + Icon Grid + All Screens
 * Display: 240 × 128  (16 pages × 240 columns)
 */
#include "config.h"
#include "gfx_engine/gfx_engine.h"
#include "input_driver/input_driver.h"
#include "cnc_backend/cnc_backend.h"
#include "machine_profiles/machine_profiles.h"
#include "gcode_streamer/gcode_streamer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ── Screens ────────────────────────────────────────────────────── */
typedef enum {
    SCREEN_MAIN_MENU    =  0,
    SCREEN_FILES        =  1,   /* SD file browser            */
    SCREEN_JOG          =  2,
    SCREEN_RUN          =  3,   /* job run + progress         */
    SCREEN_MODE_SELECT  =  4,
    SCREEN_MILL_PARAMS  =  5,
    SCREEN_LASER_PARAMS =  6,
    SCREEN_OVERRIDES    =  7,   /* feed/spindle overrides     */
    SCREEN_PROBE        =  8,   /* Z probe / tool length      */
    SCREEN_WCS          =  9,   /* work coordinate offsets    */
    SCREEN_CONFIG       = 10,
    SCREEN_STATUS       = 11,
    SCREEN_ESTOP        = 12,
    SCREEN_ALARM        = 13,
    SCREEN_HOMING       = 14,
    SCREEN_SPLASH       = 15,
    SCREEN_COUNT
} ui_screen_t;

/* ── File browser entry ──────────────────────────────────────── */
typedef struct {
    char     name[FILES_NAME_MAX];
    bool     is_dir;
    uint32_t size;
} file_entry_t;

/* ── UI context ─────────────────────────────────────────────── */
typedef struct {
    ui_screen_t  current_screen;
    ui_screen_t  prev_screen;
    bool         needs_redraw;
    bool         system_enabled;
    bool         job_running;
    bool         estop_active;
    uint32_t     screen_timer_ms;

    /* Main menu */
    uint8_t  menu_sel;

    /* Jog */
    float    jog_step;
    uint8_t  jog_axis;

    /* Files */
    file_entry_t files[FILES_MAX_ENTRIES];
    uint8_t      file_count;
    uint8_t      file_sel;
    uint8_t      file_scroll;           /* top visible row        */
    char         file_selected[FILES_PATH_MAX];

    /* Run / stream */
    stream_status_t stream;

    /* Param editing (shared) */
    bool     editing;
    uint8_t  edit_field;
    uint8_t  edit_field_max;

    /* WCS */
    uint8_t  wcs_num;            /* 1-6 */

    /* CNC state snapshot */
    cnc_machine_state_t cnc;

    /* VEE PSU */
    uint8_t  vee_status;         /* vee_status_t cast */
    int32_t  vee_mv;
} ui_ctx_t;

/* ── Public API ─────────────────────────────────────────────── */
void       ui_init(void);
void       ui_handle_event(input_event_t ev);
void       ui_render(void);
void       ui_invalidate(void);
void       ui_goto(ui_screen_t screen);
void       ui_trigger_estop(void);
void       ui_clear_estop(void);
void       ui_update_cnc_state(const cnc_machine_state_t *s);
void       ui_update_stream_status(const stream_status_t *s);
void       ui_update_vee(uint8_t status, int32_t mv);
void       ui_scan_files(void);
const ui_ctx_t *ui_get_ctx(void);

#ifdef __cplusplus
}
#endif
