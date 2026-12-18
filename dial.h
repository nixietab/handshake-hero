//DIAL screen
#ifndef DIAL_H
#define DIAL_H

#include "raylib.h"
#include "palette.h"
#include <math.h>
#include "assets.h"

#define LINE_X 8
#define LINE_Y 224          // middle of the trace
#define LINE_N 152          // samples, 2px each

static float dialLine[LINE_N];
static int dialHead = 0, dialN = 0;
static float dialSendT = 0, dialKickT = 0;

static void DialReset(void) {
    for (int i = 0; i < LINE_N; i++) dialLine[i] = 0;
    dialHead = dialN = 0;
    dialSendT = dialKickT = 0;
}

static void DialClick(void) { dialKickT = 0.05f; }
static void DialSend(void)  { dialSendT = 0.25f; }

static void DialUpdate(bool dialTone, float dt) {
    float v = (float)GetRandomValue(-1, 1);
    if (dialTone)        v = sinf(dialN * 0.5f) * 5;
    if (dialKickT > 0)   v = (dialN % 2) ? 9 : -9;
    if (dialSendT > 0)   v = sinf(dialN * 1.1f) * 6 + sinf(dialN * 1.9f) * 4;

    dialLine[dialHead] = v;
    dialHead = (dialHead + 1) % LINE_N;
    dialN++;
    dialSendT -= dt;
    dialKickT -= dt;
}

static void DialLine(void) {
    int prev = LINE_Y + (int)dialLine[dialHead];                  // oldest sample
    for (int i = 1; i < LINE_N; i++) {
        int y = LINE_Y + (int)dialLine[(dialHead + i) % LINE_N];
        DrawLine(LINE_X + (i - 1) * 2, prev, LINE_X + i * 2, y, C1);
        prev = y;
    }
}

#define DIAL_BG "assets/dialPhone.png"

static Texture2D dialBg;

static void DialLoad(Texture2D (*load)(const char *)) {
    if (AssetExists(DIAL_BG)) dialBg = load(DIAL_BG);
    else TraceLog(LOG_WARNING, "DIAL: not found: %s", DIAL_BG);
}

static void DialUnload(void) {
    if (dialBg.id) UnloadTexture(dialBg);
}

// phone picture
static void DialBackground(void) {
    if (dialBg.id) DrawTexture(dialBg, 0, 0, WHITE);
}

static void DialRing(int cx, int cy, int r) {
    for (int y = -r - 1; y <= r + 1; y++)
        for (int x = -r - 1; x <= r + 1; x++) {
            float d = sqrtf((float)(x * x + y * y));
            if (d >= r - 1.5f && d < r + 0.5f) DrawRectangle(cx + x, cy + y, 1, 1, C1);
        }
}

// the little thing in the middle of the dial
static void DialCard(void) {
    DialRing(160, 130, 28);
}

#endif