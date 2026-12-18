//end screen
#ifndef DONE_H
#define DONE_H

#include "raylib.h"
#include "palette.h"
#include <math.h>
#include "ridelist.h"
#include "assets.h"

#define DONE_MAX_BPS 56000
#define DONE_REVEAL 2.5f       // seconds until the verdict lands

#define DONE_WAVE_Y 208
#define DONE_RIDE_EVERY 7.0f
#define DONE_RIDE_CROSS 3.0f

static Texture2D doneRider[RIDE_LIST_COUNT];
static int doneRiderSrc[RIDE_LIST_COUNT];       // which RIDE_LIST entry each one is
static int doneRiderCount = 0, doneRiderNow = -1, doneVisit = -1;
static bool doneGoRight = true;

//handshake.gif
#define OUTRO_PATH "assets/handshake.gif"

static Texture2D outroTex;
static Color *outroPx = 0;          // every frame, already in the palette
static float *outroEnd = 0;         // time at which each frame ends
static int outroCount = 0, outroShown = -1;

// raylib drops the frame delays, so read them from the file (in 1/100 s)
static void OutroDelays(const unsigned char *d, int size, float *end, int count) {
    int p = 13, n = 0, delay = 10;
    if (size > 13 && (d[10] & 0x80)) p += 3 << ((d[10] & 7) + 1);
    while (p + 9 < size && n < count && d[p] != 0x3B) {
        if (d[p] == 0x21) {                         // extension
            if (d[p + 1] == 0xF9) delay = d[p + 4] | (d[p + 5] << 8);
            p += 2;
        } else if (d[p] == 0x2C) {                  // image
            end[n++] = (delay > 1 ? delay : 10) / 100.0f;
            delay = 10;
            p += 11 + ((d[p + 9] & 0x80) ? 3 << ((d[p + 9] & 7) + 1) : 0);
        } else break;
        while (p < size && d[p]) p += d[p] + 1;     // skip data blocks
        p++;
    }
    for (; n < count; n++) end[n] = 0.1f;
    for (int i = 1; i < count; i++) end[i] += end[i - 1];
}

static void OutroLoad(void) {
    if (!AssetExists(OUTRO_PATH)) {
        TraceLog(LOG_WARNING, "OUTRO: not found: %s", OUTRO_PATH);
        return;
    }
    int frames = 0;
    Image anim = LoadImageAnim(OUTRO_PATH, &frames);
    if (!anim.data || frames <= 0) return;

    float s = fminf(320.0f / anim.width, 240.0f / anim.height);
    int w = (int)fmaxf(roundf(anim.width * s), 1);
    int h = (int)fmaxf(roundf(anim.height * s), 1);

    outroPx = MemAlloc(sizeof(Color) * w * h * frames);
    outroEnd = MemAlloc(sizeof(float) * frames);

    for (int f = 0; f < frames; f++) {
        Image one = anim;       // view into one frame of the strip
        one.data = (Color *)anim.data + (size_t)f * anim.width * anim.height;
        Image img = ImageCopy(one);
        ImageResizeNN(&img, w, h);

        const Color *src = img.data;
        for (int i = 0; i < w * h; i++) {
            int l = (src[i].r * 30 + src[i].g * 59 + src[i].b * 11) / 100;
            outroPx[(size_t)f * w * h + i] = (src[i].a < 128 || l < 128) ? C0 : C1;
        }
        UnloadImage(img);
    }
    UnloadImage(anim);

    int size = 0;
    unsigned char *file = LoadFileData(OUTRO_PATH, &size);
    OutroDelays(file, size, outroEnd, frames);
    UnloadFileData(file);

    Image first = { outroPx, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    outroTex = LoadTextureFromImage(first);
    if (outroTex.id) outroCount = frames;
}

static bool OutroFinished(float t) {
    return outroCount == 0 || t >= outroEnd[outroCount - 1];
}

static void OutroDraw(float t) {
    if (outroCount == 0) return;
    int f = 0;
    while (f < outroCount - 1 && t >= outroEnd[f]) f++;
    if (f != outroShown) {
        UpdateTexture(outroTex, outroPx + (size_t)f * outroTex.width * outroTex.height);
        outroShown = f;
    }
    DrawTexture(outroTex, (320 - outroTex.width) / 2, (240 - outroTex.height) / 2, WHITE);
}

static void OutroUnload(void) {
    if (outroTex.id) UnloadTexture(outroTex);
    MemFree(outroPx);
    MemFree(outroEnd);
}

// something went wrong, file skipped
static void DoneLoad(Texture2D (*load)(const char *)) {
    OutroLoad();
    for (int i = 0; i < (int)RIDE_LIST_COUNT; i++) {
        if (!AssetExists(RIDE_LIST[i].path)) {
            TraceLog(LOG_WARNING, "DONE: rider not found: %s", RIDE_LIST[i].path);
            continue;
        }
        Texture2D tex = load(RIDE_LIST[i].path);
        if (!tex.id) continue;
        doneRider[doneRiderCount] = tex;
        doneRiderSrc[doneRiderCount++] = i;
    }
}

static void DoneUnload(void) {
    OutroUnload();
    for (int i = 0; i < doneRiderCount; i++) UnloadTexture(doneRider[i]);
}

// random rider each visit. never the same one twice in a row
static void DonePickRider(void) {
    if (doneRiderCount == 1 || doneRiderNow < 0)
        doneRiderNow = GetRandomValue(0, doneRiderCount - 1);
    else
        doneRiderNow = (doneRiderNow + GetRandomValue(1, doneRiderCount - 1)) % doneRiderCount;
    doneGoRight = RIDE_LIST[doneRiderSrc[doneRiderNow]].facesRight != 0;
}

static void DoneCenter(const char *text, int y, int size, Color c) {
    DrawText(text, 160 - MeasureText(text, size) / 2, y, size, c);
}

static void DoneArcDot(float u, int size) {
    float a = u * PI / 2;
    int dx = (int)roundf(86 * sinf(a));         // rounded around the center,
    int y = 77 - (int)roundf(20 * cosf(a));     // so both halves mirror exactly
    DrawRectangle(160 + dx - size / 2, y - size / 2, size, size, C1);
}

static void DoneArc(void) {
    const int steps = 90, dots = 11;            // dots per half
    float len[91] = { 0 };
    for (int i = 1; i <= steps; i++) {
        float a = (i - 0.5f) * (PI / 2) / steps;
        len[i] = len[i - 1] + hypotf(86 * cosf(a), 20 * sinf(a));
    }
    for (int d = 0, i = 0; d <= dots; d++) {
        while (i < steps && len[i] < len[steps] * d / dots) i++;
        float u = (float)i / steps;
        DoneArcDot(u, 2);
        DoneArcDot(-u, 2);
    }
}

static float DoneWaveY(float x, float t) {
    return DONE_WAVE_Y + sinf(x * 0.1f - t * 12) * 6
                       + sinf(x * 0.3f + t * 24) * 3
                       + sinf(x * 0.6f - t * 40) * 1.5f;
}

// Full width wave
static void DoneWave(float t) {
    for (int x = 0; x < 320; x += 8) DrawPixel(x, DONE_WAVE_Y, C1);
    for (int x = 0; x < 320; x++)
        DrawRectangle(x, (int)DoneWaveY(x, t) - 1, 1, 3, C1);

    float since = t - 2;                         // first visit after 2 s
    if (since < 0) { doneVisit = -1; return; }   // new end screen, new picks
    if (doneRiderCount == 0) return;

    int visit = (int)(since / DONE_RIDE_EVERY);
    if (visit != doneVisit) { doneVisit = visit; DonePickRider(); }
    float p = fmodf(since, DONE_RIDE_EVERY) / DONE_RIDE_CROSS;
    if (p >= 1) return;

    Texture2D tex = doneRider[doneRiderNow];
    const Rider *rider = &RIDE_LIST[doneRiderSrc[doneRiderNow]];

    // shrink big images to fit
    float s = fminf(1, fminf(28.0f / tex.height, 48.0f / tex.width));
    float w = roundf(tex.width * s), h = roundf(tex.height * s);
    float dist = p * (320 + w);
    float x = doneGoRight ? -w + dist : 320 - dist;
    float dir = doneGoRight ? 1 : -1;
    float mid = x + w / 2;
    float base = DONE_WAVE_Y + sinf(mid * 0.1f - t * 12) * 3 - 4;

    float lift = 0, tilt = 0;
    switch (rider->move) {
    case RIDE_GALLOP: {
        float stride = t * 11;
        lift = fabsf(sinf(stride)) * 7;
        tilt = cosf(stride) * 9 * dir;
    } break;
    case RIDE_FLOAT:
        lift = 10 + sinf(t * 4) * 4;
        tilt = sinf(t * 3) * 5;
        break;
    case RIDE_SPIN:                              // real rolling: distance / radius
        tilt = dist / (h / 2) * RAD2DEG * dir;
        break;
    }

    Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };

    // rotates around its middle
    DrawTexturePro(tex, src, (Rectangle){ roundf(mid), roundf(base - lift - h / 2), w, h },
                   (Vector2){ w / 2, h / 2 }, tilt, WHITE);
}

// the decimal thing
static void DoneCounter(int pct, float since, float speed) {
    char text[32];
    TextCopy(text, TextFormat("%d%%", pct));
    if (since >= 0) {
        int step = (int)(since * speed);
        int decimals = step / 10 + 1;
        if (decimals > 16) decimals = 16;        // already far off screen
        int len = TextCopy(text, "99.");
        for (int i = 1; i < decimals; i++) text[len++] = '9';
        text[len++] = '0' + step % 10;
        text[len++] = '%';
        text[len] = 0;
    }
    // dark backing so it can break out over the window border and be redeable
    DrawRectangle(266, 39, MeasureText(text, 10) + 4, 10, C0);
    DrawText(text, 268, 39, 10, C1);
}

static void DoneTitleBar(const char *title) {
    DrawRectangle(20, 12, 280, 13, C1);
    for (int y = 14; y <= 22; y += 2) DrawRectangle(22, y, 276, 1, C0);

    DrawRectangle(27, 13, 13, 11, C1);
    DrawRectangleLines(29, 14, 9, 9, C0);

    int w = MeasureText(title, 10);
    DrawRectangle(160 - w / 2 - 6, 13, w + 12, 11, C1);
    DoneCenter(title, 14, 10, C0);
}

static void DoneGui(const char *file, float bps, bool fallback, float t, float total,
                    Texture2D modem) {
    bool max = bps >= DONE_MAX_BPS;
    bool revealed = t >= DONE_REVEAL;

    // Download window
    DrawRectangleLines(20, 12, 280, 40, C1);
    DoneTitleBar("DOWNLOADING...");
    DoneCenter(file, 27, 10, C1);

    float load = bps > 40000 ? 30 : 14;          // percent per second
    int pct = (int)fminf(99, t * load);
    DrawRectangleLines(28, 39, 232, 9, C1);
    DrawRectangle(30, 41, 228 * pct / 100, 5, C1);
    DoneCounter(pct, t - 99 / load, 5);

    // Modems and the link between them
    if (modem.id) {
        float s = 70.0f / fmaxf(modem.width, modem.height);
        float w = modem.width * s, h = modem.height * s;
        Rectangle src = { 0, 0, (float)modem.width, (float)modem.height };
        DrawTexturePro(modem, src, (Rectangle){ 35, 88 - h / 2, w, h },
                       (Vector2){ 0, 0 }, 0, WHITE);
        src.width = -src.width;
        DrawTexturePro(modem, src, (Rectangle){ 285 - w, 88 - h / 2, w, h },
                       (Vector2){ 0, 0 }, 0, WHITE);
    }
    DoneArc();

    // more speed faster packets
    float rate = 0.15f + 0.45f * bps / DONE_MAX_BPS;
    for (int i = 0; i < 3; i++)
        DoneArcDot(fmodf(t * rate + i / 3.0f, 1) * 2 - 1, 6);

    // Speed counts up, then gets judged, like the tierlist it judges you
    float k = fminf(t / DONE_REVEAL, 1);
    k = 1 - (1 - k) * (1 - k);
    DoneCenter(TextFormat("%d bps", (int)(bps * k)), 108, 20, C1);

    if (revealed) {
        const char *verdict = max ? "MAX SPEED!" : "YOU LACKED SPEED";
        int w = MeasureText(verdict, 20);
        if (max) {
            DrawRectangle(160 - w / 2 - 10, 129, w + 20, 22, C1);
            DoneCenter(verdict, 130, 20, C0);
            if ((int)(t * 6) % 2) {
                DrawRectangle(160 - w / 2 - 24, 136, 8, 8, C1);
                DrawRectangle(160 + w / 2 + 16, 136, 8, 8, C1);
            }
        } else {
            DrawRectangleLines(160 - w / 2 - 10, 129, w + 20, 22, C1);
            DoneCenter(verdict, 130, 20, C1);
        }

        DoneCenter(max ? "PERFECT CONNECTION"
                   : fallback ? TextFormat("TONE MISSED: V.34 FALLBACK, -%d bps", DONE_MAX_BPS - (int)bps)
                   : TextFormat("%d bps SHORT OF 56K", DONE_MAX_BPS - (int)bps),
                   160, 10, C1);
    }

    DoneWave(t);

    if (t > 1.5f && (int)(t * 2) % 2 == 0)
        DoneCenter("CLICK: NEXT HANDSHAKE", 228, 10, C1);

    // total run time, tucked in the bottom right corner under the wave
    const char *runText = TextFormat("%.3fs", total);
    DrawText(runText, 316 - MeasureText(runText, 10), 228, 10, C1);
}

#endif