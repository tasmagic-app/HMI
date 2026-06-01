/*
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
 * gfx_engine.c - Monochrome Framebuffer Graphics Engine
 *
 * Framebuffer layout: fb[page * LCD_WIDTH + col]
 *   page  = y / 8  (0-7)
 *   bit   = y % 8  (LSB = top of page)
 *   col   = x      (0-239)
 */

#include "gfx_engine.h"
#include "font5x7.h"
#include <stdlib.h>  /* abs */
#include <string.h>    /* memset, strlen */


/* ─── Framebuffer ───────────────────────────────────────────────── */

static uint8_t _fb[FB_SIZE];

uint8_t *gfx_get_fb(void) { return _fb; }

void gfx_clear(void) { memset(_fb, 0x00, FB_SIZE); }

void gfx_fill(void)  { memset(_fb, 0xFF, FB_SIZE); }

/* ─── Pixel ─────────────────────────────────────────────────────── */

void gfx_set_pixel(int x, int y, bool on) {
    if ((unsigned)x >= LCD_WIDTH || (unsigned)y >= LCD_HEIGHT) return;
    uint8_t *byte = &_fb[(y / 8) * LCD_WIDTH + x];
    uint8_t  bit  = (uint8_t)(1u << (y % 8));
    if (on) *byte |= bit;
    else    *byte &= ~bit;
}

bool gfx_get_pixel(int x, int y) {
    if ((unsigned)x >= LCD_WIDTH || (unsigned)y >= LCD_HEIGHT) return false;
    return (_fb[(y / 8) * LCD_WIDTH + x] >> (y % 8)) & 1;
}

/* ─── Fast horizontal/vertical lines ───────────────────────────── */

void gfx_hline(int x, int y, int len, bool on) {
    for (int i = 0; i < len; i++) gfx_set_pixel(x + i, y, on);
}

void gfx_vline(int x, int y, int len, bool on) {
    for (int i = 0; i < len; i++) gfx_set_pixel(x, y + i, on);
}

/* ─── Bresenham line ────────────────────────────────────────────── */

void gfx_line(int x0, int y0, int x1, int y1, bool on) {
    int dx =  abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        gfx_set_pixel(x0, y0, on);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { if (x0 == x1) break; err += dy; x0 += sx; }
        if (e2 <= dx) { if (y0 == y1) break; err += dx; y0 += sy; }
    }
}

/* ─── Rectangles ────────────────────────────────────────────────── */

void gfx_rect(int x, int y, int w, int h, bool on) {
    gfx_hline(x,         y,         w, on);
    gfx_hline(x,         y + h - 1, w, on);
    gfx_vline(x,         y,         h, on);
    gfx_vline(x + w - 1, y,         h, on);
}

void gfx_fill_rect(int x, int y, int w, int h, bool on) {
    for (int row = y; row < y + h; row++) gfx_hline(x, row, w, on);
}

/* ─── Circle (Bresenham midpoint) ───────────────────────────────── */

void gfx_circle(int cx, int cy, int r, bool on) {
    int x = 0, y = r, d = 3 - 2 * r;
    while (y >= x) {
        gfx_set_pixel(cx + x, cy + y, on); gfx_set_pixel(cx - x, cy + y, on);
        gfx_set_pixel(cx + x, cy - y, on); gfx_set_pixel(cx - x, cy - y, on);
        gfx_set_pixel(cx + y, cy + x, on); gfx_set_pixel(cx - y, cy + x, on);
        gfx_set_pixel(cx + y, cy - x, on); gfx_set_pixel(cx - y, cy - x, on);
        x++;
        if (d > 0) { y--; d += 4 * (x - y) + 10; }
        else        d += 4 * x + 6;
    }
}

/* ─── Invert ────────────────────────────────────────────────────── */

void gfx_invert_rect(int x, int y, int w, int h) {
    for (int row = y; row < y + h && row < LCD_HEIGHT; row++) {
        for (int col = x; col < x + w && col < LCD_WIDTH; col++) {
            uint8_t *b = &_fb[(row / 8) * LCD_WIDTH + col];
            *b ^= (uint8_t)(1u << (row % 8));
        }
    }
}

/* ─── Text ──────────────────────────────────────────────────────── */

int gfx_char(int x, int y, char c, bool on) {
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *glyph = font5x7[(uint8_t)(c - 0x20)];
    for (int col = 0; col < FONT5X7_CHAR_W; col++) {
        uint8_t bits = glyph[col];
        for (int row = 0; row < FONT5X7_CHAR_H; row++) {
            gfx_set_pixel(x + col, y + row, on && ((bits >> row) & 1));
        }
    }
    return FONT5X7_ADVANCE;
}

int gfx_text(int x, int y, const char *str, bool on) {
    int cx = x;
    while (*str) { cx += gfx_char(cx, y, *str++, on); }
    return cx - x;
}

void gfx_text_center(int x, int y, int w, const char *str, bool on) {
    int tw = (int)strlen(str) * FONT5X7_ADVANCE - FONT5X7_SPACING;
    int ox = x + (w - tw) / 2;
    gfx_text(ox < x ? x : ox, y, str, on);
}

/* ═══════════════════════════════════════════════════════════════════
 *  PROCEDURAL ICON RENDERING
 *  All icons drawn from geometric primitives — no image arrays.
 *  Size parameter is the outer bounding box (square).
 * ═══════════════════════════════════════════════════════════════════ */

/* FILES icon: folder shape with lines */
static void _icon_files(int x, int y, int s, bool on) {
    int m = s / 2;
    /* Folder body */
    gfx_rect(x + 2, y + s / 4, s - 4, s * 3 / 4, on);
    /* Folder tab */
    gfx_fill_rect(x + 2, y + s / 4 - 3, m / 2 + 2, 4, on);
    /* Document lines */
    int lx = x + 5, ly = y + s / 4 + 4;
    for (int i = 0; i < 3; i++) {
        gfx_hline(lx, ly + i * 4, s - 10, on);
    }
}

/* JOG icon: 4-directional cross arrows */
static void _icon_jog(int x, int y, int s, bool on) {
    int cx = x + s / 2, cy = y + s / 2;
    int arm = s / 3;
    /* Cross */
    gfx_hline(cx - arm, cy, arm * 2 + 1, on);
    gfx_vline(cx, cy - arm, arm * 2 + 1, on);
    /* Arrow heads */
    int t = 3;
    gfx_line(cx - arm, cy, cx - arm + t, cy - t, on);
    gfx_line(cx - arm, cy, cx - arm + t, cy + t, on);
    gfx_line(cx + arm, cy, cx + arm - t, cy - t, on);
    gfx_line(cx + arm, cy, cx + arm - t, cy + t, on);
    gfx_line(cx, cy - arm, cx - t, cy - arm + t, on);
    gfx_line(cx, cy - arm, cx + t, cy - arm + t, on);
    gfx_line(cx, cy + arm, cx - t, cy + arm - t, on);
    gfx_line(cx, cy + arm, cx + t, cy + arm - t, on);
}

/* RUN icon: right-pointing play triangle */
static void _icon_run(int x, int y, int s, bool on) {
    int pad = s / 5;
    int x0 = x + pad, y0 = y + pad;
    int x1 = x + s - pad, y1 = y + s / 2;
    /* Filled triangle via horizontal scanlines */
    for (int row = y0; row <= y + s - pad; row++) {
        float t = (float)(row - y0) / (float)((y + s - pad) - y0 + 1);
        int left  = x0;
        int right = (int)(x0 + (x1 - x0) * (row <= y1
                    ? (float)(row - y0) / (float)(y1 - y0 + 1)
                    : 1.0f - (float)(row - y1) / (float)((y + s - pad) - y1 + 1)));
        (void)t;
        gfx_hline(left, row, right - left + 1, on);
    }
}

/* MODE icon: two overlapping circles (mode switch symbol) */
static void _icon_mode(int x, int y, int s, bool on) {
    int r = s / 4;
    gfx_circle(x + s / 3,     y + s / 2, r, on);
    gfx_circle(x + s * 2 / 3, y + s / 2, r, on);
    /* Arrow arc between circles */
    gfx_line(x + s / 2, y + s / 2 - r, x + s / 2 + 4, y + s / 2 - r - 3, on);
    gfx_line(x + s / 2, y + s / 2 - r, x + s / 2 - 2, y + s / 2 - r - 4, on);
}

/* MILL icon: end-mill cutter shape */
static void _icon_mill(int x, int y, int s, bool on) {
    int cx = x + s / 2;
    /* Shank */
    gfx_rect(cx - 3, y + 2, 7, s / 2, on);
    /* Flutes (3 angled lines) */
    int fy = y + s / 2 + 2;
    int fbot = y + s - 3;
    for (int i = 0; i < 3; i++) {
        int lx = cx - 3 + i * 3;
        gfx_line(lx, fy, cx - 3 + (i + 1) * 3 - 1, fbot, on);
    }
    /* Tip flat */
    gfx_hline(cx - 3, fbot, 7, on);
}

/* LASER icon: starburst / beam emitter */
static void _icon_laser(int x, int y, int s, bool on) {
    int cx = x + s / 2, cy = y + s / 2;
    int inner = s / 6, outer = s / 2 - 2;
    /* 8 rays */
    static const int dx8[] = { 1, 1, 0,-1,-1,-1, 0, 1 };
    static const int dy8[] = { 0, 1, 1, 1, 0,-1,-1,-1 };
    for (int i = 0; i < 8; i++) {
        gfx_line(cx + dx8[i] * inner, cy + dy8[i] * inner,
                 cx + dx8[i] * outer, cy + dy8[i] * outer, on);
    }
    /* Central circle */
    gfx_circle(cx, cy, inner, on);
}

/* CFG icon: gear shape (simplified) */
static void _icon_cfg(int x, int y, int s, bool on) {
    int cx = x + s / 2, cy = y + s / 2;
    int r_outer = s / 2 - 3, r_inner = s / 4;
    gfx_circle(cx, cy, r_inner, on);
    /* 6 teeth as short lines */
    static const int tdx[] = { 0, 1, 1, 0,-1,-1 };
    static const int tdy[] = {-1,-1, 1, 1, 1,-1 };
    for (int i = 0; i < 6; i++) {
        int bx = cx + tdx[i] * r_inner;
        int by = cy + tdy[i] * r_inner;
        int ex = cx + tdx[i] * r_outer;
        int ey = cy + tdy[i] * r_outer;
        gfx_line(bx, by, ex, ey, on);
        gfx_hline(ex - 2, ey, 5, on);
    }
}

/* STAT icon: bar chart (3 bars of increasing height) */
static void _icon_stat(int x, int y, int s, bool on) {
    int bw = s / 5;
    int heights[] = { s / 4, s / 2, s * 3 / 4 };
    for (int i = 0; i < 3; i++) {
        int bx = x + 2 + i * (bw + 2);
        int bh = heights[i];
        gfx_fill_rect(bx, y + s - bh - 1, bw, bh, on);
    }
    /* Baseline */
    gfx_hline(x + 1, y + s - 2, s - 2, on);
}

void gfx_icon(int x, int y, int size, icon_id_t id, bool on) {
    switch (id) {
        case ICON_FILES: _icon_files(x, y, size, on); break;
        case ICON_JOG:   _icon_jog  (x, y, size, on); break;
        case ICON_RUN:   _icon_run  (x, y, size, on); break;
        case ICON_MODE:  _icon_mode (x, y, size, on); break;
        case ICON_MILL:  _icon_mill (x, y, size, on); break;
        case ICON_LASER: _icon_laser(x, y, size, on); break;
        case ICON_CFG:   _icon_cfg  (x, y, size, on); break;
        case ICON_STAT:  _icon_stat (x, y, size, on); break;
        default: break;
    }
}