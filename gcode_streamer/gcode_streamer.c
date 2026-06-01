/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * gcode_streamer.c — Flow-Controlled G-code Streamer
 *
 * GRBL character-counting protocol:
 *   in_flight = sum of bytes sent but not yet acknowledged.
 *   A line is "in flight" from the moment it's sent until "ok" arrives.
 *   We may send multiple lines as long as in_flight < GCODE_RX_CAPACITY.
 *   Each "ok" removes the oldest in-flight line's byte count.
 *
 * In-flight queue: circular buffer of line lengths (max GCODE_PLANNER entries).
 * File I/O: FatFs f_gets() reads one text line per call.
 */

#include <stdlib.h>        /* for atoi() */
#include "pico/stdlib.h"   /* for to_ms_since_boot, get_absolute_time */
#include "gcode_streamer.h"
#include "cnc_backend/cnc_backend.h"
#include "../fatfs/ff.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

/* ── In-flight queue ─────────────────────────────────────────── */

#define INFLIGHT_MAX  (GCODE_PLANNER + 2)

typedef struct {
    uint8_t len[INFLIGHT_MAX];  /* byte count of each sent line */
    uint8_t head;
    uint8_t tail;
    uint8_t count;
} inflight_q_t;

static inflight_q_t _q;
static uint8_t      _in_flight_bytes = 0;

static void _q_push(uint8_t len) {
    if (_q.count >= INFLIGHT_MAX) return;
    _q.len[_q.head] = len;
    _q.head = (_q.head + 1) % INFLIGHT_MAX;
    _q.count++;
    _in_flight_bytes += len;
}

static uint8_t _q_pop(void) {
    if (_q.count == 0) return 0;
    uint8_t len = _q.len[_q.tail];
    _q.tail = (_q.tail + 1) % INFLIGHT_MAX;
    _q.count--;
    if (_in_flight_bytes >= len) _in_flight_bytes -= len;
    else                         _in_flight_bytes  = 0;
    return len;
}

/* ── State ───────────────────────────────────────────────────── */

static FIL          _file;
static bool         _file_open     = false;
static stream_state_t _state       = STREAM_IDLE;
static uint32_t     _total_lines   = 0;
static uint32_t     _sent_lines    = 0;
static uint32_t     _acked_lines   = 0;
static uint8_t      _last_error    = 0;
static uint32_t     _start_ms      = 0;
static char         _cur_line[GCODE_LINE_MAX];
static bool         _line_pending  = false;

/* ── Helpers ─────────────────────────────────────────────────── */

/* Strip comments, whitespace, return effective length (0 = skip line) */
static uint8_t _prepare_line(char *line) {
    /* Remove ; comment */
    char *semi = strchr(line, ';');
    if (semi) *semi = '\0';
    /* Remove ( ) comment blocks */
    char *op = strchr(line, '(');
    char *cp = strchr(line, ')');
    if (op && cp && cp > op) {
        memmove(op, cp + 1, strlen(cp + 1) + 1);
    }
    /* Trim trailing whitespace */
    int len = (int)strlen(line);
    while (len > 0 && (line[len-1] == '\r' || line[len-1] == '\n' ||
                       line[len-1] == ' '  || line[len-1] == '\t')) {
        line[--len] = '\0';
    }
    /* Skip blank lines */
    bool all_space = true;
    for (int i = 0; i < len; i++) {
        if (!isspace((uint8_t)line[i])) { all_space = false; break; }
    }
    return (all_space || len == 0) ? 0 : (uint8_t)(len + 1); /* +1 for \n */
}

/* Count total lines in file (rewind after) */
static uint32_t _count_lines(void) {
    uint32_t n = 0;
    char buf[GCODE_LINE_MAX];
    f_lseek(&_file, 0);
    while (f_gets(buf, sizeof(buf), &_file)) {
        if (_prepare_line(buf)) n++;
    }
    f_lseek(&_file, 0);
    return n;
}

/* ── Public API ──────────────────────────────────────────────── */

hmi_err_t streamer_open(const char *path) {
    streamer_close();
    FRESULT fr = f_open(&_file, path, FA_READ | FA_OPEN_EXISTING);
    if (fr != FR_OK) return HMI_ERR_NOFILE;
    _file_open   = true;
    _total_lines = _count_lines();
    _sent_lines  = 0;
    _acked_lines = 0;
    _last_error  = 0;
    _line_pending = false;
    memset(&_q, 0, sizeof(_q));
    _in_flight_bytes = 0;
    _state = STREAM_READY;
    return HMI_OK;
}

void streamer_close(void) {
    if (_file_open) { f_close(&_file); _file_open = false; }
    _state        = STREAM_IDLE;
    _total_lines  = 0;
    _sent_lines   = 0;
    _acked_lines  = 0;
    _last_error   = 0;
    _line_pending = false;
    memset(&_q, 0, sizeof(_q));
    _in_flight_bytes = 0;
}

hmi_err_t streamer_start(void) {
    if (_state != STREAM_READY) return HMI_ERR_INVALID;
    f_lseek(&_file, 0);
    _state    = STREAM_RUNNING;
    _start_ms = to_ms_since_boot(get_absolute_time());
    return HMI_OK;
}

void streamer_pause(void) {
    if (_state == STREAM_RUNNING) {
        cnc_feed_hold();
        _state = STREAM_PAUSED;
    }
}

void streamer_resume(void) {
    if (_state == STREAM_PAUSED) {
        cnc_cycle_start();
        _state = STREAM_RUNNING;
    }
}

void streamer_abort(void) {
    cnc_estop();
    streamer_close();
    _state = STREAM_ABORTED;
}

void streamer_feed_response(const char *grbl_line) {
    if (!grbl_line) return;

    if (strncmp(grbl_line, "ok", 2) == 0) {
        _q_pop();
        _acked_lines++;
        if (_acked_lines >= _total_lines && _state == STREAM_RUNNING) {
            _state = STREAM_DONE;
        }
    } else if (strncmp(grbl_line, "error:", 6) == 0) {
        _last_error = (uint8_t)atoi(grbl_line + 6);
        _q_pop();
        _acked_lines++;
        _state = STREAM_ERROR;
    }
}

void streamer_update(void) {
    if (_state != STREAM_RUNNING) return;
    if (!_file_open) return;

    for (int burst = 0; burst < 4; burst++) {
        if (!_line_pending) {
            if (f_eof(&_file)) {
                if (_q.count == 0) _state = STREAM_DONE;
                return;
            }
            if (!f_gets(_cur_line, sizeof(_cur_line), &_file)) {
                if (_q.count == 0) _state = STREAM_DONE;
                return;
            }
        }

        uint8_t len = _prepare_line(_cur_line);
        if (len == 0) {
            _line_pending = false;
            continue;
        }

        if ((_in_flight_bytes + len) > GCODE_RX_CAPACITY) {
            _line_pending = true;
            return;
        }
        if (_q.count >= INFLIGHT_MAX) {
            _line_pending = true;
            return;
        }

        cnc_send(_cur_line);
        _q_push(len);
        _sent_lines++;
        _line_pending = false;
    }
}

void streamer_get_status(stream_status_t *out) {
    if (!out) return;
    out->state       = _state;
    out->total_lines = _total_lines;
    out->sent_lines  = _sent_lines;
    out->acked_lines = _acked_lines;
    out->in_flight   = _in_flight_bytes;
    out->last_error  = _last_error;
    strncpy(out->current_line, _cur_line, GCODE_LINE_MAX - 1);
    out->elapsed_ms  = (_state >= STREAM_RUNNING)
                       ? (to_ms_since_boot(get_absolute_time()) - _start_ms)
                       : 0;
}

uint8_t streamer_progress_pct(void) {
    if (_total_lines == 0) return 0;
    if (_acked_lines >= _total_lines) return 100;
    return (uint8_t)(_acked_lines * 100u / _total_lines);
}