//intro slideshow, plays after game start
#ifndef INTRO_H
#define INTRO_H

#include "raylib.h"
#include <math.h>
#include <string.h>
#include "palette.h"
#include "mouse.h"
#include "done.h"      // OutroDelays
#include "assets.h"

#define INTRO_SLIDE_SECS 3.0f

#define INTRO_GIF          "assets/h1.gif"
#define INTRO_CRT_FRAME    1
#define INTRO_CHIME_FRAME  13
#define INTRO_GIF_HOLD     1.0f
#define INTRO_CRT_HZ       12500.0f

#define INTRO_MODEM     "assets/modem-frontview.gif"
#define INTRO_PIPS      8
#define PIP_FIRST       0.6f
#define PIP_EVERY       0.45f
#define PIP_HOLD        0.6f
#define PIP_MORPH       0.25f
#define PIP_MORPH_STEP  0.08f
#define PIP_MORPH_AT    (PIP_FIRST + (INTRO_PIPS - 1) * PIP_EVERY + PIP_HOLD)
#define PIP_SLIDE_SECS  (PIP_MORPH_AT + (INTRO_PIPS - 1) * PIP_MORPH_STEP + PIP_MORPH + 0.8f)

static const Vector2 PIP_SPARK[INTRO_PIPS] = {
  {  68, 164 }, {  80, 164 }, {  93, 164 }, { 106, 164 },
  { 118, 164 }, { 131, 164 }, { 144, 164 }, { 156, 164 }
};

static const char *const INTRO_LIST[] = {
  INTRO_GIF,
  0,
  INTRO_MODEM
};

#define INTRO_LIST_COUNT (sizeof(INTRO_LIST) / sizeof(INTRO_LIST[0]))

static Texture2D introSlide[INTRO_LIST_COUNT];
static int introCount = 0, introNow = 0;
static float introT = 0;
static int introModem = -1;
static int introSparked = 0, introLanded = 0, introMorphed = 0;
static Texture2D introModemTex[INTRO_PIPS + 1];
static int introModemFrames = 0;

static void Play(float f, float slide, float n, float secs);

static int introGif = -1, introGifCount = 0, introGifShown = -1;
static Color *introGifPx = 0;
static float *introGifEnd = 0;
static volatile float introCrt = 0, introChime = 0;

static float IntroSample(void) {
    static float crtG = 0, chimeG = 0, crtP = 0, chimeP[4];
    static int chimeN = 0;
    static const float note[4] = { 523.25f, 659.25f, 783.99f, 1046.5f };

    crtG += (introCrt - crtG) * 0.001f;
    if (introChime > 0 && chimeG < 0.001f) chimeN = 0;
    chimeG += (introChime - chimeG) * 0.0007f;

    crtP = fmodf(crtP + INTRO_CRT_HZ / 44100, 1);
    float out = sinf(crtP * 2 * PI) * 0.12f * crtG;

    if (chimeG >= 0.001f) {
        for (int i = 0; i < 4; i++) {
            float age = (chimeN - i * 5300) / 44100.0f;
            if (age < 0) continue;
            float env = fminf(age / 0.01f, 1) * (0.35f + 0.65f * expf(-3 * age));
            chimeP[i] = fmodf(chimeP[i] + note[i] / 44100, 1);
            out += sinf(chimeP[i] * 2 * PI) * env * 0.22f * chimeG;
        }
        chimeN++;
    }
    return out;
}

static int IntroGifFrame(float t) {
    int f = 0;
    while (f < introGifCount - 1 && t >= introGifEnd[f]) f++;
    return f;
}

static Texture2D IntroGifLoad(void) {
    Texture2D tex = { 0 };
    int frames = 0;
    Image anim = LoadImageAnim(INTRO_GIF, &frames);
    if (!anim.data || frames <= 0) return tex;

    float s = fminf(320.0f / anim.width, 240.0f / anim.height);
    int w = (int)fmaxf(roundf(anim.width * s), 1);
    int h = (int)fmaxf(roundf(anim.height * s), 1);

    introGifPx = MemAlloc(sizeof(Color) * w * h * frames);
    introGifEnd = MemAlloc(sizeof(float) * frames);

    for (int f = 0; f < frames; f++) {
        Image one = anim;
        one.data = (Color *)anim.data + (size_t)f * anim.width * anim.height;
        Image img = ImageCopy(one);
        ImageResizeNN(&img, w, h);

        const Color *src = img.data;
        for (int i = 0; i < w * h; i++) {
            int l = (src[i].r * 30 + src[i].g * 59 + src[i].b * 11) / 100;
            introGifPx[(size_t)f * w * h + i] = (src[i].a < 128 || l < 128) ? C0 : C1;
        }
        UnloadImage(img);
    }
    UnloadImage(anim);

    int size = 0;
    unsigned char *file = LoadFileData(INTRO_GIF, &size);
    OutroDelays(file, size, introGifEnd, frames);
    UnloadFileData(file);

    Image first = { introGifPx, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    tex = LoadTextureFromImage(first);
    if (tex.id) introGifCount = frames;
    TraceLog(LOG_INFO, "INTRO: %s has %d frames", INTRO_GIF, frames);
    return tex;
}

#define CONNECT_BG     "assets/crt.png"
#define CONNECT_BUTTON "assets/connectButton.png"
#define CONNECT_CURSOR "assets/cursor.png"
#define CONNECT_HOLD   0.6f

#define CONNECT_MOVE_COUNT ((int)(sizeof(MOUSE_MOVES) / sizeof(MOUSE_MOVES[0])))

static float connectClickAt = -1, connectLen = 0;
static Texture2D connectBg, connectBtn[2], connectCur[2];

static void ConnectTimes(void) {
    connectClickAt = -1;
    for (int i = 0; i < CONNECT_MOVE_COUNT && connectClickAt < 0; i++)
        if (MOUSE_MOVES[i].click) connectClickAt = MOUSE_MOVES[i].t - MOUSE_MOVES[0].t;

    float last = MOUSE_MOVES[CONNECT_MOVE_COUNT - 1].t - MOUSE_MOVES[0].t;
    connectLen = (connectClickAt >= 0 ? connectClickAt : last) + CONNECT_HOLD;
}

static Texture2D ConnectLoadInverted(const char *path) {
    Image img = LoadImage(path);
    if (!img.data) return (Texture2D){ 0 };

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *px = img.data;
    for (int i = 0; i < img.width * img.height; i++) {
        int l = (px[i].r * 30 + px[i].g * 59 + px[i].b * 11) / 100;
        px[i] = px[i].a < 128 ? BLANK : l < 128 ? C1 : C0;
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

static bool ConnectLoad(Texture2D (*load)(const char *)) {
    const char *const need[] = { CONNECT_BUTTON, CONNECT_CURSOR };
    for (int i = 0; i < 2; i++) {
        if (!AssetExists(need[i])) {
            TraceLog(LOG_WARNING, "CONNECT: not found: %s", need[i]);
            return false;
        }
    }

    ConnectTimes();

    if (AssetExists(CONNECT_BG)) connectBg = load(CONNECT_BG);
    else TraceLog(LOG_WARNING, "CONNECT: not found: %s", CONNECT_BG);

    connectBtn[0] = load(CONNECT_BUTTON);
    connectBtn[1] = ConnectLoadInverted(CONNECT_BUTTON);
    connectCur[0] = load(CONNECT_CURSOR);
    connectCur[1] = ConnectLoadInverted(CONNECT_CURSOR);
    return connectBtn[0].id && connectCur[0].id;
}

static void ConnectUnload(void) {
    if (connectBg.id) UnloadTexture(connectBg);
    for (int i = 0; i < 2; i++) {
        if (connectBtn[i].id) UnloadTexture(connectBtn[i]);
        if (connectCur[i].id) UnloadTexture(connectCur[i]);
    }
}

static bool ConnectFinished(float t) { return t >= connectLen; }

static void ConnectDraw(float t) {
    if (connectBg.id)
        DrawTexturePro(connectBg,
            (Rectangle){ 0, 0, (float)connectBg.width, (float)connectBg.height },
            (Rectangle){ 0, 0, 320, 240 }, (Vector2){ 0, 0 }, 0, WHITE);

    int i = 0;
    while (i < CONNECT_MOVE_COUNT - 1 && MOUSE_MOVES[i + 1].t - MOUSE_MOVES[0].t <= t) i++;

    int clicked = connectClickAt >= 0 && t >= connectClickAt;

    Texture2D btn = connectBtn[clicked];
    DrawTexture(btn, (320 - btn.width) / 2, (240 - btn.height) / 2, WHITE);

    DrawTexture(connectCur[clicked], (int)MOUSE_MOVES[i].x,
                (int)MOUSE_MOVES[i].y, WHITE);
}

static void IntroModemLoad(void) {
    int frames = 0;
    Image anim = LoadImageAnim(INTRO_MODEM, &frames);
    if (!anim.data) return;
    if (frames > INTRO_PIPS + 1) frames = INTRO_PIPS + 1;

    for (int f = 0; f < frames; f++) {
        Image one = anim;                        // view into one frame of the strip
        one.data = (Color *)anim.data + (size_t)f * anim.width * anim.height;
        Image img = ImageCopy(one);

        Color *px = img.data;
        for (int i = 0; i < img.width * img.height; i++) {
            int l = (px[i].r * 30 + px[i].g * 59 + px[i].b * 11) / 100;
            px[i] = px[i].a < 128 ? BLANK : l < 128 ? C0 : C1;
        }

        Texture2D tex = LoadTextureFromImage(img);
        UnloadImage(img);
        if (!tex.id) break;
        introModemTex[introModemFrames++] = tex;
    }
    UnloadImage(anim);
}

// missing files are skipped
static void IntroLoad(Texture2D (*load)(const char *)) {
    for (int i = 0; i < (int)INTRO_LIST_COUNT; i++) {
        if (!INTRO_LIST[i]) {
            if (ConnectLoad(load)) introSlide[introCount++] = (Texture2D){ 0 };
            continue;
        }
        if (!AssetExists(INTRO_LIST[i])) {
            TraceLog(LOG_WARNING, "INTRO: slide not found: %s", INTRO_LIST[i]);
            continue;
        }
        if (!strcmp(INTRO_LIST[i], INTRO_GIF)) {
            Texture2D gif = IntroGifLoad();
            if (!gif.id) continue;
            introGif = introCount;
            introSlide[introCount++] = gif;
            continue;
        }
        if (!strcmp(INTRO_LIST[i], INTRO_MODEM)) {
            IntroModemLoad();
            if (introModemFrames == 0) continue;
            introModem = introCount;
            introSlide[introCount++] = introModemTex[0];
            continue;
        }
        Texture2D tex = load(INTRO_LIST[i]);
        if (tex.id) introSlide[introCount++] = tex;
    }
}

static void IntroUnload(void) {
    for (int i = 0; i < introCount; i++)
        if (introSlide[i].id && i != introModem) UnloadTexture(introSlide[i]);
    for (int i = 0; i < introModemFrames; i++) UnloadTexture(introModemTex[i]);
    MemFree(introGifPx);
    MemFree(introGifEnd);
    ConnectUnload();
}

static void IntroStart(void) {
    introNow = 0;
    introT = 0;
    introGifShown = -1;
    introSparked = introLanded = introMorphed = 0;
}

static void IntroPipsUpdate(void) {
    // the pip shows up one frame after its spark, so this check goes first
    if (introLanded < introSparked) {
        FxBurst(7 + introLanded * 10, 9, 12, 70);
        FxShake(2);
        Play(440 + 90 * introLanded, 900, 0, 0.07f);        // climbs with every pip
        introLanded++;
    }
    if (introSparked < INTRO_PIPS && introSparked == introLanded &&
        introT >= PIP_FIRST + introSparked * PIP_EVERY) {
        FxBurst(PIP_SPARK[introSparked].x, PIP_SPARK[introSparked].y, 12, 70);
        introSparked++;
    }
    while (introMorphed < INTRO_PIPS &&
           introT >= PIP_MORPH_AT + introMorphed * PIP_MORPH_STEP) {
        if (introMorphed == 0) Play(700, 2400, 0, 0.18f);   // first one powers up
        else Play(1500 - 110 * introMorphed, -900, 0, 0.035f);
        introMorphed++;
    }
}

static void IntroPipsDraw(void) {
    for (int i = 0; i < introLanded; i++) {
        float age = introT - PIP_FIRST - i * PIP_EVERY;
        int x = 2 + i * 10;

        float p = (introT - PIP_MORPH_AT - i * PIP_MORPH_STEP) / PIP_MORPH;
        p = fminf(fmaxf(p, 0), 1);

        DrawRectangle(x, 4, 10, 10, C0);
        if (age < 0.12f) {                       // flash on landing
            DrawRectangle(x, 4, 10, 10, C1);
        } else if (i == 0) {                     // current level fills up, then blinks
            int fill = (int)(p * 4) * 2;
            if (p < 1 || (int)(GetTime() * 4) % 2 == 0) DrawRectangleLines(x + 1, 5, 8, 8, C1);
            if (p < 1) DrawRectangle(x + 5 - fill / 2, 9 - fill / 2, fill, fill, C1);
            else if ((int)(GetTime() * 4) % 2) DrawRectangle(x + 1, 5, 8, 8, C1);
        } else {                                 // the rest shrink into dots
            int size = 8 - (int)(p * 3 + 0.5f) * 2;
            DrawRectangleLines(x + 5 - size / 2, 9 - size / 2, size, size, C1);
        }

        if (age < 0.2f) {                        // square ring bursting out of the new pip
            int ring = 12 + (int)(age / 0.2f * 16);
            DrawRectangleLines(x + 5 - ring / 2, 9 - ring / 2, ring, ring, C1);
        }
    }
}

// next slide on click or after a while. true when the last one is over
static bool IntroUpdate(float dt, bool click) {
    introT += dt;
    if (introNow == introModem) IntroPipsUpdate();

    // mouse button going down and back up, when the recorded cursor clicks
    if (introNow < introCount && !introSlide[introNow].id && connectClickAt >= 0) {
        float since = introT - connectClickAt;
        if (since >= 0 && since - dt < 0) Play(1800, 0, 0.7f, 0.012f);
        if (since >= 0.09f && since - dt < 0.09f) Play(1100, 0, 0.6f, 0.008f);
    }

    bool over = introT >= INTRO_SLIDE_SECS;
    if (introNow == introGif) over = introT >= introGifEnd[introGifCount - 1] + INTRO_GIF_HOLD;
    else if (introNow == introModem) over = introT >= PIP_SLIDE_SECS;
    else if (introNow < introCount && !introSlide[introNow].id) over = ConnectFinished(introT);
    if (click || over) {
        introNow++;
        introT = 0;
    }

    if (introNow == introGif) {
        int f = IntroGifFrame(introT) + 1;
        int last = introGifCount;
        introCrt = f >= (INTRO_CRT_FRAME < last ? INTRO_CRT_FRAME : last);
        introChime = f >= (INTRO_CHIME_FRAME < last ? INTRO_CHIME_FRAME : last);
    }
    return introNow >= introCount;
}

static void IntroDraw(void) {
    if (introCount == 0) return;
    Texture2D tex = introSlide[introNow < introCount ? introNow : introCount - 1];
    if (!tex.id) { ConnectDraw(introT); return; }
    if (introNow == introGif) {
        int f = IntroGifFrame(introT);
        if (f != introGifShown) {
            UpdateTexture(tex, introGifPx + (size_t)f * tex.width * tex.height);
            introGifShown = f;
        }
    }
    if (introNow == introModem)                  // holds on the last frame if the gif is short
        tex = introModemTex[introSparked < introModemFrames ? introSparked : introModemFrames - 1];
    float s = fminf(320.0f / tex.width, 240.0f / tex.height);
    float w = roundf(tex.width * s), h = roundf(tex.height * s);
    DrawTexturePro(tex, (Rectangle){ 0, 0, (float)tex.width, (float)tex.height },
                   (Rectangle){ roundf((320 - w) / 2), roundf((240 - h) / 2), w, h },
                   (Vector2){ 0, 0 }, 0, WHITE);
    if (introNow == introModem) IntroPipsDraw();
}

#endif