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
 * gfx_engine.h - Framebuffer Graphics Engine
 * 240x64 monochrome, page-organised (8 pages × 240 columns)
 *
 * Coordinate system: origin top-left, X right, Y down.
 * A set pixel = 1 (white/lit); clear = 0.
 */

#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ─── Framebuffer ───────────────────────────────────────────────── */

/* Access the internal framebuffer */
uint8_t *gfx_get_fb(void);

/* Clear entire framebuffer */
void gfx_clear(void);

/* Fill entire framebuffer with 1s */
void gfx_fill(void);

/* ─── Pixel primitives ──────────────────────────────────────────── */

void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/* ─── Shapes ────────────────────────────────────────────────────── */

/* Bresenham line */
void gfx_line(int x0, int y0, int x1, int y1, bool on);

/* Axis-aligned rectangle outline */
void gfx_rect(int x, int y, int w, int h, bool on);

/* Filled rectangle */
void gfx_fill_rect(int x, int y, int w, int h, bool on);

/* Circle outline (Bresenham midpoint) */
void gfx_circle(int cx, int cy, int r, bool on);

/* Horizontal line (fast) */
void gfx_hline(int x, int y, int len, bool on);

/* Vertical line (fast) */
void gfx_vline(int x, int y, int len, bool on);

/* ─── Text ──────────────────────────────────────────────────────── */

/* Draw single character at pixel position, returns advance width */
int gfx_char(int x, int y, char c, bool on);

/* Draw string, returns total pixel width */
int gfx_text(int x, int y, const char *str, bool on);

/* Draw string centred in [x, x+w) */
void gfx_text_center(int x, int y, int w, const char *str, bool on);

/* ─── Icon rendering (procedural) ──────────────────────────────── */

typedef enum {
    ICON_FILES = 0,
    ICON_JOG,
    ICON_RUN,
    ICON_MODE,
    ICON_MILL,
    ICON_LASER,
    ICON_CFG,
    ICON_STAT,
    ICON_COUNT
} icon_id_t;

/* Draw icon at pixel position, size × size box */
void gfx_icon(int x, int y, int size, icon_id_t id, bool on);

/* ─── Invert region ─────────────────────────────────────────────── */
void gfx_invert_rect(int x, int y, int w, int h);

#ifdef __cplusplus
}
#endif
