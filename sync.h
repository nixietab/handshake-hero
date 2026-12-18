//SYNC scope frame, arrow hints, hold meter
#ifndef SYNC_H
#define SYNC_H

#include "raylib.h"
#include "palette.h"

// Arrow with its tip at (x, y), pointing along (dx, dy)
static void SyncArrow(int x, int y, int dx, int dy, bool lit) {
    for (int d = 0; d < 13; d++) {
        int half = d < 9 ? d : 3;              // head, then stem
        int cx = x - dx * d, cy = y - dy * d;
        Rectangle row = { cx - (dy ? half : 0), cy - (dx ? half : 0),
                          dy ? half * 2 + 1 : 1, dx ? half * 2 + 1 : 1 };
        if (lit) DrawRectangleRec(row, C1);
        else if (d % 3 == 0) DrawPixel(cx, cy, C1);   // unused axis are faint dots
    }
}

// Draw after the waves. round is 0 to 3
static void SyncGui(int round, float hold, bool on, float t) {
    // Panels and scope frame
    DrawRectangle(0, 0, 320, 36, C0);
    DrawRectangle(0, 176, 320, 64, C0);
    DrawRectangle(0, 36, 6, 140, C0);
    DrawRectangle(314, 36, 6, 140, C0);
    DrawRectangleLines(6, 36, 308, 140, C1);
    for (int cx = 0; cx < 2; cx++) {
        for (int cy = 0; cy < 2; cy++) {
            int x = cx ? 304 : 4, y = cy ? 166 : 34;
            DrawRectangle(x, cy ? y + 9 : y, 12, 3, C1);
            DrawRectangle(cx ? x + 9 : x, y, 3, 12, C1);
        }
    }

    // Title plate
    DrawRectangle(118, 5, 84, 24, C1);
    DrawText("SYNC!", 160 - MeasureText("SYNC!", 20) / 2, 7, 20, C0);
    for (int y = 9; y < 27; y += 4) {
        DrawRectangle(104, y, 10, 2, C1);
        DrawRectangle(206, y, 10, 2, C1);
    }

    // Rounds cleared
    for (int i = 0; i < 3; i++) {
        int x = 258 + i * 19;
        DrawRectangleLines(x, 11, 13, 13, C1);
        if (i < round) DrawRectangle(x + 3, 14, 7, 7, C1);
    }

    // Mouse, with arrows for the axes that matter this round
    int axis = round < 2 ? round : 2;          // 0 sideways, 1 up/down, 2 both
    int bob = on ? 0 : (int)(t * 5) % 3;

    DrawRectangleRounded((Rectangle){ 154, 195, 12, 17 }, 0.8f, 6, C1);
    DrawRectangle(159, 195, 2, 6, C0);
    DrawRectangle(154, 201, 12, 1, C0);

    SyncArrow(122 - bob, 203, -1, 0, axis != 1);
    SyncArrow(198 + bob, 203, 1, 0, axis != 1);
    SyncArrow(160, 179 - bob, 0, -1, axis != 0);
    SyncArrow(160, 227 + bob, 0, 1, axis != 0);

    // Hold meter fills from both ends and meets in the middle
    for (int i = 0; i < 15; i++) {
        bool lit = i < (int)(hold * 15);
        int h = lit ? 7 : 1, y = lit ? 230 : 233;
        DrawRectangle(10 + i * 10, y, 8, h, C1);
        DrawRectangle(302 - i * 10, y, 8, h, C1);
    }

    // brackets pulse around the mouse
    if (on && (int)(t * 8) % 2) {
        DrawRectangleLines(96, 180, 3, 46, C1);
        DrawRectangleLines(221, 180, 3, 46, C1);
    }
}

#endif