//packets running through the cables of menu
#ifndef MENU_H
#define MENU_H

#include "raylib.h"
#include "palette.h"
#include <math.h>

typedef struct { int y, x0, x1, dir, ledX; float speed; } MenuCable;

static const MenuCable MENU_CABLES[4] = {
    {  13,  0, 288,  1, 314,  90 },
    {  31, 32, 320, -1,   2, 130 },
    { 207, 32, 320, -1,   2,  70 },
    { 225,  0, 288,  1, 314, 110 },
};

// packets run inside the cables, the plug led blinks when one arrives
// draw right after the background
static void MenuDraw(float t) {
    for (int c = 0; c < 4; c++) {
        MenuCable k = MENU_CABLES[c];
        int len = k.x1 - k.x0;
        bool arrived = false;

        for (int i = 0; i < 3; i++) {
            float span = len + 90;                          // the extra is a gap
            float d = fmodf(t * k.speed + i * span / 3 + c * 37, span);
            int bits = 3 + (c + i) % 4;               // packet length

            if (d >= len && d < len + k.speed * 0.15f) arrived = true;

            for (int b = 0; b < bits; b++) {
                int x = k.dir > 0 ? k.x0 + (int)d - b * 5 : k.x1 - 3 - (int)d + b * 5;
                if (x < k.x0 || x + 3 > k.x1) continue;
                DrawRectangle(x, k.y, b ? 3 : 4, 2, C1);
            }
        }

        if (arrived) DrawRectangle(k.ledX, k.y - 1, 4, 4, C1);
        else DrawRectangle(k.ledX + 1, k.y, 2, 2, C1);
    }
}

#endif