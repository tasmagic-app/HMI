#pragma once
/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * machine_profiles.h - CNC Machine Profile System
 */

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MACHINE_MILL  = 0,
    MACHINE_LASER = 1,
} machine_type_t;

typedef enum {
    UNITS_MM   = 0,
    UNITS_INCH = 1,
} units_t;

#define SAFETY_REQUIRE_HOME          (1u << 0)
#define SAFETY_LASER_DOOR_INTERLOCK  (1u << 1)
#define SAFETY_SPINDLE_LOCK_JOG      (1u << 2)
#define SAFETY_COOLANT_ON_SPINDLE    (1u << 3)
#define SAFETY_ESTOP_CLEARS_ALARM    (1u << 4)

typedef struct {
    machine_type_t  type;
    char            name[16];
    units_t         units;
    float           max_feed_mm_min;
    float           default_feed;
    float           max_travel_x;
    float           max_travel_y;
    float           max_travel_z;
    uint16_t        max_power;
    uint16_t        default_power;
    uint16_t        min_power;
    bool            dynamic_power;
    uint8_t         tool_number;
    float           tool_diameter_mm;
    bool            coolant_enabled;
    uint32_t        safety_flags;
    bool            show_spindle;
    bool            show_feed;
    bool            show_tool;
    bool            show_laser_power;
    bool            show_z_depth;
} machine_profile_t;

void                     profile_init(void);
machine_profile_t       *profile_get_active(void);
void                     profile_set_active(machine_type_t type);
const machine_profile_t *profile_get_default(machine_type_t type);

void     profile_set_feed(float feed_mm_min);
void     profile_set_power(uint16_t power);
void     profile_set_tool(uint8_t tool_num);
void     profile_set_coolant(bool on);

/* State updates from CNC backend */
void     profile_set_homed(bool homed);
void     profile_set_door(bool closed);

/* Safety */
bool     profile_laser_safe_to_fire(void);
bool     profile_motion_allowed(void);
uint16_t profile_clamp_power(uint16_t p);
float    profile_clamp_feed(float f);

#ifdef __cplusplus
}
#endif
