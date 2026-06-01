/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * machine_profiles.c - CNC Machine Profile System
 */

#include "machine_profiles.h"

/* ─── Factory defaults ──────────────────────────────────────────── */

static const machine_profile_t _default_mill = {
    .type             = MACHINE_MILL,
    .name             = "MILLING",
    .units            = UNITS_MM,
    .max_feed_mm_min  = 5000.0f,
    .default_feed     = 600.0f,
    .max_travel_x     = 300.0f,
    .max_travel_y     = 200.0f,
    .max_travel_z     = 100.0f,
    .max_power        = 24000,
    .default_power    = 12000,
    .min_power        = 0,
    .dynamic_power    = false,
    .tool_number      = 1,
    .tool_diameter_mm = 6.0f,
    .coolant_enabled  = false,
    .safety_flags     = SAFETY_REQUIRE_HOME
                      | SAFETY_SPINDLE_LOCK_JOG,
    .show_spindle     = true,
    .show_feed        = true,
    .show_tool        = true,
    .show_laser_power = false,
    .show_z_depth     = true,
};

static const machine_profile_t _default_laser = {
    .type             = MACHINE_LASER,
    .name             = "LASER",
    .units            = UNITS_MM,
    .max_feed_mm_min  = 10000.0f,
    .default_feed     = 3000.0f,
    .max_travel_x     = 400.0f,
    .max_travel_y     = 400.0f,
    .max_travel_z     = 60.0f,
    .max_power        = LASER_MAX_POWER,
    .default_power    = 500,
    .min_power        = 1,       /* never allow S=0 fire */
    .dynamic_power    = false,   /* user can switch to M4 */
    .tool_number      = 0,
    .tool_diameter_mm = 0.0f,
    .coolant_enabled  = false,
    .safety_flags     = SAFETY_REQUIRE_HOME
                      | SAFETY_LASER_DOOR_INTERLOCK
                      | SAFETY_ESTOP_CLEARS_ALARM,
    .show_spindle     = false,
    .show_feed        = true,
    .show_tool        = false,
    .show_laser_power = true,
    .show_z_depth     = false,
};

/* ─── Runtime mutable copies ────────────────────────────────────── */

static machine_profile_t _profiles[2];
static machine_type_t    _active_type = MACHINE_MILL;

/* ─── State for safety checks ───────────────────────────────────── */

static bool _is_homed         = false;
static bool _door_closed      = true;  /* assume safe on boot */

/* ─── Public API ────────────────────────────────────────────────── */

void profile_init(void) {
    _profiles[MACHINE_MILL]  = _default_mill;
    _profiles[MACHINE_LASER] = _default_laser;
    _active_type             = MACHINE_MILL;
    _is_homed                = false;
    _door_closed             = true;
}

machine_profile_t *profile_get_active(void) {
    return &_profiles[_active_type];
}

void profile_set_active(machine_type_t type) {
    if (type != MACHINE_MILL && type != MACHINE_LASER) return;
    _active_type = type;
    /* Re-apply defaults to runtime copy when switching */
    _profiles[type] = (type == MACHINE_MILL) ? _default_mill : _default_laser;
    _is_homed       = false;  /* require re-home after mode switch */
}

const machine_profile_t *profile_get_default(machine_type_t type) {
    return (type == MACHINE_MILL) ? &_default_mill : &_default_laser;
}

/* ─── Validated setters ─────────────────────────────────────────── */

void profile_set_feed(float f) {
    machine_profile_t *p = profile_get_active();
    p->default_feed = profile_clamp_feed(f);
}

void profile_set_power(uint16_t pw) {
    machine_profile_t *p = profile_get_active();
    p->default_power = profile_clamp_power(pw);
}

void profile_set_tool(uint8_t num) {
    machine_profile_t *p = profile_get_active();
    p->tool_number = num;
}

void profile_set_coolant(bool on) {
    machine_profile_t *p = profile_get_active();
    if (p->type == MACHINE_MILL) p->coolant_enabled = on;
}

/* ─── Safety helpers ────────────────────────────────────────────── */

uint16_t profile_clamp_power(uint16_t pw) {
    const machine_profile_t *p = profile_get_active();
    if (pw < p->min_power) pw = p->min_power;
    if (pw > p->max_power) pw = p->max_power;
    return pw;
}

float profile_clamp_feed(float f) {
    const machine_profile_t *p = profile_get_active();
    if (f < 1.0f)             f = 1.0f;
    if (f > p->max_feed_mm_min) f = p->max_feed_mm_min;
    return f;
}

bool profile_laser_safe_to_fire(void) {
    const machine_profile_t *p = profile_get_active();
    if (p->type != MACHINE_LASER) return false;
    if (p->default_power < p->min_power) return false;
    if ((p->safety_flags & SAFETY_LASER_DOOR_INTERLOCK) && !_door_closed)
        return false;
    return true;
}

bool profile_motion_allowed(void) {
    const machine_profile_t *p = profile_get_active();
    if ((p->safety_flags & SAFETY_REQUIRE_HOME) && !_is_homed) return false;
    return true;
}

/* Called by CNC backend when homing completes */
void profile_set_homed(bool homed) {
    _is_homed = homed;
}

void profile_set_door(bool closed) {
    _door_closed = closed;
}
