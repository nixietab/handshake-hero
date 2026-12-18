// Pixel-exact outlines, lines and circles.
#ifndef PIXEL_H
#define PIXEL_H

#include "raylib.h"
#include <stdlib.h>
#include <math.h>

static void PixRectLines(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0) return;
    DrawRectangle(x, y, w, 1, c);
    DrawRectangle(x, y + h - 1, w, 1, c);
    DrawRectangle(x, y + 1, 1, h - 2, c);
    DrawRectangle(x + w - 1, y + 1, 1, h - 2, c);
}

// Bresenham
static void PixLine(int x0, int y0, int x1, int y1, Color c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    for (int err = dx + dy;;) {
        DrawRectangle(x0, y0, 1, 1, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// Midpoint circle
static void PixCircleLines(int cx, int cy, float radius, Color c) {
    int r = (int)roundf(radius);
    if (r <= 0) { DrawRectangle(cx, cy, 1, 1, c); return; }
    for (int x = r, y = 0, err = 1 - r; x >= y; y++) {
        DrawRectangle(cx + x, cy + y, 1, 1, c); DrawRectangle(cx - x, cy + y, 1, 1, c);
        DrawRectangle(cx + x, cy - y, 1, 1, c); DrawRectangle(cx - x, cy - y, 1, 1, c);
        DrawRectangle(cx + y, cy + x, 1, 1, c); DrawRectangle(cx - y, cy + x, 1, 1, c);
        DrawRectangle(cx + y, cy - x, 1, 1, c); DrawRectangle(cx - y, cy - x, 1, 1, c);
        if (err < 0) err += 2 * y + 3;
        else { x--; err += 2 * (y - x) + 3; }
    }
}

#define DrawRectangleLines PixRectLines
#define DrawLine PixLine
#define DrawCircleLines PixCircleLines

#endif