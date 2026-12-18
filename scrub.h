//scrub screen
#ifndef SCRUB_H
#define SCRUB_H

#include "raylib.h"
#include "palette.h"
#include <math.h>
#include "bglist.h"
#include "assets.h"

// Playfield in 4px cells
#define SCRUB_X0 2
#define SCRUB_X1 78
#define SCRUB_Y0 8
#define SCRUB_Y1 52
#define SCRUB_FW ((SCRUB_X1 - SCRUB_X0) * 4)   // 304
#define SCRUB_FH ((SCRUB_Y1 - SCRUB_Y0) * 4)   // 176

static Texture2D scrubBg[BG_LIST_COUNT];
static int scrubBgCount = 0, scrubBgNow = -1;

// Crop to fill the field, stretch contrast, then ordered-dither to black/white
static Texture2D ScrubLoadImage(const char *path) {
    Image img = LoadImage(path);
    if (!img.data) return (Texture2D){ 0 };

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    float s = fmaxf((float)SCRUB_FW / img.width, (float)SCRUB_FH / img.height);
    ImageResize(&img, (int)ceilf(img.width * s), (int)ceilf(img.height * s));
    ImageCrop(&img, (Rectangle){ (img.width - SCRUB_FW) / 2, (img.height - SCRUB_FH) / 2,
                                 SCRUB_FW, SCRUB_FH });

    Color *px = img.data;
    int n = img.width * img.height, lo = 255, hi = 0;
    for (int i = 0; i < n; i++) {
        int l = (px[i].r * 30 + px[i].g * 59 + px[i].b * 11) / 100 * px[i].a / 255;
        px[i] = (Color){ l, l, l, 255 };
        if (l < lo) lo = l;
        if (l > hi) hi = l;
    }

    static const int bayer[4][4] = {
        { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 }
    };
    for (int i = 0; i < n; i++) {
        int x = i % img.width, y = i / img.width;
        int l = hi > lo ? (px[i].r - lo) * 255 / (hi - lo) : px[i].r;
        px[i] = l > bayer[y & 3][x & 3] * 16 + 8 ? C1 : C0;
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

// something went wrong, file skiped
static void ScrubLoad(void) {
    for (int i = 0; i < (int)BG_LIST_COUNT; i++) {
        if (!AssetExists(BG_LIST[i])) {
            TraceLog(LOG_WARNING, "SCRUB: background not found: %s", BG_LIST[i]);
            continue;
        }
        Texture2D tex = ScrubLoadImage(BG_LIST[i]);
        if (tex.id) scrubBg[scrubBgCount++] = tex;
    }
}

static void ScrubUnload(void) {
    for (int i = 0; i < scrubBgCount; i++) UnloadTexture(scrubBg[i]);
}

// random picture, never the same one twice in a row
static void ScrubPick(void) {
    if (scrubBgCount == 0) return;
    if (scrubBgCount == 1 || scrubBgNow < 0)
        scrubBgNow = GetRandomValue(0, scrubBgCount - 1);
    else
        scrubBgNow = (scrubBgNow + GetRandomValue(1, scrubBgCount - 1)) % scrubBgCount;
}

static void ScrubBackground(void) {
    int x = SCRUB_X0 * 4, y = SCRUB_Y0 * 4;
    if (scrubBgNow >= 0) {
        DrawTexture(scrubBg[scrubBgNow], x, y, WHITE);
        return;
    }
    // if all images fail, load a procedural img
    for (int i = 0; i <= SCRUB_FW; i += 19) DrawRectangle(x + i, y, 1, SCRUB_FH, C1);
    for (int j = 0; j <= SCRUB_FH; j += 22) DrawRectangle(x, y + j, SCRUB_FW, 1, C1);
    DrawCircleLines(160, y + SCRUB_FH / 2, 70, C1);
    DrawRectangle(112, y + SCRUB_FH / 2 - 9, 96, 18, C0);
    DrawText("NO SIGNAL", 160 - MeasureText("NO SIGNAL", 10) / 2, y + SCRUB_FH / 2 - 5, 10, C1);
}

// draw after the static
static void ScrubGui(float p, float t, bool done) {
    int top = SCRUB_Y0 * 4, bottom = SCRUB_Y1 * 4;

    // panels
    DrawRectangle(0, 0, 320, top - 2, C0);
    DrawRectangle(0, bottom + 2, 320, 240 - bottom - 2, C0);
    DrawRectangle(0, top - 2, 6, SCRUB_FH + 4, C0);
    DrawRectangle(314, top - 2, 6, SCRUB_FH + 4, C0);

    // frame and corner brackets
    DrawRectangleLines(6, top - 2, SCRUB_FW + 4, SCRUB_FH + 4, C1);
    for (int cx = 0; cx < 2; cx++) {
        for (int cy = 0; cy < 2; cy++) {
            int x = cx ? 304 : 4, y = cy ? bottom - 8 : top - 4;
            DrawRectangle(x, cy ? y + 9 : y, 12, 3, C1);
            DrawRectangle(cx ? x + 9 : x, y, 3, 12, C1);
        }
    }

    // header title tab, line status, percentage
    DrawRectangle(112, 4, 96, 22, C1);
    DrawText("SCRUB!", 160 - MeasureText("SCRUB!", 20) / 2, 5, 20, C0);
    for (int y = 7; y < 24; y += 4) {
        DrawRectangle(98, y, 10, 2, C1);
        DrawRectangle(212, y, 10, 2, C1);
    }

    const char *status = done ? "CLEAR" : p > 0.75f ? "ALMOST" : p > 0.35f ? "WEAK" : "NOISY";
    if (done || (int)(t * 3) % 2) DrawRectangle(6, 18, 6, 6, C1);
    else DrawRectangleLines(6, 18, 6, 6, C1);
    DrawText(status, 17, 16, 10, C1);

    const char *pct = TextFormat("%d%%", (int)(100 * p));
    DrawText(pct, 312 - MeasureText(pct, 20), 5, 20, C1);

    // footer segmented signal meter
    DrawText("SIGNAL", 8, 214, 10, C1);
    for (int i = 0; i < 32; i++) {
        int x = 56 + i * 8;
        if (i < (int)(p * 32)) DrawRectangle(x, 214, 6, 10, C1);
        else DrawRectangle(x, 222, 6, 2, C1);
    }

    // scope that calms down as the line gets cleaner
    int amp = (int)ceilf((1 - p) * 6), prev = 232;
    for (int x = 8; x < 312; x += 2) {
        int y = 232 + (int)(2 * sinf(x * 0.12f - t * 10)) + GetRandomValue(-amp, amp);
        DrawLine(x, prev, x + 2, y, C1);
        prev = y;
    }

    if (done) {
        const char *msg = "SIGNAL RESTORED";
        int w = MeasureText(msg, 20);
        DrawRectangle(160 - w / 2 - 8, 178, w + 16, 26, C0);
        DrawRectangleLines(160 - w / 2 - 6, 180, w + 12, 22, C1);
        if ((int)(t * 8) % 4) DrawText(msg, 160 - w / 2, 181, 20, C1);
    }
}

// ringed in black and white so it reads on both static and picture
static void ScrubCursor(Vector2 m, float t) {
    int x = (int)m.x, y = (int)m.y;
    float r = 18 + 1.5f * sinf(t * 10);
    DrawRing(m, r - 2, r + 3, 0, 360, 36, C0);
    DrawRing(m, r, r + 1.5f, 0, 360, 36, C1);
    DrawRectangle(x - 5, y - 2, 11, 5, C0);
    DrawRectangle(x - 2, y - 5, 5, 11, C0);
    DrawRectangle(x - 4, y - 1, 9, 3, C1);
    DrawRectangle(x - 1, y - 4, 3, 9, C1);
}

#endif