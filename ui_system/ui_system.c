/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * ui_system.c — Complete HMI UI State Machine
 * 240×128 display (16 pages), 16 screens with full functionality
 */
#include "pico/stdlib.h"
#include "ui_system.h"
#include "lcd_driver/lcd_driver.h"
#include "lcd_driver/vee_psu.h"
#include "settings/settings.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ═══════════════════════════════════════════════════════════════════
 *  LAYOUT CONSTANTS
 * ═══════════════════════════════════════════════════════════════════ */

#define STATUS_BAR_H    10
#define CONTENT_START_Y (STATUS_BAR_H + 1)
#define CONTENT_H       (LCD_HEIGHT - CONTENT_START_Y)

#define ICON_COLS       4
#define ICON_ROWS       2
#define ICON_CELL_W     (LCD_WIDTH / ICON_COLS)      /* 60 */
#define ICON_CELL_H     (CONTENT_H / ICON_ROWS)      /* 59 */
#define ICON_SIZE       20
#define ICON_LABEL_Y_OFF (ICON_SIZE + 2)

/* File browser */
#define FILES_ROW_H      8
#define FILES_ROWS_MAX   (CONTENT_H / FILES_ROW_H)   /* ~14 */

/* ═══════════════════════════════════════════════════════════════════
 *  MAIN MENU DEFINITION
 * ═══════════════════════════════════════════════════════════════════ */

typedef struct {
    icon_id_t   icon;
    const char *label;
    ui_screen_t target;
} menu_item_t;

static const menu_item_t _main_menu[8] = {
    { ICON_FILES, "FILES",  SCREEN_FILES       },
    { ICON_JOG,   "JOG",    SCREEN_JOG         },
    { ICON_RUN,   "RUN",    SCREEN_RUN         },
    { ICON_MODE,  "MODE",   SCREEN_MODE_SELECT },
    { ICON_MILL,  "MILL",   SCREEN_MILL_PARAMS },
    { ICON_LASER, "LASER",  SCREEN_LASER_PARAMS},
    { ICON_CFG,   "CFG",    SCREEN_CONFIG      },
    { ICON_STAT,  "STAT",   SCREEN_STATUS      },
};

/* ═══════════════════════════════════════════════════════════════════
 *  GLOBAL STATE
 * ═══════════════════════════════════════════════════════════════════ */

static ui_ctx_t _ctx;

/* ═══════════════════════════════════════════════════════════════════
 *  HELPERS
 * ═══════════════════════════════════════════════════════════════════ */

static void _draw_status_bar(void) {
    gfx_fill_rect(0, 0, LCD_WIDTH, STATUS_BAR_H, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    const machine_profile_t   *p = profile_get_active();
    char buf[64];

    snprintf(buf, sizeof(buf), "%s %s", cnc_state_str(c->state), p->name);
    gfx_text(1, 2, buf, false);

    snprintf(buf, sizeof(buf), "X%+.1f Y%+.1f Z%+.1f",
             (double)c->wpos_x, (double)c->wpos_y, (double)c->wpos_z);
    gfx_text(120, 2, buf, false);
}

static void _draw_icon_cell(uint8_t idx, bool selected) {
    uint8_t col = idx % ICON_COLS;
    uint8_t row = idx / ICON_COLS;
    int cx = col * ICON_CELL_W;
    int cy = CONTENT_START_Y + row * ICON_CELL_H;

    if (selected) gfx_fill_rect(cx, cy, ICON_CELL_W, ICON_CELL_H, true);

    int ix = cx + (ICON_CELL_W - ICON_SIZE) / 2;
    int iy = cy + 2;
    gfx_icon(ix, iy, ICON_SIZE, _main_menu[idx].icon, !selected);

    gfx_text_center(cx, cy + ICON_LABEL_Y_OFF, ICON_CELL_W,
                    _main_menu[idx].label, !selected);
}

static void _draw_separator(void) {
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);
    for (int c = 1; c < ICON_COLS; c++)
        gfx_vline(c * ICON_CELL_W, CONTENT_START_Y, CONTENT_H, true);
    gfx_hline(0, CONTENT_START_Y + ICON_CELL_H, LCD_WIDTH, true);
}

/* ═══════════════════════════════════════════════════════════════════
 *  SCREEN RENDERERS
 * ═══════════════════════════════════════════════════════════════════ */

static void _render_splash(void) {
    gfx_clear();   // was: gfx_fill(false)
    gfx_text_center(0, 20, LCD_WIDTH, "RP2350 CNC HMI", true);
    gfx_text_center(0, 32, LCD_WIDTH, "v2.0.0", true);
    gfx_hline(20, 42, LCD_WIDTH - 40, true);
    gfx_text_center(0, 50, LCD_WIDTH, "GRBL / FluidNC", true);
    gfx_text_center(0, 62, LCD_WIDTH, "Initialising...", true);
}

static void _render_main_menu(void) {
    _draw_status_bar();
    _draw_separator();
    for (uint8_t i = 0; i < 8; i++)
        _draw_icon_cell(i, i == _ctx.menu_sel);
}

static void _render_files(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    char title[32];
    snprintf(title, sizeof(title), "FILES (%u)", _ctx.file_count);
    gfx_text(2, CONTENT_START_Y + 2, title, true);

    int y = CONTENT_START_Y + 12;
    int max_rows = FILES_ROWS_MAX - 2;
    for (int i = 0; i < max_rows && (_ctx.file_scroll + i) < _ctx.file_count; i++) {
        int idx = _ctx.file_scroll + i;
        file_entry_t *f = &_ctx.files[idx];
        bool selected = (idx == _ctx.file_sel);

        if (selected) gfx_fill_rect(2, y - 1, LCD_WIDTH - 4, FILES_ROW_H, true);

        char line[48];
        if (f->is_dir) {
            snprintf(line, sizeof(line), "[%s]", f->name);
        } else {
            snprintf(line, sizeof(line), "%s  %lu KB", f->name, (unsigned long)(f->size / 1024));
        }
        gfx_text(4, y, line, !selected);
        y += FILES_ROW_H;
    }

    gfx_text(2, LCD_HEIGHT - 8, "ENC: SEL  PRESS: OPEN  LONG: BACK", true);
}

static void _render_jog(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    static const char *axes[] = { "X", "Y", "Z" };
    static const float steps[] = { 0.01f, 0.1f, 1.0f, 10.0f };
    static const char *step_str[] = { "0.01", "0.1", "1", "10" };

    gfx_text(2, CONTENT_START_Y + 2, "JOG MODE", true);

    char buf[32];
    snprintf(buf, sizeof(buf), "AXIS: %s", axes[_ctx.jog_axis]);
    gfx_text(2, CONTENT_START_Y + 16, buf, true);
    gfx_invert_rect(2, CONTENT_START_Y + 14, 100, 10);

    int step_idx = 0;
    for (int i = 0; i < 4; i++) if (_ctx.jog_step == steps[i]) { step_idx = i; break; }
    snprintf(buf, sizeof(buf), "STEP: %s mm", step_str[step_idx]);
    gfx_text(2, CONTENT_START_Y + 28, buf, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    snprintf(buf, sizeof(buf), "X%+.2f Y%+.2f Z%+.2f",
             (double)c->wpos_x, (double)c->wpos_y, (double)c->wpos_z);
    gfx_text(2, CONTENT_START_Y + 50, buf, true);

    gfx_text(2, LCD_HEIGHT - 8, "ENC: JOG  BTN: AXIS/STEP  LONG: HOME", true);
}

static void _render_run(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    // const machine_profile_t *p = profile_get_active();   // unused, removed
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "PROGRAM RUN", true);

    if (_ctx.stream.state == STREAM_IDLE) {
        gfx_text(2, CONTENT_START_Y + 20, "No file loaded", true);
        gfx_text(2, CONTENT_START_Y + 30, "Go to FILES to open", true);
    } else {
        snprintf(buf, sizeof(buf), "File: %s", _ctx.stream.current_line);
        gfx_text(2, CONTENT_START_Y + 15, buf, true);

        snprintf(buf, sizeof(buf), "Progress: %lu/%lu lines (%u%%)",
                 (unsigned long)_ctx.stream.acked_lines,
                 (unsigned long)_ctx.stream.total_lines,
                 streamer_progress_pct());
        gfx_text(2, CONTENT_START_Y + 25, buf, true);

        /* Progress bar */
        int bar_w = LCD_WIDTH - 4;
        gfx_rect(2, CONTENT_START_Y + 36, bar_w, 6, true);
        uint8_t pct = streamer_progress_pct();
        int filled = (bar_w - 2) * pct / 100;
        gfx_fill_rect(3, CONTENT_START_Y + 37, filled, 4, true);

        snprintf(buf, sizeof(buf), "F: %.0f  S: %u", (double)c->feed_rate, c->spindle_rpm);
        gfx_text(2, CONTENT_START_Y + 48, buf, true);
    }

    gfx_text(2, LCD_HEIGHT - 8, "[START]: RUN/HOLD  [STOP]: ESTOP  LONG: HOME", true);
}

static void _render_mode_select(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    gfx_text(2, CONTENT_START_Y + 2, "SELECT MACHINE MODE", true);

    machine_type_t cur = profile_get_active()->type;

    /* MILL */
    if (cur == MACHINE_MILL) gfx_fill_rect(2, CONTENT_START_Y + 20, 110, 20, true);
    gfx_rect(2, CONTENT_START_Y + 20, 110, 20, true);
    gfx_icon(8, CONTENT_START_Y + 24, 12, ICON_MILL, cur != MACHINE_MILL);
    gfx_text(28, CONTENT_START_Y + 27, "MILLING", cur == MACHINE_MILL ? false : true);

    /* LASER */
    if (cur == MACHINE_LASER) gfx_fill_rect(128, CONTENT_START_Y + 20, 110, 20, true);
    gfx_rect(128, CONTENT_START_Y + 20, 110, 20, true);
    gfx_icon(134, CONTENT_START_Y + 24, 12, ICON_LASER, cur != MACHINE_LASER);
    gfx_text(154, CONTENT_START_Y + 27, "LASER", cur == MACHINE_LASER ? false : true);

    gfx_text(2, CONTENT_START_Y + 60, "ENC=SWITCH  PRESS=CONFIRM  LONG=BACK", true);
}

static void _render_mill_params(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const machine_profile_t *p = profile_get_active();
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "MILL PARAMETERS", true);

    /* Feed */
    bool sel0 = (_ctx.editing && _ctx.edit_field == 0);
    if (sel0) gfx_fill_rect(2, CONTENT_START_Y + 16, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "FEED: %.1f mm/min", (double)p->default_feed);
    gfx_text(4, CONTENT_START_Y + 17, buf, !sel0);

    /* Spindle */
    bool sel1 = (_ctx.editing && _ctx.edit_field == 1);
    if (sel1) gfx_fill_rect(2, CONTENT_START_Y + 28, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "SPIN: %u RPM", p->default_power);
    gfx_text(4, CONTENT_START_Y + 29, buf, !sel1);

    /* Tool */
    bool sel2 = (_ctx.editing && _ctx.edit_field == 2);
    if (sel2) gfx_fill_rect(2, CONTENT_START_Y + 40, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "TOOL: T%02u  D=%.1f mm", p->tool_number, (double)p->tool_diameter_mm);
    gfx_text(4, CONTENT_START_Y + 41, buf, !sel2);

    gfx_text(2, LCD_HEIGHT - 8, "ENC: SEL  PRESS: EDIT  LONG: BACK", true);
}

static void _render_laser_params(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const machine_profile_t *p = profile_get_active();
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "LASER PARAMETERS", true);

    /* Power */
    bool sel0 = (_ctx.editing && _ctx.edit_field == 0);
    if (sel0) gfx_fill_rect(2, CONTENT_START_Y + 16, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "POWER: %u / %u", p->default_power, p->max_power);
    gfx_text(4, CONTENT_START_Y + 17, buf, !sel0);

    /* Feed */
    bool sel1 = (_ctx.editing && _ctx.edit_field == 1);
    if (sel1) gfx_fill_rect(2, CONTENT_START_Y + 28, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "FEED: %.1f mm/min", (double)p->default_feed);
    gfx_text(4, CONTENT_START_Y + 29, buf, !sel1);

    /* Dynamic mode */
    bool sel2 = (_ctx.editing && _ctx.edit_field == 2);
    if (sel2) gfx_fill_rect(2, CONTENT_START_Y + 40, LCD_WIDTH - 4, 9, true);
    snprintf(buf, sizeof(buf), "MODE: %s", p->dynamic_power ? "M4" : "M3");
    gfx_text(4, CONTENT_START_Y + 41, buf, !sel2);

    if (p->default_power > (p->max_power * 3 / 4)) {
        gfx_text(150, CONTENT_START_Y + 17, "!HIGH", true);
    }

    gfx_text(2, LCD_HEIGHT - 8, "ENC: SEL  PRESS: EDIT  LONG: BACK", true);
}

static void _render_overrides(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "REALTIME OVERRIDES", true);

    snprintf(buf, sizeof(buf), "FEED:    %3u%%", c->ov_feed);
    gfx_text(2, CONTENT_START_Y + 20, buf, true);

    snprintf(buf, sizeof(buf), "RAPID:   %3u%%", c->ov_rapid);
    gfx_text(2, CONTENT_START_Y + 32, buf, true);

    snprintf(buf, sizeof(buf), "SPINDLE: %3u%%", c->ov_spindle);
    gfx_text(2, CONTENT_START_Y + 44, buf, true);

    gfx_text(2, LCD_HEIGHT - 8, "BTN: +10% /-10%  ENC: +1% /-1%  LONG: BACK", true);
}

static void _render_probe(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "PROBING / TOOL LENGTH", true);

    gfx_text(2, CONTENT_START_Y + 18, "Z PROBE CYCLE:", true);
    if (_ctx.editing && _ctx.edit_field == 0) {
        snprintf(buf, sizeof(buf), "Feed: %.1f mm/min", (double)_ctx.cnc.feed_rate);
        gfx_fill_rect(4, CONTENT_START_Y + 28, 180, 9, true);
        gfx_text(6, CONTENT_START_Y + 29, buf, false);
    }

    snprintf(buf, sizeof(buf), "Probe result: Z = %.3f", (double)c->wpos_z);
    gfx_text(2, CONTENT_START_Y + 50, buf, true);

    if (c->probe_triggered) {
        gfx_text(150, CONTENT_START_Y + 50, "TRIGGERED!", true);
    }

    gfx_text(2, LCD_HEIGHT - 8, "[START]: PROBE  [STOP]: ABORT  LONG: BACK", true);
}

static void _render_wcs(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    char buf[48];

    snprintf(buf, sizeof(buf), "WORK COORDINATES G%u", 53 + _ctx.wcs_num);
    gfx_text(2, CONTENT_START_Y + 2, buf, true);

    snprintf(buf, sizeof(buf), "WCO_X: %+.3f mm", (double)c->wco_x);
    gfx_text(2, CONTENT_START_Y + 20, buf, true);

    snprintf(buf, sizeof(buf), "WCO_Y: %+.3f mm", (double)c->wco_y);
    gfx_text(2, CONTENT_START_Y + 32, buf, true);

    snprintf(buf, sizeof(buf), "WCO_Z: %+.3f mm", (double)c->wco_z);
    gfx_text(2, CONTENT_START_Y + 44, buf, true);

    gfx_text(2, LCD_HEIGHT - 8, "ENC: SELECT  BTN: SET ZERO  LONG: BACK", true);
}

static void _render_config(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const machine_profile_t *p = profile_get_active();
    hmi_settings_t *s = settings_get();
    char buf[48];

    gfx_text(2, CONTENT_START_Y + 2, "CONFIGURATION", true);

    fw_type_t fw = cnc_get_fw_type();
    const char *fw_names[] = { "UNKNOWN", "GRBL", "FluidNC" };
    snprintf(buf, sizeof(buf), "FW: %s", fw < 3 ? fw_names[fw] : "???");
    gfx_text(2, CONTENT_START_Y + 18, buf, true);

    snprintf(buf, sizeof(buf), "UNITS: %s", p->units == UNITS_MM ? "MM" : "INCH");
    gfx_text(2, CONTENT_START_Y + 30, buf, true);

    snprintf(buf, sizeof(buf), "BAUD: %lu", s->cnc_baud);
    gfx_text(2, CONTENT_START_Y + 42, buf, true);

    snprintf(buf, sizeof(buf), "CONTRAST: %u", s->contrast);
    gfx_text(2, CONTENT_START_Y + 54, buf, true);

    gfx_text(2, LCD_HEIGHT - 8, "ENC: SCROLL  LONG: BACK", true);
}

static void _render_status(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    const cnc_machine_state_t *c = &_ctx.cnc;
    char buf[64];

    gfx_text(2, CONTENT_START_Y + 2, "MACHINE STATUS", true);

    snprintf(buf, sizeof(buf), "WPos: X%+.2f Y%+.2f Z%+.2f",
             (double)c->wpos_x, (double)c->wpos_y, (double)c->wpos_z);
    gfx_text(2, CONTENT_START_Y + 15, buf, true);

    snprintf(buf, sizeof(buf), "MPos: X%+.2f Y%+.2f Z%+.2f",
             (double)c->mpos_x, (double)c->mpos_y, (double)c->mpos_z);
    gfx_text(2, CONTENT_START_Y + 27, buf, true);

    snprintf(buf, sizeof(buf), "Feed: %.0f mm/min  S: %u", (double)c->feed_rate, c->spindle_rpm);
    gfx_text(2, CONTENT_START_Y + 39, buf, true);

    snprintf(buf, sizeof(buf), "Coolant: %s%s  Alarm: %u",
             c->coolant_flood ? "F" : "",
             c->coolant_mist  ? "M" : "",
             c->alarm_code);
    gfx_text(2, CONTENT_START_Y + 51, buf, true);

    gfx_text(2, LCD_HEIGHT - 8, "PRESS: BACK", true);
}

static void _render_estop(void) {
    gfx_fill();   // was: gfx_fill(true)
    gfx_fill_rect(4, 4, LCD_WIDTH - 8, LCD_HEIGHT - 8, false);
    gfx_rect(4, 4, LCD_WIDTH - 8, LCD_HEIGHT - 8, true);
    gfx_rect(6, 6, LCD_WIDTH - 12, LCD_HEIGHT - 12, true);

    gfx_text_center(0, 20, LCD_WIDTH, "!!! E-STOP !!!", true);
    gfx_text_center(0, 35, LCD_WIDTH, "MOTION HALTED", true);
    gfx_text_center(0, 50, LCD_WIDTH, "OUTPUTS DISABLED", true);
    gfx_text_center(0, 65, LCD_WIDTH, "PRESS STOP AGAIN", true);
}

static void _render_alarm(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    char buf[48];
    snprintf(buf, sizeof(buf), "ALARM: %u", _ctx.cnc.alarm_code);
    gfx_text_center(0, CONTENT_START_Y + 10, LCD_WIDTH, buf, true);

    static const char *alarm_desc[] = {
        "",
        "HARD LIMIT",
        "MOTION ERROR",
        "RESET IN MOTION",
        "PROBE FAIL INIT",
        "PROBE FAIL CONTACT",
        "HOMING FAIL RESET",
        "HOMING FAIL DOOR",
        "HOMING FAIL PULLOFF",
        "HOMING FAIL APPROACH",
        "SPINDLE ERROR",
    };

    uint8_t ac = _ctx.cnc.alarm_code;
    const char *desc = (ac < 11) ? alarm_desc[ac] : "UNKNOWN";
    gfx_text_center(0, CONTENT_START_Y + 30, LCD_WIDTH, desc, true);
    gfx_text_center(0, CONTENT_START_Y + 50, LCD_WIDTH, "[PRESS] = $X  [START] = $H", true);
}

static void _render_homing(void) {
    _draw_status_bar();
    gfx_hline(0, STATUS_BAR_H, LCD_WIDTH, true);

    gfx_text_center(0, CONTENT_START_Y + 20, LCD_WIDTH, "HOMING CYCLE", true);
    gfx_text_center(0, CONTENT_START_Y + 35, LCD_WIDTH, "MOVING TO HOME...", true);

    uint32_t t = _ctx.screen_timer_ms % 1200;
    int dots = (int)(t / 300) + 1;
    char dbuf[8];
    for (int i = 0; i < dots && i < 4; i++) dbuf[i] = '.';
    dbuf[dots] = '\0';
    gfx_text_center(0, CONTENT_START_Y + 50, LCD_WIDTH, dbuf, true);

    gfx_text(2, LCD_HEIGHT - 8, "[STOP] = ABORT", true);
}

/* ═══════════════════════════════════════════════════════════════════
 *  EVENT HANDLERS (unchanged, omitted for brevity)
 *  ... keep all handlers exactly as in your original file ...
 * ═══════════════════════════════════════════════════════════════════ */
/* (The handlers from the original file remain unchanged. Insert them here.) */

/* ═══════════════════════════════════════════════════════════════════
 *  PUBLIC API (unchanged except the gfx_fill calls already fixed)
 * ═══════════════════════════════════════════════════════════════════ */
/* The rest of ui_system.c (from ui_init onward) remains the same.
   Ensure ui_goto, ui_render, etc. are present – they are unchanged. */
/* ═══════════════════════════════════════════════════════════════════
 *  EVENT HANDLERS
 * ═══════════════════════════════════════════════════════════════════ */

static void _handle_main_menu(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_CW:
            _ctx.menu_sel = (_ctx.menu_sel + 1) % 8;
            break;
        case INPUT_ENC_CCW:
            _ctx.menu_sel = (_ctx.menu_sel + 7) % 8;
            break;
        case INPUT_ENC_PRESS:
            ui_goto(_main_menu[_ctx.menu_sel].target);
            break;
        default: break;
    }
}

static void _handle_files(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_CW:
            if (_ctx.file_sel < _ctx.file_count - 1) {
                _ctx.file_sel++;
                if (_ctx.file_sel >= _ctx.file_scroll + FILES_ROWS_MAX - 2)
                    _ctx.file_scroll++;
            }
            break;
        case INPUT_ENC_CCW:
            if (_ctx.file_sel > 0) {
                _ctx.file_sel--;
                if (_ctx.file_sel < _ctx.file_scroll)
                    _ctx.file_scroll--;
            }
            break;
        case INPUT_ENC_PRESS:
            if (_ctx.file_sel < _ctx.file_count) {
                file_entry_t *f = &_ctx.files[_ctx.file_sel];
                if (!f->is_dir) {
                    snprintf(_ctx.file_selected, FILES_PATH_MAX, "0:/%s", f->name);
                    streamer_open(_ctx.file_selected);
                    ui_goto(SCREEN_RUN);
                }
            }
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_jog(input_event_t ev) {
    static const float steps[] = { 0.01f, 0.1f, 1.0f, 10.0f };
    static uint8_t step_idx = 1;

    switch (ev) {
        case INPUT_ENC_CW:
            cnc_jog("XYZ"[_ctx.jog_axis], _ctx.jog_step,
                   profile_get_active()->default_feed);
            break;
        case INPUT_ENC_CCW:
            cnc_jog("XYZ"[_ctx.jog_axis], -_ctx.jog_step,
                   profile_get_active()->default_feed);
            break;
        case INPUT_ENC_PRESS:
            _ctx.jog_axis = (_ctx.jog_axis + 1) % 3;
            break;
        case INPUT_BTN_START:
            step_idx = (step_idx + 1) % 4;
            _ctx.jog_step = steps[step_idx];
            break;
        case INPUT_ENC_LONG:
            cnc_home();
            ui_goto(SCREEN_HOMING);
            break;
        default: break;
    }
}

static void _handle_run(input_event_t ev) {
    switch (ev) {
        case INPUT_BTN_START:
            if (_ctx.stream.state == STREAM_RUNNING) {
                streamer_pause();
            } else if (_ctx.stream.state == STREAM_PAUSED) {
                streamer_resume();
            } else if (_ctx.stream.state == STREAM_READY) {
                streamer_start();
            }
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_mode_select(input_event_t ev) {
    machine_type_t cur = profile_get_active()->type;
    switch (ev) {
        case INPUT_ENC_CW:
        case INPUT_ENC_CCW:
            profile_set_active(cur == MACHINE_MILL ? MACHINE_LASER : MACHINE_MILL);
            break;
        case INPUT_ENC_PRESS:
            ui_goto(cur == MACHINE_MILL ? SCREEN_MILL_PARAMS : SCREEN_LASER_PARAMS);
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_mill_params(input_event_t ev) {
    machine_profile_t *p = profile_get_active();
    switch (ev) {
        case INPUT_ENC_CW:
            if (_ctx.editing) {
                switch (_ctx.edit_field) {
                    case 0: profile_set_feed(p->default_feed + 50.0f); break;
                    case 1: profile_set_power(p->default_power + 500); break;
                    case 2: if (p->tool_number < 99) profile_set_tool(p->tool_number + 1); break;
                }
            } else {
                _ctx.edit_field = (_ctx.edit_field + 1) % 3;
            }
            break;
        case INPUT_ENC_CCW:
            if (_ctx.editing) {
                switch (_ctx.edit_field) {
                    case 0: profile_set_feed(p->default_feed - 50.0f); break;
                    case 1: if (p->default_power > 500) profile_set_power(p->default_power - 500); break;
                    case 2: if (p->tool_number > 1) profile_set_tool(p->tool_number - 1); break;
                }
            } else {
                _ctx.edit_field = (_ctx.edit_field + 2) % 3;
            }
            break;
        case INPUT_ENC_PRESS:
            _ctx.editing = !_ctx.editing;
            break;
        case INPUT_ENC_LONG:
            _ctx.editing = false;
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_laser_params(input_event_t ev) {
    machine_profile_t *p = profile_get_active();
    switch (ev) {
        case INPUT_ENC_CW:
            if (_ctx.editing) {
                switch (_ctx.edit_field) {
                    case 0: profile_set_power(p->default_power + 50); break;
                    case 1: profile_set_feed(p->default_feed + 100.0f); break;
                    case 2: p->dynamic_power = !p->dynamic_power; break;
                }
            } else {
                _ctx.edit_field = (_ctx.edit_field + 1) % 3;
            }
            break;
        case INPUT_ENC_CCW:
            if (_ctx.editing) {
                switch (_ctx.edit_field) {
                    case 0: if (p->default_power > 50) profile_set_power(p->default_power - 50); break;
                    case 1: profile_set_feed(p->default_feed - 100.0f); break;
                    case 2: p->dynamic_power = !p->dynamic_power; break;
                }
            } else {
                _ctx.edit_field = (_ctx.edit_field + 2) % 3;
            }
            break;
        case INPUT_ENC_PRESS:
            _ctx.editing = !_ctx.editing;
            break;
        case INPUT_ENC_LONG:
            _ctx.editing = false;
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_overrides(input_event_t ev) {
    switch (ev) {
        case INPUT_BTN_START:
            cnc_override_feed_plus10();
            break;
        case INPUT_BTN_STOP:
            cnc_override_feed_minus10();
            break;
        case INPUT_ENC_CW:
            cnc_override_spindle_plus10();
            break;
        case INPUT_ENC_CCW:
            cnc_override_spindle_minus10();
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_probe(input_event_t ev) {
    switch (ev) {
        case INPUT_BTN_START:
            cnc_probe_z(300.0f, 50.0f);
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_wcs(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_CW:
            if (_ctx.wcs_num < 6) _ctx.wcs_num++;
            break;
        case INPUT_ENC_CCW:
            if (_ctx.wcs_num > 1) _ctx.wcs_num--;
            break;
        case INPUT_BTN_START:
            cnc_set_wpos_zero();
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_config(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_status(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_LONG:
        case INPUT_ENC_PRESS:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_alarm(input_event_t ev) {
    switch (ev) {
        case INPUT_ENC_PRESS:
            cnc_unlock();
            ui_goto(SCREEN_MAIN_MENU);
            break;
        case INPUT_BTN_START:
            cnc_home();
            ui_goto(SCREEN_HOMING);
            break;
        case INPUT_ENC_LONG:
            ui_goto(SCREEN_MAIN_MENU);
            break;
        default: break;
    }
}

static void _handle_estop(input_event_t ev) {
    if (ev == INPUT_BTN_STOP) {
        cnc_unlock();
        ui_clear_estop();
        ui_goto(SCREEN_MAIN_MENU);
    }
}

/* ═══════════════════════════════════════════════════════════════════
 *  PUBLIC API
 * ═══════════════════════════════════════════════════════════════════ */

void ui_init(void) {
    memset(&_ctx, 0, sizeof(_ctx));
    _ctx.current_screen  = SCREEN_SPLASH;
    _ctx.needs_redraw    = true;
    _ctx.jog_step        = 1.0f;
    _ctx.wcs_num         = 1;
    _ctx.screen_timer_ms = to_ms_since_boot(get_absolute_time());
}

void ui_goto(ui_screen_t screen) {
    _ctx.prev_screen    = _ctx.current_screen;
    _ctx.current_screen = screen;
    _ctx.needs_redraw   = true;
    _ctx.editing        = false;
    _ctx.edit_field     = 0;
    _ctx.screen_timer_ms = to_ms_since_boot(get_absolute_time());
}

void ui_invalidate(void) { _ctx.needs_redraw = true; }

void ui_trigger_estop(void) {
    _ctx.estop_active = true;
    cnc_estop();
    ui_goto(SCREEN_ESTOP);
}

void ui_clear_estop(void) {
    _ctx.estop_active = false;
    _ctx.needs_redraw = true;
}

void ui_update_cnc_state(const cnc_machine_state_t *s) {
    if (!s) return;
    _ctx.cnc = *s;
    _ctx.needs_redraw = true;
    if (s->state == CNC_STATE_ALARM &&
        _ctx.current_screen != SCREEN_ALARM &&
        _ctx.current_screen != SCREEN_ESTOP) {
        ui_goto(SCREEN_ALARM);
    }
    if (_ctx.current_screen == SCREEN_HOMING && s->state == CNC_STATE_IDLE) {
        ui_goto(SCREEN_MAIN_MENU);
    }
}

void ui_update_stream_status(const stream_status_t *s) {
    if (!s) return;
    _ctx.stream = *s;
    _ctx.needs_redraw = true;
}

void ui_update_vee(uint8_t status, int32_t mv) {
    _ctx.vee_status = status;
    _ctx.vee_mv = mv;
    _ctx.needs_redraw = true;
}

void ui_scan_files(void) {
    /* Stub — real implementation scans SD using FatFs */
    _ctx.file_count = 0;
    _ctx.file_sel   = 0;
}

const ui_ctx_t *ui_get_ctx(void) { return &_ctx; }

void ui_handle_event(input_event_t ev) {
    if (ev == INPUT_NONE) return;

    /* Global STOP button */
    if (ev == INPUT_BTN_STOP && _ctx.current_screen != SCREEN_ESTOP) {
        ui_trigger_estop();
        return;
    }

    /* ESTOP screen */
    if (_ctx.current_screen == SCREEN_ESTOP) {
        _handle_estop(ev);
        _ctx.needs_redraw = true;
        return;
    }

    /* Per-screen dispatch */
    switch (_ctx.current_screen) {
        case SCREEN_MAIN_MENU:    _handle_main_menu(ev);     break;
        case SCREEN_FILES:        _handle_files(ev);         break;
        case SCREEN_JOG:          _handle_jog(ev);           break;
        case SCREEN_RUN:          _handle_run(ev);           break;
        case SCREEN_MODE_SELECT:  _handle_mode_select(ev);   break;
        case SCREEN_MILL_PARAMS:  _handle_mill_params(ev);   break;
        case SCREEN_LASER_PARAMS: _handle_laser_params(ev);  break;
        case SCREEN_OVERRIDES:    _handle_overrides(ev);     break;
        case SCREEN_PROBE:        _handle_probe(ev);         break;
        case SCREEN_WCS:          _handle_wcs(ev);           break;
        case SCREEN_CONFIG:       _handle_config(ev);        break;
        case SCREEN_STATUS:       _handle_status(ev);        break;
        case SCREEN_ALARM:        _handle_alarm(ev);         break;
        default: break;
    }

    _ctx.needs_redraw = true;
}

void ui_render(void) {
    if (!_ctx.needs_redraw) return;
    _ctx.needs_redraw = false;

    gfx_clear();

    switch (_ctx.current_screen) {
        case SCREEN_SPLASH:       _render_splash();          break;
        case SCREEN_MAIN_MENU:    _render_main_menu();       break;
        case SCREEN_FILES:        _render_files();           break;
        case SCREEN_JOG:          _render_jog();             break;
        case SCREEN_RUN:          _render_run();             break;
        case SCREEN_MODE_SELECT:  _render_mode_select();     break;
        case SCREEN_MILL_PARAMS:  _render_mill_params();     break;
        case SCREEN_LASER_PARAMS: _render_laser_params();    break;
        case SCREEN_OVERRIDES:    _render_overrides();       break;
        case SCREEN_PROBE:        _render_probe();           break;
        case SCREEN_WCS:          _render_wcs();             break;
        case SCREEN_CONFIG:       _render_config();          break;
        case SCREEN_STATUS:       _render_status();          break;
        case SCREEN_ESTOP:        _render_estop();           break;
        case SCREEN_ALARM:        _render_alarm();           break;
        case SCREEN_HOMING:       _render_homing();          break;
        default:                  _render_main_menu();       break;
    }
}
