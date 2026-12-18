//the line to follow, turbo particles and GUI
#ifndef RIDE_H
#define RIDE_H

#include "raylib.h"
#include "palette.h"
#include "juice.h"
#include <math.h>

#define RIDE_MAX_BPS 56000
#define RIDE_TURBO   28800     // particles start at this speed
#define RIDE_X       70        // where the cursor rides
#define RIDE_TOP     44        // cursor and line stay between these
#define RIDE_BOTTOM  196
#define RIDE_BLEND   0.35f     // half the time it takes to change wave shape

static bool rideTurbo = false;

static void RideReset(void) { rideTurbo = false; }

static float RideShape(int part, float t) {
    if (part == 0) return 120 + 45 * sinf(t * 1.3f);
    if (part == 1) return 120 + 55 * tanhf(3 * sinf(t * 1.5f));
    return 120 + 52 * sinf(t * 2.4f) + 18 * sinf(t * 5.0f);
}

static float Target(float t) {
    if (t < 0) t = 0;
    int part = t < 4 ? 0 : t < 8 ? 1 : 2;
    int edge = (int)(t / 4 + 0.5f);
    float d = t - edge * 4;
    if (edge < 1 || edge > 2 || fabsf(d) >= RIDE_BLEND) return RideShape(part, t);
    float u = (d / RIDE_BLEND + 1) / 2;
    u = u * u * (3 - 2 * u);
    return RideShape(edge - 1, t) * (1 - u) + RideShape(edge, t) * u;
}

static bool RideUpdate(float bps, float y, float dt) {
    bool kick = !rideTurbo && bps >= RIDE_TURBO;
    if (kick) {
        rideTurbo = true;
        FxBurst(RIDE_X, y, 24, 140);
        FxShake(3);
        FxPopup(RIDE_X - 30, y - 20, "TURBO!");         // left, off the line
    } else if (bps < RIDE_TURBO - 3000) {
        rideTurbo = false;                           // some slack, so it doesn't flicker
    }

    if (dt > 0 && bps >= RIDE_TURBO) {
        int n = bps >= RIDE_MAX_BPS * 0.85f ? 3 : bps >= RIDE_MAX_BPS * 0.7f ? 2 : 1;
        for (int i = 0; i < n; i++) {
            fxBits[fxNext] = (FxBit){ RIDE_X - 6, y + GetRandomValue(-3, 3),
                                      -(float)GetRandomValue(70, 170),
                                      (float)GetRandomValue(-60, 20),
                                      GetRandomValue(20, 40) / 100.0f };
            fxNext = (fxNext + 1) % FX_MAX;
        }
    }
    return kick;
}

static void RideDraw(float bps, float y, bool on, float t, float p, float length) {
    float now = t - 1.5f;                            // song time under the cursor
    bool turbo = bps >= RIDE_TURBO;

    // speed streaks in the background
    if (turbo) {
        for (int i = 0; i < 9; i++) {
            int x = 312 - (int)fmodf(t * (260 + i * 23) + i * 97, 300);
            int w = 10 + i % 3 * 6;
            if (x + w > 313) w = 313 - x;
            DrawRectangle(x, 42 + (i * 67) % 158, w, 1, C1);
        }
    }

    // joined column by column, so steep parts don't break up
    float prev = Target(now);
    for (int x = RIDE_X; x < 312; x++) {
        float tt = now + (x - RIDE_X) / 90.0f;
        if (tt >= length) break;
        float v = Target(tt);
        int top = (int)fminf(prev, v) - 2, bottom = (int)fmaxf(prev, v) + 2;
        DrawRectangle(x, top, 2, bottom - top, C1);      //steep parts stay bold
        prev = v;
    }
    // what is already behind, as dots
    for (int x = RIDE_X - 8; x > 8; x -= 6) {
        float tt = now + (x - RIDE_X) / 90.0f;
        if (tt < 0) break;
        DrawRectangle(x, (int)Target(tt), 2, 2, C1);
    }

    // guide under the cursor
    for (int gy = 40; gy < 204; gy += 8) DrawRectangle(RIDE_X, gy, 1, 2, C1);

    // cursor
    int cy = (int)y;
    int r = on ? 6 + (int)(t * 12) % 2 : 4;
    DrawCircle(RIDE_X, cy, r + 2, C0);
    if (on) DrawCircle(RIDE_X, cy, r, C1);
    else {
        DrawCircleLines(RIDE_X, cy, r, C1);
        // arrow pointing at where the line is
        int dir = Target(now) < y ? -1 : 1;
        int tip = cy + dir * (17 + (int)(t * 5) % 3);
        for (int i = 0; i < 6; i++) DrawRectangle(RIDE_X - i, tip - dir * i, i * 2 + 1, 1, C1);
    }

    // panels, frame and corner brackets
    DrawRectangle(0, 0, 320, 36, C0);
    DrawRectangle(0, 206, 320, 34, C0);
    DrawRectangleLines(6, 36, 308, 170, C1);
    for (int cx = 0; cx < 2; cx++) {
        for (int k = 0; k < 2; k++) {
            int x = cx ? 304 : 4, by = k ? 196 : 34;
            DrawRectangle(x, k ? by + 9 : by, 12, 3, C1);
            DrawRectangle(cx ? x + 9 : x, by, 3, 12, C1);
        }
    }

    // title plate
    DrawRectangle(118, 5, 84, 24, C1);
    DrawText("RIDE!", 160 - MeasureText("RIDE!", 20) / 2, 7, 20, C0);
    for (int i = 9; i < 27; i += 4) {
        DrawRectangle(104, i, 10, 2, C1);
        DrawRectangle(206, i, 10, 2, C1);
    }

    // line status
    if (on) DrawRectangle(8, 21, 6, 6, C1);
    else DrawRectangleLines(8, 21, 6, 6, C1);
    DrawText(on ? "LOCKED" : "ADRIFT", 19, 19, 10, C1);

    // segmented speed meter, with a mark where turbo starts
    DrawText("SPEED", 8, 212, 10, C1);
    int lit = (int)(32 * bps / RIDE_MAX_BPS);
    int mark = 32 * RIDE_TURBO / RIDE_MAX_BPS;
    for (int i = 0; i < 32; i++) {
        int x = 56 + i * 8;
        bool blink = turbo && i >= mark && (int)(t * 10) % 2;
        if (i < lit && !blink) DrawRectangle(x, 212, 6, 10, C1);
        else DrawRectangle(x, 220, 6, 2, C1);
    }
    for (int i = 0; i < 4; i++) DrawRectangle(56 + mark * 8 - 1 - i, 209 - i, i * 2 + 1, 1, C1);

    // how much ride is left
    DrawText("TRACK", 8, 227, 10, C1);
    DrawRectangleLines(56, 228, 256, 7, C1);
    DrawRectangle(58, 230, (int)(252 * fminf(fmaxf(p, 0), 1)), 3, C1);
}

#endif