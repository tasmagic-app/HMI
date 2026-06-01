/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * 
 * Architecture:
 *   Core 0: UI loop (50 Hz), input, render, LCD flush, VEE regulation
 *   Core 1: CNC UART RX processing (non-blocking)
 */

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/watchdog.h"

#include "include/config.h"
#include "lcd_driver/lcd_driver.h"
#include "lcd_driver/vee_psu.h"
#include "gfx_engine/gfx_engine.h"
#include "input_driver/input_driver.h"
#include "machine_profiles/machine_profiles.h"
#include "cnc_backend/cnc_backend.h"
#include "ui_system/ui_system.h"
#include "gcode_streamer/gcode_streamer.h"
#include "settings/settings.h"
#include "sd_card/sd_card.h"

/* ── Shared state (Core 0 ↔ Core 1) ──────────────────────────────── */

static volatile cnc_machine_state_t _shared_cnc;
static volatile stream_status_t     _shared_stream;
static volatile bool                _cnc_updated = false;
static volatile bool                _stream_updated = false;

/* ── Core 1: CNC UART task ──────────────────────────────────────── */

static void _cnc_rx_callback(const char *line) {
    /* Called by cnc_update() for every complete line */
    cnc_get_state((cnc_machine_state_t *)&_shared_cnc);
    _cnc_updated = true;

    /* Also feed to streamer for flow control acks */
    streamer_feed_response(line);
    streamer_get_status((stream_status_t *)&_shared_stream);
    _stream_updated = true;
}

static void _core1_entry(void) {
    cnc_init();
    for (;;) {
        cnc_update(_cnc_rx_callback);
        sleep_ms(1);
    }
}

/* ── Boot splash ────────────────────────────────────────────────── */

static void _splash(void) {
    gfx_clear();
    gfx_text_center(0, 20, LCD_WIDTH, "RP2350 CNC HMI", true);
    gfx_text_center(0, 32, LCD_WIDTH, "v2.0.0 INDUSTRIAL", true);
    gfx_hline(20, 42, LCD_WIDTH - 40, true);
    gfx_text_center(0, 50, LCD_WIDTH, "GRBL / FluidNC", true);
    gfx_text_center(0, 62, LCD_WIDTH, "SD Card + Streaming", true);
    gfx_text_center(0, 75, LCD_WIDTH, "Initialising...", true);
    lcd_flush(gfx_get_fb());
    sleep_ms(2000);
}

/* ── Main (Core 0) ──────────────────────────────────────────────── */

int main(void) {
    stdio_init_all();

    /* LCD init (includes VEE PSU startup) */
    lcd_init();

    /* Graphics */
    gfx_clear();

    /* Settings from Flash */
    settings_init();
    hmi_settings_t *sett = settings_get();
    lcd_set_contrast(sett->contrast);

    /* Machine profiles */
    profile_init();
    if (sett->machine_type == MACHINE_LASER) {
        profile_set_active(MACHINE_LASER);
    }

    /* Input */
    input_init();

    /* SD card */
    sd_card_type_t sd_type = sd_init();
    (void)sd_type;  /* card type for debugging */

    /* UI */
    ui_init();

    /* Splash */
    _splash();

    /* Launch Core 1 for CNC UART */
    multicore_launch_core1(_core1_entry);

    /* Watchdog: 2 second timeout */
    watchdog_enable(2000, true);

    /* ── Main loop (Core 0) ────────────────────────────────────── */

    uint32_t last_ui_tick = 0;
    uint32_t last_vee_tick = 0;

    for (;;) {
        uint32_t now = to_ms_since_boot(get_absolute_time());

        /* ── VEE regulation every 5 ms ── */
        if (now - last_vee_tick >= VEE_REGULATE_MS) {
            last_vee_tick = now;
            vee_update();
            ui_update_vee(vee_get_status(), vee_get_vout_mv());
        }

        /* ── Propagate CNC state from Core 1 ── */
        if (_cnc_updated) {
            _cnc_updated = false;
            ui_update_cnc_state((const cnc_machine_state_t *)&_shared_cnc);
        }

        if (_stream_updated) {
            _stream_updated = false;
            ui_update_stream_status((const stream_status_t *)&_shared_stream);
        }

        /* ── 50 Hz UI tick ── */
        if (now - last_ui_tick >= UI_LOOP_MS) {
            last_ui_tick = now;

            /* Input */
            input_update();
            input_event_t ev;
            while ((ev = input_get_event()) != INPUT_NONE) {
                ui_handle_event(ev);
            }

            /* Streaming update */
            streamer_update();
            streamer_get_status((stream_status_t *)&_shared_stream);
            ui_update_stream_status((const stream_status_t *)&_shared_stream);

            /* Render & flush */
            ui_render();
            lcd_flush(gfx_get_fb());

            /* Kick watchdog */
            watchdog_update();
        }

        /* ── Tight loop / power save ── */
        __wfe();
    }

    return 0;
}
