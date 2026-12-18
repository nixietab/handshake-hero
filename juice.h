//particles, shockwaves, shake, hitstop, invert flash, popups
#ifndef JUICE_H
#define JUICE_H

#include "raylib.h"
#include "palette.h"
#include "rlgl.h"
#include <math.h>

#define FX_MAX 192

typedef struct { float x, y, vx, vy, life; } FxBit;
static FxBit fxBits[FX_MAX];
static int fxNext = 0;
static float fxShake = 0, fxFlash = 0, fxStop = 0;
static float fxLockT = 0, fxPopT = 0, fxGlitch = 0, fxTypeT = 0;
static Vector2 fxLockPos, fxPopPos;
static const char *fxPopText = 0;

static void FxBurst(float x, float y, int n, float speed) {
    for (int i = 0; i < n; i++) {
        float a = GetRandomValue(0, 628) / 100.0f;
        float s = speed * GetRandomValue(40, 100) / 100.0f;
        fxBits[fxNext] = (FxBit){ x, y, cosf(a) * s, sinf(a) * s,
                                  GetRandomValue(25, 55) / 100.0f };
        fxNext = (fxNext + 1) % FX_MAX;
    }
}

static void FxShake(float amount) { fxShake = fmaxf(fxShake, amount); }
static void FxFreeze(float secs) { fxStop = fmaxf(fxStop, secs); }
static void FxLock(float x, float y) { fxLockPos = (Vector2){ x, y }; fxLockT = 0.35f; }

static void FxPopup(float x, float y, const char *text) {
    fxPopPos = (Vector2){ x, y };
    fxPopText = text;
    fxPopT = 0.7f;
}

static void FxWin(float x, float y) {
    FxBurst(x, y, 36, 150);
    FxLock(x, y);
    fxGlitch = 0.12f;
    FxShake(3);
    FxFreeze(0.06f);
    fxFlash = 0.06f;
}

static void FxBad(const char *text) {
    FxShake(6);
    FxFreeze(0.09f);
    fxFlash = 0.08f;
    fxGlitch = 0.25f;
    if (text) FxPopup(160, 185, text);
}


static float fxLink[4];
static Vector2 fxZapPos[24];
static int fxZapN = 0, fxZapFrames = 0;

static void FxStage(void) {
    fxShake = fxFlash = fxStop = fxLockT = fxPopT = fxGlitch = 0;
    for (int i = 0; i < FX_MAX; i++) fxBits[i].life = 0;
    fxZapFrames = 0;
}

// NES light gun
static void FxZap(void) {
    if (fxZapFrames <= 0) return;
    fxZapFrames--;
    DrawRectangle(0, 35, 320, 205, C0);
    for (int i = 0; i < fxZapN; i++)
        DrawRectangle((int)fxZapPos[i].x - 9, (int)fxZapPos[i].y - 9, 18, 18, C1);
}

// A cable grows from the core to each recovered octet, then carries packets
static void FxLinks(int count, Vector2 core) {
    for (int i = 0; i < count && i < 4; i++) {
        Vector2 end = { 90 + i * 44, 70 }, top = { 90 + i * 44, 34 };
        if (fxLink[i] <= 0) continue;
        float g = fminf(fxLink[i] / 0.4f, 1);
        Vector2 tip = { core.x + (end.x - core.x) * g, core.y + (end.y - core.y) * g };
        DrawLineEx(core, tip, 2, C1);
        if (g < 1) { DrawRectangle((int)tip.x - 2, (int)tip.y - 2, 5, 5, C1); continue; }
        DrawLineEx(end, top, 2, C1);
        for (int p = 0; p < 2; p++) {
            float u = fmodf(fxLink[i] * 1.4f + p * 0.5f, 1);
            DrawRectangle((int)(core.x + (end.x - core.x) * u) - 2,
                          (int)(core.y + (end.y - core.y) * u) - 2, 5, 5, C1);
        }
    }
}

// shutter opening from the middle line
static void FxShutter(float p) {
    if (p < 0 || p >= 1) return;
    int gap = (int)(p * p * 120);
    DrawRectangle(0, 0, 320, 120 - gap, C0);
    DrawRectangle(0, 120 + gap, 320, 120 - gap, C0);
    DrawRectangle(0, 119 - gap, 320, 2, C1);
    DrawRectangle(0, 119 + gap, 320, 2, C1);
}

// "Catch the tone" scope
static void FxCatch(float toneY, float zoneY, float lock, float left, float t) {
    bool in = fabsf(toneY - zoneY) < 20;
    int zy = (int)zoneY;

    DrawRectangle(0, 236, (int)(320 * left), 4, C1);   // time left
    DrawRectangleLines(130, 68, 60, 124, C1);

    int grow = in ? (int)(2 + 2 * sinf(t * 18)) : 0;
    if (in) DrawRectangle(134, zy - 20, 52, 40, C1);
    else DrawRectangleLines(134, zy - 20, 52, 40, C1);
    DrawRectangleLines(130 - grow, zy - 22 - grow, 60 + grow * 2, 44 + grow * 2, C1);

    // Signal across the screen clean when caught, broken static when not
    for (int x = 20; x < 300; x++) {
        float wy = toneY + (in ? 7 : 4) * sinf(x * (in ? 0.25f : 0.6f) - t * 30);
        if (!in) wy += GetRandomValue(-3, 3);
        bool inside = x >= 134 && x < 186;
        if (!in && !inside && (x / 6) % 2) continue;
        DrawRectangle(x, (int)wy - 1, 1, 3, (in && inside) ? C0 : C1);
    }

    // Arrows point where the zone has to go
    if (!in) {
        int dir = toneY < zoneY ? -1 : 1;
        int bob = (int)(fmodf(t * 3, 1) * 6) * dir;
        for (int x = 112; x <= 208; x += 96)
            for (int r = 0; r < 8; r++)
                DrawRectangle(x - r, zy + bob + dir * (8 - r), r * 2 + 1, 1, C1);
    }

    // Segmented lock meter, blinking when nearly there progressbar kinda deal
    bool blink = lock > 0.8f && (int)(t * 12) % 2;
    for (int i = 0; i < 20; i++) {
        if (i < (int)(lock * 20) && !blink) DrawRectangle(61 + i * 10, 205, 8, 15, C1);
        else DrawRectangle(61 + i * 10, 218, 8, 2, C1);
    }
}

// Returns the gameplay dt (0 during hitstop)
static float FxUpdate(float dt) {
    for (int i = 0; i < FX_MAX; i++) {
        FxBit *p = &fxBits[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vy += 180 * dt;
    }
    fxShake = fmaxf(fxShake - 20 * dt, 0);
    fxFlash -= dt;
    fxLockT -= dt;
    for (int i = 0; i < 4; i++) fxLink[i] += dt;
    fxGlitch -= dt;
    fxTypeT -= dt;
    fxPopT -= dt;
    if (fxStop > 0) { fxStop -= dt; return 0; }
    return dt;
}

static Rectangle FxShakeRect(Rectangle r, float scale) {
    int a = (int)(fxShake + 0.5f);
    r.x += GetRandomValue(-a, a) * scale;
    r.y += GetRandomValue(-a, a) * scale;
    return r;
}

static void FxWaveText(const char *text, int y, int size, float t) {
    int x = (320 - MeasureText(text, size)) / 2;
    for (int i = 0; text[i]; i++) {
        const char c[2] = { text[i], 0 };
        DrawText(c, x, y + (int)(3 * sinf(t * 5 - i * 0.55f)), size, C1);
        x += MeasureText(c, size) + size / 10;
    }
}

// A dialed digit slams into its slot
static void FxType(int slot) {
    fxTypeT = 0.45f;
    FxBurst(256 + slot * 14, 32, 14, 80);
}

static void FxDigit(const char *d, int x, int y, bool fresh) {
    float age = 0.45f - fxTypeT;
    if (!fresh || fxTypeT <= 0) {
        DrawText(d, x, y, 20, C1);
    } else if (age < 0.18f) {
        int size = 20 + (int)((0.18f - age) * 110);
        int w = MeasureText(d, size);
        DrawRectangle(x + 6 - w / 2 - 3, y + 10 - size / 2 - 1, w + 6, size + 2, C1);
        DrawText(d, x + 6 - w / 2, y + 10 - size / 2, size, C0);
    } else {
        DrawText(d, x, y, 20, C1);
        int bar = (int)(fxTypeT * 44);
        DrawRectangle(x + 6 - bar / 2, y + 21, bar, 2, C1);
    }
}

// Horizontal tearing, like a bad line call after the frame is blitted
static void FxTear(Texture2D tex, Rectangle d, float scale) {
    if (fxGlitch <= 0) return;
    for (int i = 0; i < 5; i++) {
        int h = GetRandomValue(3, 10), y = GetRandomValue(0, 240 - h);
        Rectangle out = { d.x, d.y + y * scale, d.width, h * scale };
        DrawRectangleRec(out, C0);
        out.x += GetRandomValue(-12, 12) * scale;
        DrawTexturePro(tex, (Rectangle){ 0, 240 - y - h, 320, -h }, out,
                       (Vector2){ 0, 0 }, 0, WHITE);
    }
}

static void FxDraw(int stage) {
    for (int i = 0; i < FX_MAX; i++) {
        FxBit *p = &fxBits[i];
        if (p->life <= 0) continue;
        DrawRectangle((int)p->x - 1, (int)p->y - 1, 4, 4, C0);
        DrawRectangle((int)p->x, (int)p->y, 2, 2, C1);
    }

    // Corner brackets snap in on the target, then blink
    if (fxLockT > 0 && (fxLockT > 0.15f || (int)(fxLockT * 30) % 2)) {
        int r = 7 + (int)(fmaxf(fxLockT - 0.15f, 0) * 110);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                int x = (int)fxLockPos.x + sx * r, y = (int)fxLockPos.y + sy * r;
                DrawRectangle(sx < 0 ? x : x - 6, y - 1, 7, 2, C1);
                DrawRectangle(x - 1, sy < 0 ? y : y - 6, 2, 7, C1);
            }
        }
    }

    if (stage >= 1 && stage <= 9) {
        for (int i = 0; i < 8; i++) {
            int x = 2 + i * 10;
            DrawRectangle(x, 4, 10, 10, C0);
            if (i == stage - 1) {                   // current level blinks
                if ((int)(GetTime() * 4) % 2) DrawRectangle(x + 1, 5, 8, 8, C1);
                else DrawRectangleLines(x + 1, 5, 8, 8, C1);
            } else if (i < stage) DrawRectangle(x + 1, 5, 8, 8, C1);
            else DrawRectangle(x + 4, 8, 2, 2, C1);
        }
    }

    if (fxFlash > 0) {
        rlSetBlendFactorsSeparate(RL_ONE_MINUS_DST_COLOR, RL_ZERO, RL_ZERO, RL_ONE,
                                  RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
        DrawRectangle(0, 0, 320, 240, C1);
        EndBlendMode();
    }

    if (fxPopT > 0 && fxPopText) {
        int size = fxPopT > 0.6f ? 20 : 10;
        int w = MeasureText(fxPopText, size);
        int x = (int)fminf(fmaxf(fxPopPos.x - w / 2, 4), 316 - w);
        int y = (int)(fxPopPos.y - (0.7f - fxPopT) * 18);
        DrawRectangle(x - 3, y - 2, w + 6, size + 4, C0);
        DrawText(fxPopText, x, y, size, C1);
    }
}

#endif