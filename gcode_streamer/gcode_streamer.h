#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * 
 * gcode_streamer.h — Flow-Controlled G-code File Streamer
 *
 * Implements GRBL's character-counting flow control protocol:
 *   - Track bytes in GRBL RX buffer (capacity = GCODE_RX_CAPACITY = 127).
 *   - Send next line only if (in_flight_bytes + line_length + 1) ≤ capacity.
 *   - Each "ok" response frees the bytes of the line that was acknowledged.
 *   - Each "error:N" response frees bytes AND records the error.
 *
 * This is more reliable than counting "ok" responses 1:1 because
 * it accounts for GRBL's look-ahead planner.
 *
 * Usage:
 *   streamer_open("0:/job.nc");       // open file
 *   in main loop: streamer_update();  // call every UI tick
 *   streamer_start();                 // begin sending lines
 *   streamer_pause() / resume() / abort()
 */

#include "config.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    STREAM_IDLE    = 0,  /* no file loaded          */
    STREAM_READY   = 1,  /* file open, not started  */
    STREAM_RUNNING = 2,  /* actively streaming      */
    STREAM_PAUSED  = 3,  /* hold, will resume       */
    STREAM_DONE    = 4,  /* all lines sent + ack'd  */
    STREAM_ERROR   = 5,  /* error from GRBL         */
    STREAM_ABORTED = 6,  /* user abort              */
} stream_state_t;

typedef struct {
    stream_state_t state;
    uint32_t       total_lines;    /* total lines in file        */
    uint32_t       sent_lines;     /* lines sent so far          */
    uint32_t       acked_lines;    /* lines acknowledged (ok)    */
    uint8_t        in_flight;      /* bytes currently in-flight  */
    uint8_t        last_error;     /* last GRBL error code       */
    char           current_line[GCODE_LINE_MAX];
    uint32_t       elapsed_ms;
} stream_status_t;

/* Open a G-code file from SD card.  path = FatFs path e.g. "0:/job.nc" */
hmi_err_t streamer_open(const char *path);

/* Close file and reset state */
void streamer_close(void);

/* Start streaming (must have called open first) */
hmi_err_t streamer_start(void);

/* Pause/resume/abort */
void streamer_pause(void);
void streamer_resume(void);
void streamer_abort(void);

/*
 * Update loop — call every UI tick (20 ms).
 * Sends next line(s) when buffer space available.
 * Must also be called with each GRBL response line via:
 *   streamer_feed_response(line)
 */
void streamer_update(void);
void streamer_feed_response(const char *grbl_line);

/* Get current status snapshot */
void streamer_get_status(stream_status_t *out);

/* Progress 0–100 (based on sent_lines / total_lines) */
uint8_t streamer_progress_pct(void);

#ifdef __cplusplus
}
#endif

