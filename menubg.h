//procedural title screen background
#ifndef MENUBG_H
#define MENUBG_H

#include "raylib.h"
#include "palette.h"
#include <math.h>

#define MENU_POLE_L     28
#define MENU_POLE_R     292
#define MENU_CALL_SECS  7.0f    // time for a call to cross the wire

// cheap hash, so things stay in place between frames
static unsigned int MenuHash(unsigned int n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    return n ^ (n >> 15);
}

static void MenuSky(void) {
    for (int i = 0; i < 45; i++) {
        unsigned int h = MenuHash(i + 1);
        int x = h % 320, y = (h >> 12) % 140;
        if (x > 60 && x < 260 && y > 70 && y < 112) continue;
        DrawRectangle(x, y, 1, 1, C1);
    }
    // crescent moon
    DrawCircle(258, 22, 9, C1);
    DrawCircle(253, 19, 8, C0);
}

// height of a hanging wire, u goes 0..1 from pole to pole
static int MenuSag(float u, int top) {
    return top + (int)roundf(22 * 4 * u * (1 - u));
}

static void MenuWires(void) {
    for (int w = 0; w < 2; w++) {
        int top = 34 + w * 10, prev = top;
        for (int x = MENU_POLE_L + 4; x <= MENU_POLE_R; x += 4) {
            int y = MenuSag((float)(x - MENU_POLE_L) / (MENU_POLE_R - MENU_POLE_L), top);
            DrawLine(x - 4, prev, x, y, C1);
            prev = y;
        }
        // they carry on off screen
        DrawLine(0, top + 10, MENU_POLE_L, top, C1);
        DrawLine(MENU_POLE_R, top, 319, top + 10, C1);
    }
    for (int p = 0; p < 2; p++) {
        int x = p ? MENU_POLE_R : MENU_POLE_L;
        DrawRectangle(x - 1, 28, 3, 212, C1);
        DrawRectangle(x - 9, 34, 19, 2, C1);
        DrawRectangle(x - 9, 44, 19, 2, C1);
    }
}

// one small call travelling slowly along the top wire
static void MenuCall(float t) {
    float u = fmodf(t / MENU_CALL_SECS, 1);
    int x = MENU_POLE_L + (int)(u * (MENU_POLE_R - MENU_POLE_L));
    DrawRectangle(x - 2, MenuSag(u, 34) - 2, 5, 5, C1);
}

static void MenuRooftops(void) {
    int x = 0;
    for (int i = 0; x < 320; i++) {
        unsigned int h = MenuHash(i + 100);
        int w = 22 + h % 18;
        int top = 188 + (h >> 8) % 32;
        DrawRectangle(x, top, w, 240 - top, C0);
        DrawRectangle(x, top, w, 1, C1);
        DrawRectangle(x, top, 1, 240 - top, C1);
        DrawRectangle(x + w - 1, top, 1, 240 - top, C1);

        // a few people are still online
        for (int wx = x + 5; wx < x + w - 5; wx += 7)
            for (int wy = top + 6; wy < 234; wy += 9)
                if (MenuHash(wx * 331 + wy) % 5 == 0) DrawRectangle(wx, wy, 3, 4, C1);
        x += w + 2;
    }
}

static void MenuBgDraw(float t) {
    MenuSky();
    MenuWires();
    MenuCall(t);
    MenuRooftops();
}

#endif