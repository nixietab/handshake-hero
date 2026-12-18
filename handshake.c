// Abandon all hope, ye who enter

#include "raylib.h"
#include "filelist.h"
#include "palette.h"
#include <stddef.h>
#include <math.h>
#include "juice.h"
#include "scrub.h"
#include "sync.h"
#include "done.h"
#include "intro.h"
#include "ride.h"
#include "warning.h"
#include "dial.h"
#include "menu.h"
#include "echo.h"
#include "assets.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>


EM_JS(void, WebMouseInit, (void), {
    globalThis.hhMouse = [0.5, 0.5];
    var track = function(e) {
        var c = Module['canvas'] || document.getElementById('canvas');
        var r = c.getBoundingClientRect();
        if (r.width > 0 && r.height > 0)
            globalThis.hhMouse = [(e.clientX - r.left) / r.width, (e.clientY - r.top) / r.height];
    };
    window.addEventListener('pointermove', track, true);
    window.addEventListener('pointerdown', track, true);
});
EM_JS(float, WebMouseX, (void), { return globalThis.hhMouse[0]; });
EM_JS(float, WebMouseY, (void), { return globalThis.hhMouse[1]; });
#endif

#define W 320
#define H 240
#define GW 80
#define GH 60
#define LENGTH 12.0f
#define DIAL_REST_ANG 40.0f
#define NEEDLE_DX -13
#define NEEDLE_DY 2
#define GOAL ((SCRUB_X1 - SCRUB_X0) * (SCRUB_Y1 - SCRUB_Y0) * 0.82f)


// Load a png using the game palette
// si pones un color que no use los const de las paletas te pego un tiro
static Texture2D LoadPalette(const char *path) {
    Image img = LoadImage(path);
    if (!img.data) return (Texture2D){ 0 };

    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *px = img.data;
    for (int i = 0; i < img.width * img.height; i++) {
        int l = (px[i].r * 30 + px[i].g * 59 + px[i].b * 11) / 100;
        px[i] = px[i].a < 128 ? BLANK : l < 128 ? C0 : C1;
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    return tex;
}

typedef enum { TITLE, DIAL, RING, REPEAT, ECHO, FLIP, SCRUB, WAVE, AUTH, OUTRO, DONE, CREDITS, INTRO, WARNING } State;

// Credits button on the title screen
static const Rectangle CREDITS_BTN = { 125, 196, 70, 16 };
#define FLAG_W 56
#define FLAG_H 36

typedef struct {
    float f, slide, noise, phase;
    int left;
    float f2, p2;
    float pan, pan2;
} Sfx;

static Sfx sfx[4];
static volatile float freq = 600, noise = 0, vol = 0;
static volatile float toneA = 0, toneB = 0;
static float pendingF2 = 0;
static volatile float ringback = 0;
static volatile float toneVol = 1;

static volatile float voicePan = 0;
static volatile float panA = 0, panB = 0;
static volatile float ringPan = 0;

static float PanX(float x) {
    return fminf(fmaxf(x / W * 2 - 1, -1), 1) * 0.8f;
}

static inline void Gains(float p, float *l, float *r) {
    p = fminf(fmaxf(p, -1), 1);
    *l = sqrtf(1 - p);
    *r = sqrtf(1 + p);
}

static void PlayPan(float f, float slide, float n, float secs, float pan, float pan2) {
    static int next = 0;
    sfx[next] = (Sfx){ f, slide, n, 0, (int)(secs * 44100), pendingF2, 0, pan, pan2 };
    next = (next + 1) % 4;
}

static void Play(float f, float slide, float n, float secs) {
    PlayPan(f, slide, n, secs, 0, 0);
}

static void PlayAt(float f, float slide, float n, float secs, float pan) {
    PlayPan(f, slide, n, secs, pan, pan);
}

// the insect voices on their own pool
typedef struct {
    float f, phase, pan;
    int age, period, len, clicks;
} Chit;

static Chit chits[8];

static void Chitter(int clicks, float pan) {
    static int next = 0;
    Chit c = { 0 };
    c.f = (float)GetRandomValue(2200, 5200);
    c.pan = pan;
    c.period = GetRandomValue(700, 1300);   // 16-30 ms between clicks
    c.len = GetRandomValue(100, 260);       // 2-6 ms each
    c.clicks = clicks;
    chits[next] = c;
    next = (next + 1) % 8;
}

static void AudioCB(void *buffer, unsigned int frames) {
    short *out = buffer;
    static float phase = 0, pa = 0, pb = 0, f = 600, v = 0;
    static float pv = 0, pA = 0, pB = 0, pr = 0;
    static unsigned int seed = 1;

    for (unsigned int i = 0; i < frames; i++) {
        seed = seed * 1103515245u + 12345u;
        float n = ((seed >> 16) & 1) ? 1.0f : -1.0f;

        f += (freq - f) * 0.003f;
        v += (vol - v) * 0.002f;
        pv += (voicePan - pv) * 0.0006f;
        pA += (panA - pA) * 0.0006f;
        pB += (panB - pB) * 0.0006f;
        pr += (ringPan - pr) * 0.0006f;
        phase = fmodf(phase + f / 44100, 1);

        float L = 0, R = 0, gl, gr;
        float s = ((phase < 0.5f ? 1 : -1) * (1 - noise) + n * noise) * v;

        Gains(pv, &gl, &gr);
        L += s * gl;
        R += s * gr;

        pa = fmodf(pa + toneA / 44100, 1);
        pb = fmodf(pb + toneB / 44100, 1);

        float sa = sinf(pa * 2 * PI) * 0.5f * toneVol;
        float sb = sinf(pb * 2 * PI) * 0.5f * toneVol;

        Gains(pA, &gl, &gr);
        L += sa * gl;
        R += sa * gr;

        Gains(pB, &gl, &gr);
        L += sb * gl;
        R += sb * gr;

        static float rp = 0, rg = 0;
        rg += (ringback - rg) * 0.001f;
        rp = fmodf(rp + 425.0f / 44100, 1);

        float sr = sinf(rp * 2 * PI) * rg * 0.35f;
        Gains(pr, &gl, &gr);
        L += sr * gl;
        R += sr * gr;

        float intro = IntroSample();
        L += intro;
        R += intro;

        for (int k = 0; k < 4; k++) {
            Sfx *e = &sfx[k];
            if (e->left <= 0) continue;

            e->left--;
            e->f += e->slide / 44100;
            e->phase = fmodf(e->phase + e->f / 44100, 1);

            if (e->f2 > 0) {
                e->p2 = fmodf(e->p2 + e->f2 / 44100, 1);
                float s1 = sinf(e->phase * 2 * PI) * 0.8f;
                float s2 = sinf(e->p2 * 2 * PI) * 0.8f;

                Gains(e->pan, &gl, &gr);
                L += s1 * gl;
                R += s1 * gr;

                Gains(e->pan2, &gl, &gr);
                L += s2 * gl;
                R += s2 * gr;
            } else {
                float sq = (e->phase < 0.5f ? 1 : -1) * (1 - e->noise) + n * e->noise;
                Gains(e->pan, &gl, &gr);
                L += sq * gl;
                R += sq * gr;
            }
        }

        for (int k = 0; k < 8; k++) {
            Chit *c = &chits[k];
            if (c->clicks <= 0) continue;

            if (c->age < c->len) {
                float env = 1 - (float)c->age / c->len;
                c->phase = fmodf(c->phase + c->f * (0.5f + env) / 44100, 1);   // chirps downward
                float click = ((c->phase < 0.3f ? 1 : -1) * 0.6f + n * 0.4f) * env * env * 0.9f;
                Gains(c->pan, &gl, &gr);
                L += click * gl;
                R += click * gr;
            }

            if (++c->age >= c->period) {
                // uneven rhythm and pitch, so it twitches
                c->age = 0;
                c->clicks--;
                c->f *= 0.75f + (seed >> 20 & 511) / 1024.0f;
                c->f = fminf(fmaxf(c->f, 1800), 6000);
                c->period = 500 + (seed >> 8 & 1023);
            }
        }

        out[2 * i] = (short)(fmaxf(-3, fminf(3, L)) * 3000);
        out[2 * i + 1] = (short)(fmaxf(-3, fminf(3, R)) * 3000);
    }
}

static void Tone(float a, float b, float secs, float pan, float width) {
    pendingF2 = b;
    PlayPan(a, 0, 0, secs, pan - width, pan + width);
    pendingF2 = 0;
}

static void DrawCenteredText(const char *text, int y, int size, Color color) {
    DrawText(text, (W - MeasureText(text, size)) / 2, y, size, color);
}

#define TRANS_DUR 0.25f
static float transT = TRANS_DUR;

static float Hash01(int a, int b, int c) {
    unsigned int h = (unsigned int)a * 73856093u ^ (unsigned int)b * 19349663u ^ (unsigned int)c * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (h & 0xFFFF) / 65535.0f;
}

static void DrawTransition(float p) {
    for (int j = 0; j < GH; j++) {
        for (int i = 0; i < GW; i++) {
            float clearAt = 0.6f * j / GH + 0.4f * Hash01(i, j, 0);
            if (clearAt > p)
                DrawRectangle(i * 4, j * 4, 4, 4, C0);
        }
    }
}

// Global stage variables
static bool fallback = false;
static float answerLock = 0;
static float zoneY, zoneV, toneY, toneGoal, jumpT;
static float syncPhase, syncCycles;
static float myPhase, myCycles;
static float syncHold = 0;
static bool syncOn = false;
#define WAVE_SWAP 0.9f
static float swapT = 0, oldPhase, oldCycles;

static float gateX, gateBase;
static float barX[4], echoHP, roundWait, judgeT;
static int barRes[4], barCount;
static const char *judge = "";

// AUTH stage globals
#define MAX_SPIDERS 24

typedef struct {
    Vector2 foot;
    Vector2 swingStart;
    Vector2 swingTarget;
    float swingT;
    bool down;
    float trigger, reach, spread, quick, lift;   // rerolled every step
} Leg;

typedef struct {
    Vector2 pos;
    float stepRate;
    float strideLen;
    Leg leg[4];
    bool active;
    float ang, veer, veerGoal;   // heading, and how far off course it drifts
    float pace, moodT;           // current speed multiplier and time left on it
} Spider;

static int octVal[4];
static int octUnlocked = 0;
static float fxDoneT = 0;
static int dryKills = 0;
static float scrubHold = 0;   // time left admiring the cleaned picture
static float spawnTimer = 0;
static Spider spiders[MAX_SPIDERS];

static Vector2 brushTrail[6];
static int trailHead = 0;

static float Rnd(float a, float b) {
    return a + (b - a) * GetRandomValue(0, 1000) / 1000.0f;
}

static void RollStep(Leg *l) {
    l->trigger = Rnd(0.75f, 1.25f);
    l->reach = Rnd(0.55f, 0.95f);
    l->spread = Rnd(-2.0f, 2.5f);
    l->quick = Rnd(0.8f, 1.35f);
    l->lift = Rnd(2.5f, 6.0f);
}

// Every so often scurry, creep or freeze, and pick a new drift
static void RollMood(Spider *s) {
    if (GetRandomValue(0, 99) < 8) {
        s->pace = 0;
        s->moodT = Rnd(0.1f, 0.25f);
    } else {
        s->pace = Rnd(0.8f, 1.8f);
        s->moodT = Rnd(0.3f, 1.0f);
    }
    s->veerGoal = Rnd(-0.9f, 0.9f);
}

static Vector2 LegIdealFoot(Spider *s, int idx, float dirX, float dirY, float reachAhead) {
    int front = (idx < 2) ? 1 : -1;
    int side = (idx % 2 == 0) ? -1 : 1;
    float perpX = -dirY, perpY = dirX;

    return (Vector2){
        s->pos.x + dirX * (front * 4.5f + reachAhead) + perpX * (side * (8.5f + s->leg[idx].spread)),
        s->pos.y + dirY * (front * 4.5f + reachAhead) + perpY * (side * (8.5f + s->leg[idx].spread))
    };
}

static void InitSpider(Spider *s, Vector2 pos, float stepRate, float strideLen, Vector2 core) {
    float dx = core.x - pos.x;
    float dy = core.y - pos.y;
    float len = fmaxf(hypotf(dx, dy), 0.001f);
    float dirX = dx / len, dirY = dy / len;

    s->pos = pos;
    s->stepRate = stepRate;
    s->strideLen = strideLen;
    s->active = true;
    s->ang = atan2f(dy, dx);
    RollMood(s);
    s->pace = Rnd(0.8f, 1.4f);   // never spawn frozen
    s->veer = s->veerGoal;

    for (int i = 0; i < 4; i++) {
        RollStep(&s->leg[i]);
        bool diagA = (i == 0 || i == 3);
        float offset = (diagA ? 1 : -1) * s->strideLen * Rnd(0.1f, 0.6f);
        Vector2 base = LegIdealFoot(s, i, dirX, dirY, offset);
        s->leg[i].foot = base;
        s->leg[i].swingStart = base;
        s->leg[i].swingTarget = base;
        s->leg[i].swingT = 0.0f;
        s->leg[i].down = true;
    }
}

static void StepSpider(Spider *s, float dt, Vector2 core) {
    float dx = core.x - s->pos.x;
    float dy = core.y - s->pos.y;
    float dist = fmaxf(hypotf(dx, dy), 0.001f);
    s->moodT -= dt;
    if (s->moodT <= 0) {
        RollMood(s);
        // a nervous twitch of one leg while frozen
        if (s->pace == 0) {
            Leg *l = &s->leg[GetRandomValue(0, 3)];
            if (l->down) {
                l->down = false;
                l->swingStart = l->foot;
                l->swingT = 0.0f;
                Chitter(GetRandomValue(4, 8), PanX(s->pos.x));
            }
        }
    }
    s->veer += (s->veerGoal - s->veer) * fminf(dt * 5, 1);

    // Drift fades out near the core, so it always arrives
    float fade = fminf(fmaxf((dist - 12) / 50, 0), 1);
    s->ang = atan2f(dy, dx) + s->veer * fade;
    float dirX = cosf(s->ang), dirY = sinf(s->ang);
    float speed = s->stepRate * s->strideLen * s->pace;

    int plantedCount = 0;
    Vector2 pull = { 0, 0 };

    for (int i = 0; i < 4; i++) {
        Leg *l = &s->leg[i];
        Vector2 ideal = LegIdealFoot(s, i, dirX, dirY, s->strideLen * 0.55f);

        if (l->down) {
            plantedCount++;

            float stepDist = speed * dt;
            pull.x += dirX * stepDist;
            pull.y += dirY * stepDist;

            float stretch = hypotf(ideal.x - l->foot.x, ideal.y - l->foot.y);
            int partner = (i == 0) ? 3 : (i == 1) ? 2 : (i == 2) ? 1 : 0;
            bool partnerDown = s->leg[partner].down;

            if (stretch >= s->strideLen * l->trigger && partnerDown) {
                l->down = false;
                l->swingStart = l->foot;
                RollStep(l);
                l->swingT = 0.0f;
            }
        } else {
            l->swingT += dt * s->stepRate * 2.2f * l->quick * fmaxf(s->pace, 0.8f);
            float u = fminf(l->swingT, 1.0f);
            float ease = u * u * (3.0f - 2.0f * u);

            Vector2 tgt = LegIdealFoot(s, i, dirX, dirY, s->strideLen * l->reach);
            float perpX = -dirY, perpY = dirX;
            int side = (i % 2 == 0) ? -1 : 1;
            float arcLift = sinf(u * PI) * l->lift;

            l->foot.x = l->swingStart.x + (tgt.x - l->swingStart.x) * ease + perpX * (side * arcLift * 0.5f);
            l->foot.y = l->swingStart.y + (tgt.y - l->swingStart.y) * ease - arcLift;

            if (l->swingT >= 1.0f) {
                l->foot = tgt;
                l->down = true;
                // mostly a tick or two, now and then a long chatter
                int roll = GetRandomValue(0, 99);
                if (roll < 8) Chitter(GetRandomValue(5, 9), PanX(l->foot.x));
                else if (roll < 55) Chitter(GetRandomValue(1, 2), PanX(l->foot.x));
            }
        }
    }

    if (plantedCount > 0) {
        s->pos.x += pull.x / plantedCount;
        s->pos.y += pull.y / plantedCount;
    } else {
        s->pos.x += dirX * speed * 0.5f * dt;
        s->pos.y += dirY * speed * 0.5f * dt;
    }
}

static void DrawQuadSpider(Spider *s, Texture2D texture) {
    float ang = s->ang;
    float ca = cosf(ang), sa = sinf(ang);

    for (int i = 0; i < 4; i++) {
        int front = (i < 2) ? 1 : -1;
        int side = (i % 2 == 0) ? -1 : 1;

        Vector2 hip = {
            s->pos.x + ca * (front * 2.5f) - sa * (side * 2.0f),
            s->pos.y + sa * (front * 2.5f) + ca * (side * 2.0f)
        };

        float lift = s->leg[i].down ? 0.0f : sinf(fminf(s->leg[i].swingT, 1.0f) * PI) * 3.0f;
        Vector2 knee = {
            (hip.x + s->leg[i].foot.x) * 0.5f - sa * (side * 2.5f),
            (hip.y + s->leg[i].foot.y) * 0.5f + ca * (side * 2.5f) - lift
        };

        DrawLineV(hip, knee, C1);
        DrawLineV(knee, s->leg[i].foot, C1);
    }

    if (texture.id) {
        float scale = 10.0f / fmaxf(texture.width, texture.height);
        float w = texture.width * scale;
        float h = texture.height * scale;

        DrawTexturePro(
            texture,
            (Rectangle){ 0, 0, (float)texture.width, (float)texture.height },
            (Rectangle){ s->pos.x, s->pos.y, w, h },
            (Vector2){ w / 2, h / 2 },
            ang * RAD2DEG + 90,
            WHITE
        );
    } else {
        DrawCircle((int)s->pos.x, (int)s->pos.y, 3, C1);
    }
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    AssetsInit();                         // make raylib read every asset from the binary
    InitWindow(W * 4, H * 4, "HANDSHAKE HERO");
#if !defined(PLATFORM_WEB) && !defined(__APPLE__)
    {
        Image icon = LoadImage("assets/icon.png");
        if (icon.data) {
            SetWindowIcon(icon);
            UnloadImage(icon);
        }
    }
#endif
    SetExitKey(KEY_NULL);
    InitAudioDevice();
#if defined(PLATFORM_WEB)
    WebMouseInit();
#endif
    SetTargetFPS(60);

    AudioStream stream = LoadAudioStream(44100, 16, 2);
    SetAudioStreamCallback(stream, AudioCB);
    PlayAudioStream(stream);

    RenderTexture2D rt = LoadRenderTexture(W, H);
    SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);

    Texture2D needle = { 0 };
    if (AssetExists("assets/needle.png"))
        needle = LoadPalette("assets/needle.png");
    else if (AssetExists("needle.png"))
        needle = LoadPalette("needle.png");
    bool hasNeedle = needle.id > 0;

    Texture2D menuBackground = { 0 };
    if (AssetExists("assets/menu.png"))
        menuBackground = LoadPalette("assets/menu.png");
    bool hasMenuBackground = menuBackground.id > 0;

    Texture2D telefono = { 0 };
    if (AssetExists("assets/telefono.png"))
        telefono = LoadPalette("assets/telefono.png");
    bool hasTelefono = telefono.id > 0;

    Texture2D modem = { 0 };
    if (AssetExists("assets/modem.png"))
        modem = LoadPalette("assets/modem.png");
    else if (AssetExists("modem.png"))
        modem = LoadPalette("modem.png");
    bool hasModem = modem.id > 0;

    Texture2D spider = { 0 };
    if (AssetExists("assets/spider.png"))
        spider = LoadPalette("assets/spider.png");

    Texture2D flag = { 0 };
    if (AssetExists("assets/flag.png"))
        flag = LoadPalette("assets/flag.png");

    ScrubLoad();
    DoneLoad(LoadPalette);
    IntroLoad(LoadPalette);
    WarningLoad(LoadPalette);
    DialLoad(LoadPalette);

    State state = WARNING;

    float t = 0, rot = 0, last = 0, y = 120, bps = 300;
    int digit = 0, num[4] = { 0 }, grab = 0, clean = 0, notes = 0;
    const char *downloadFile = NULL;
    double runStart = 0;          // real time when the dial screen opened
    float runTime = 0;            // total time from dial to download

    bool dirty[GH][GW], wasOn = false;
    int k = 0, shown = -1, seq[4];
    Vector2 prev = { 0 };

    for (int i = 0; i < 6; i++)
        brushTrail[i] = (Vector2){ 160, 120 };

    while (!WindowShouldClose()) {
        float dt = FxUpdate(GetFrameTime());
        t += dt;
        transT += dt;

        if (IsKeyPressed(KEY_F11))
            ToggleBorderlessWindowed();

        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
        float scale = fminf(sw / W, sh / H);
        Rectangle dst = { (sw - W * scale) / 2, (sh - H * scale) / 2, W * scale, H * scale };

#if defined(PLATFORM_WEB)
        Vector2 m = { (WebMouseX() * sw - dst.x) / scale, (WebMouseY() * sh - dst.y) / scale };
#else
        SetMouseOffset((int)-dst.x, (int)-dst.y);
        SetMouseScale(1.0f / scale, 1.0f / scale);

        Vector2 m = GetMousePosition();
#endif
        bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        State was = state;

        vol = noise = toneA = toneB = ringback = 0;
        toneVol = 1;
        introCrt = introChime = 0;
        voicePan = panA = panB = ringPan = 0;

        bool overCredits = state == TITLE && CheckCollisionPointRec(m, CREDITS_BTN);

        if (state == WARNING) {
            if (click && t > WARNING_WAIT) state = TITLE;

        } else if (IsKeyPressed(KEY_ESCAPE) && state != TITLE) {
            state = TITLE;

        } else if (overCredits && click) {
            state = CREDITS;

        } else if (state == CREDITS) {
            if (click && t > 0.2f) state = TITLE;

        } else if (state == TITLE && click && introCount) {
            IntroStart();
            state = INTRO;

        } else if ((state == INTRO && IntroUpdate(dt, click)) ||
                   ((state == TITLE || (state == DONE && t > 1.5f)) && click)) {
            state = DIAL;
            runStart = GetTime();
            digit = grab = 0;
            rot = 0;
            bps = 300;

            for (int i = 0; i < 4; i++)
                num[i] = GetRandomValue(0, 9);

        } else if (state == DIAL) {
            if (digit == 0 && !grab) {
                toneA = 350;
                toneB = 440;
            }

            float max = 50 + 27.0f * num[digit < 4 ? digit : 3];
            float ang = atan2f(m.y - 130, m.x - 160) * RAD2DEG;
            float old = rot;

            if (click && rot <= 0 && digit < 4) {
                for (int i = 0; i < 10; i++) {
                    float ha = (-10 - 27.0f * i + rot) * DEG2RAD;
                    Vector2 hole = { 160 + 52 * cosf(ha), 130 + 52 * sinf(ha) };

                    if (CheckCollisionPointCircle(m, hole, 14)) {
                        grab = 1;
                        last = ang;
                        Play(300, 0, 0.2f, 0.03f);
                        break;
                    }
                }
            }

            if (grab && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                float d = ang - last;
                if (d > 180) d -= 360;
                if (d < -180) d += 360;
                rot = fminf(fmaxf(rot + d, 0), max);
                last = ang;
            } else if (grab) {
                grab = 0;

                if (rot > max - 20) {
                    int key = (num[digit] + 1) % 10;
                    const float row[4] = { 697, 770, 852, 941 };
                    const float col[3] = { 1209, 1336, 1477 };

                    Tone(key ? row[(key - 1) / 3] : row[3],
                         key ? col[(key - 1) % 3] : col[1],
                         0.25f, 0, 0);
                    digit++;
                    FxType(digit - 1);
                    DialSend();
                } else {
                    Play(150, -200, 0.3f, 0.2f);
                    DialClick();
                }
            } else {
                rot = fmaxf(rot - 400 * dt, 0);
            }

            if ((int)(rot / 30) != (int)(old / 30)) {
                Play(grab ? 900 : 600, 0, 0.7f, 0.012f);
                DialClick();
            }

            DialUpdate(digit == 0 && !grab, dt);

            if (digit == 4 && fxTypeT <= 0)
                state = RING;

        } else if (state == RING) {
            const float ringOn = 1.8f, ringOff = 1.2f;
            const float ringCycle = ringOn + ringOff;
            const float ringEnd = 2 * ringCycle;
            const float answerDur = 12.0f;

            if (t < ringEnd) {
                bool ringing = fmodf(t, ringCycle) < ringOn;

                if (ringing) {
                    ringback = 1;
                    float sweep = fmodf(t, ringCycle) / ringOn;
                    ringPan = (((int)(t / ringCycle) % 2) ? 1 - sweep : sweep) * 1.2f - 0.6f;
                }

                if (click)
                    PlayAt(100, 0, 0.5f, 0.08f, PanX(m.x));

            } else if (t < ringEnd + answerDur) {
                if (t - dt < ringEnd) transT = 0;

                zoneV += (IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? -420 : 340) * dt;
                zoneY += zoneV * dt;

                if (zoneY < 90 || zoneY > 170) {
                    zoneY = fminf(fmaxf(zoneY, 90), 170);
                    zoneV *= -0.3f;
                }

                jumpT -= dt;
                if (jumpT <= 0) {
                    toneGoal = GetRandomValue(76, 184);
                    jumpT = GetRandomValue(50, 110) / 100.0f;
                }

                float step = (50 + 80 * answerLock) * dt;
                toneY += fminf(fmaxf(toneGoal - toneY, -step), step);

                bool inside = fabsf(toneY - zoneY) < 20;
                answerLock += (inside ? 0.22f : -0.13f) * dt;
                answerLock = fminf(fmaxf(answerLock, 0), 1);

                freq = 2900 - toneY * 5;
                noise = inside ? 0 : 0.4f;
                vol = inside ? 0.8f : 0.35f;
                voicePan = inside ? 0 : fminf(fmaxf((toneY - zoneY) / 60, -1), 1) * 0.8f;

                // particles time bar when the last quarter is running out
                float left = (ringEnd + answerDur - t) / answerDur;
                if (left > 0 && left <= 0.25f && GetRandomValue(0, 1))
                    FxBurst(W * left, 236, 1, 60);

                if (answerLock >= 1.0f) {
                    fallback = false;
                    Play(2500, 800, 0, 0.12f);
                    state = REPEAT;
                }
            } else {
                fallback = answerLock < 0.8f;
                state = REPEAT;
            }

        } else if (state == REPEAT) {
            int i = t < 0.5f ? -1 : (int)((t - 0.5f) / 0.45f);

            if (i >= 0 && i < 4 && i != shown) {
                shown = i;
                Tone(seq[i] ? 1850 : 1180, seq[i] ? 1650 : 980, 0.25f,
                     seq[i] ? 0.7f : -0.7f, 0.2f);
            }

            if (i >= 4 && click) {
                int side = m.x > W / 2;
                Tone(side ? 1850 : 1180, side ? 1650 : 980, 0.2f,
                     side ? 0.7f : -0.7f, 0.2f);

                if (side == seq[k]) {
                    FxBurst(side ? 230 : 90, 135, 22, 130); FxShake(2);
                    k++;
                } else {
                    k = 0;
                    shown = -1;
                    t = 0;
                    Play(100, 0, 0.5f, 0.3f);
                    FxBad(NULL);
                }

                if (k == 4)
                    state = ECHO;
            }

        } else if (state == ECHO) {
            int level = k < 3 ? k : 3;
            judgeT -= dt;

            if (barCount == 0) {
                barCount = level + 1;
                float x = 300;
                gateBase = GetRandomValue(70, 150);

                for (int i = 0; i < barCount; i++) {
                    barX[i] = x;
                    barRes[i] = 0;
                    x += GetRandomValue(45, 95);
                }

                roundWait = 0.7f;
                PlayAt(1400, -600, 0, 0.05f, PanX(300));
            }

            gateX = gateBase + (level >= 2 ? 22 * sinf(t * 2.2f) : 0);
            int next = -1;

            for (int i = 0; i < barCount; i++) {
                if (barRes[i]) continue;
                barX[i] -= (150 + 35 * level) * dt;

                if (barX[i] < gateX - 24) {
                    barRes[i] = 2;
                    judge = "MISS";
                    FxShake(5);
                    judgeT = 0.5f;
                    PlayAt(120, 0, 0.5f, 0.12f, PanX(gateX));
                } else if (next < 0) {
                    next = i;
                }
            }

            if (next >= 0 && barX[next] <= 290) {
                float closeness = 1 - fminf(fmaxf((barX[next] - gateX) / 260, 0), 1);
                freq = 400 + 700 * closeness;
                vol = 0.12f;
                voicePan = PanX(barX[next]);
            }

            if (click && next >= 0 && barX[next] <= 290) {
                float off = fabsf(barX[next] - gateX);

                if (off < 18) {
                    barRes[next] = 1;
                    echoHP -= off < 6 ? 14 : 9;
                    judge = off < 6 ? "PERFECT!" : "GOOD";
                    FxBurst(gateX, 130, off < 6 ? 40 : 18, 150);
                    FxShake(off < 6 ? 4 : 2);
                    if (off < 6) { FxLock(gateX, 130); FxFreeze(0.07f); }
                    PlayAt(off < 6 ? 900 : 500, 1000, 0, 0.08f, PanX(gateX));
                } else {
                    barRes[next] = 2;
                    judge = barX[next] > gateX ? "EARLY" : "LATE";
                    FxShake(5);
                    PlayAt(120, 0, 0.5f, 0.12f, PanX(gateX));
                }

                judgeT = 0.5f;
            }

            bool live = false;
            for (int i = 0; i < barCount; i++)
                live = live || !barRes[i];

            if (!live) {
                roundWait -= dt;

                if (roundWait <= 0) {
                    if (echoHP <= 0)
                        state = FLIP;
                    else {
                        k++;
                        barCount = 0;
                    }
                }
            }

        } else if (state == FLIP) {
            float inPhase = m.x / W * 4 * PI;
            float inCycles = 2 + 4 * (1 - m.y / H);

            if (shown != k) {
                shown = k;
                syncHold = 0;
                syncOn = false;

                do {
                    syncPhase = GetRandomValue(0, 628) / 100.0f;
                    syncCycles = GetRandomValue(30, 50) / 10.0f;
                } while (fabsf(remainderf(syncPhase - inPhase, 2 * PI)) < 1.2f ||
                         fabsf(syncCycles - inCycles) < 0.7f);
            }

            if (k == 2) {
                syncPhase += 0.6f * sinf(t * 0.9f) * dt;
                syncCycles += 0.15f * cosf(t * 0.7f) * dt;
            }

            myPhase = (k == 1) ? syncPhase : inPhase;
            myCycles = (k == 0) ? syncCycles : inCycles;

            float dp = fabsf(remainderf(syncPhase - myPhase, 2 * PI));
            float dc = fabsf(syncCycles - myCycles);
            bool on = dp < 0.4f && dc < 0.22f;

            if (on && !syncOn)
                Play(850, 0, 0, 0.06f);
            syncOn = on;

            float err = fminf(fmaxf(dp / PI, dc / 2), 1);
            toneA = 330;
            toneB = on ? 495 : 333 + 4 * err;
            toneVol = 0.35f;

            float width = on ? 0 : 0.35f + 0.6f * err;
            panA = -width;
            panB = width;

            syncHold += (on ? 1.1f : -0.7f) * dt;
            syncHold = fminf(fmaxf(syncHold, 0), 1);
            swapT -= dt;
            if (swapT > 0) syncHold = 0;
            if (on && GetRandomValue(0, 1)) {
                // sparks ride both ends of the SyncGui meter as they close in
                FxBurst(10 + 150 * syncHold, 232, 1, 60);
                FxBurst(310 - 150 * syncHold, 232, 1, 60);
            }

            if (syncHold >= 1) {
                k++;
                Play(650 + 180 * k, 0, 0, 0.14f);
                swapT = WAVE_SWAP;
                oldPhase = syncPhase;
                oldCycles = syncCycles;
                syncHold = 0;
                FxShake(3);
            }

            if (k == 3 && swapT <= WAVE_SWAP / 2)
                state = SCRUB;

        } else if (state == SCRUB) {
            if (scrubHold > 0) {
                scrubHold -= dt;
                if (scrubHold <= 0) {
                    state = WAVE;
                    y = m.y;
                    wasOn = false;
                }
            } else {
                brushTrail[trailHead] = m;
                trailHead = (trailHead + 1) % 6;

                float moved = hypotf(m.x - prev.x, m.y - prev.y);

                for (int j = SCRUB_Y0; j < SCRUB_Y1; j++) {
                    for (int i = SCRUB_X0; i < SCRUB_X1; i++) {
                        if (!dirty[j][i]) continue;
                        Vector2 c = { i * 4 + 2, j * 4 + 2 };

                        for (int q = 0; q <= 4; q++) {
                            Vector2 p = {
                                prev.x + (m.x - prev.x) * q / 4.0f,
                                prev.y + (m.y - prev.y) * q / 4.0f
                            };

                            if (CheckCollisionPointCircle(c, p, 18)) {
                                dirty[j][i] = false;
                                clean++;
                                if (GetRandomValue(0, 9) == 0) FxBurst(c.x, c.y, 1, 80);
                                break;
                            }
                        }
                    }
                }

                prev = m;
                noise = 1 - 0.8f * clean / GOAL;
                freq = 500 + fminf(moved, 40) * 50;
                vol = moved > 1 ? 0.9f : 0.2f;
                voicePan = PanX(m.x);

                if (clean >= GOAL * 0.8f && clean < GOAL && GetRandomValue(0, 1))
                    FxBurst(56 + 256 * clean / GOAL, 214, 1, 60);

                if (clean >= GOAL) {
                    scrubHold = 1.5f;
                    for (int j = 0; j < GH; j++)
                        for (int i = 0; i < GW; i++)
                            dirty[j][i] = false;
                    FxShake(3);
                    Play(900, 1800, 0, 0.2f);
                }
            }

        } else if (state == WAVE) {
            y += (m.y - y) * 0.4f;
            y = fminf(fmaxf(y, RIDE_TOP), RIDE_BOTTOM);

            float dist = fabsf(y - Target(t - 1.5f));
            bool on = dist < 15;

            if (on && !wasOn)
                PlayAt(1500, 4000, 0, 0.05f, PanX(70));

            wasOn = on;
            bps = fminf(fmaxf(bps + (on ? 5500 : -2000) * dt, 300), 56000);
            if (RideUpdate(bps, y, dt))
                Play(500, 2600, 0, 0.18f);          // turbo kicks in

            freq = 2400 - y * 12;
            noise = on ? 0.05f : fminf(dist / 80, 0.7f);
            vol = 1;
            voicePan = fminf(fmaxf((y - Target(t - 1.5f)) / 60, -1), 1) * 0.8f;

            if (t > LENGTH + 1.5f) {
                bps = fminf(bps, fallback ? 33600 : 56000);
                state = AUTH;
            }

        } else if (state == AUTH) {
            const Vector2 core = { 160, 128 };

            if (click) {
                PlayAt(950, -1400, 0.35f, 0.02f, PanX(m.x));
                fxZapN = 0;
                fxZapFrames = 2;
                for (int i = 0; i < MAX_SPIDERS; i++)
                    if (spiders[i].active) fxZapPos[fxZapN++] = spiders[i].pos;
            }

            if (octUnlocked >= 4) {
                // Hold on the finished link before downloading
                fxDoneT -= dt;
                if (fxDoneT <= 0) state = OUTRO;
            } else {
            spawnTimer -= dt;
            if (spawnTimer <= 0) {
                spawnTimer = fmaxf(0.22f, 0.62f - octUnlocked * 0.1f);

                for (int i = 0; i < MAX_SPIDERS; i++) {
                    if (spiders[i].active) continue;

                    int edge = GetRandomValue(0, 3);
                    Vector2 sp = { 0 };
                    if (edge == 0) sp = (Vector2){ (float)GetRandomValue(0, W), 36 };
                    else if (edge == 1) sp = (Vector2){ (float)GetRandomValue(0, W), H + 10 };
                    else if (edge == 2) sp = (Vector2){ -10, (float)GetRandomValue(36, H) };
                    else sp = (Vector2){ W + 10, (float)GetRandomValue(36, H) };

                    float rate = (4.3f + octUnlocked * 0.9f + GetRandomValue(0, 10) * 0.1f) * 0.8f;   // spider speed
                    float stride = 7.5f + GetRandomValue(0, 3);
                    InitSpider(&spiders[i], sp, rate, stride, core);
                    break;
                }
            }

            for (int i = 0; i < MAX_SPIDERS; i++) {
                Spider *s = &spiders[i];
                if (!s->active) continue;

                StepSpider(s, dt, core);

                float dist = hypotf(core.x - s->pos.x, core.y - s->pos.y);

                if (click && hypotf(m.x - s->pos.x, m.y - s->pos.y) < 12.0f) {
                    s->active = false;
                    PlayAt(780, -520, 0.7f, 0.08f, PanX(s->pos.x));
                    FxBurst(s->pos.x, s->pos.y, 5, 90); FxShake(2); FxFreeze(0.035f);

                    if (GetRandomValue(1, 100) <= 35 || dryKills >= 3) {
                        dryKills = 0;
                        octUnlocked++;
                        Play(550 + octUnlocked * 220, 250, 0.0f, 0.12f);
                        if (octUnlocked >= 4) {
                            fxDoneT = 2.2f;
                            for (int j = 0; j < 4; j++) fxLink[j] = -0.2f * j;
                            for (int j = 0; j < MAX_SPIDERS; j++) spiders[j].active = false;
                            break;
                        }
                    } else {
                        dryKills++;
                    }
                    continue;
                }

                if (dist < 6.0f) {
                    s->active = false;
                    octUnlocked = 0;
                    dryKills = 0;
                    Play(110, -50, 0.9f, 0.25f);
                    FxLock(core.x, core.y); FxBad("IP LOST!");
                }
            }

            }

        } else if (state == OUTRO) {
            if (OutroFinished(t)) state = DONE;

        } else if (state == DONE) {
            const float tune[4] = { 523, 659, 784, 1046 };

            if (notes < 4 && t > notes * 0.12f) {
                PlayAt(bps > 2000 ? tune[notes] : 300 - notes * 50,
                       0, 0, 0.11f, -0.8f + 0.5333f * notes);
                notes++;
            }

            if (t > 0.6f) {
                voicePan = fmodf(t * 0.25f, 1.0f) * 1.6f - 0.8f;
                noise = 0.9f;
                vol = 0.05f;
                freq = 1200;
            }

            // the verdict lands
            if (t >= DONE_REVEAL && t - dt < DONE_REVEAL) {
                if (bps >= DONE_MAX_BPS) {
                    FxBurst(160, 143, 48, 170);
                    FxShake(3);
                    Play(1046, 900, 0, 0.2f);
                } else {
                    FxShake(5);
                    Play(220, -300, 0.2f, 0.3f);
                }
            }
        }

        // State change reset
        if (state != was) {
            t = 0;
            transT = 0;
            FxStage();
            RideReset();
            DialReset();
            Play(100, 0, 1.0f, 0.1f);
            k = 0;
            shown = -1;
            prev = m;
            clean = 0;

            for (int i = 0; i < 4; i++)
                seq[i] = GetRandomValue(0, 1);

            for (int j = 0; j < GH; j++)
                for (int i = 0; i < GW; i++)
                    dirty[j][i] = true;

            if (state == RING)
                fallback = false;

            if (state == RING) {
                answerLock = 0.2f;
                zoneY = toneY = toneGoal = 130;
                zoneV = jumpT = 0;
            }

            echoHP = 100;
            scrubHold = 0;
            if (state == SCRUB) ScrubPick();
            barCount = 0;
            judgeT = 0;
            swapT = 0;

            for (int i = 0; i < 4; i++)
                octVal[i] = GetRandomValue(1, 254);

            octVal[0] = 200;
            octUnlocked = 0;
            dryKills = 0;
            spawnTimer = 0.2f;
            for (int i = 0; i < MAX_SPIDERS; i++) spiders[i].active = false;

            for (int i = 0; i < 6; i++)
                brushTrail[i] = m;

            trailHead = 0;

            // the clock stops when the game is beaten, not after the gif
            if (was == AUTH)
                runTime = (float)(GetTime() - runStart);

            if (state == DONE) {
                notes = 0;
                FxWin(160, 120);
                downloadFile = FILE_LIST[GetRandomValue(0, FILE_LIST_COUNT - 1)];
            }

            if (state != DONE)
                Play(300, 3000, 0.1f, 0.25f);
        }

        // Drawing
        BeginTextureMode(rt);
        ClearBackground(C0);

        if (state == WARNING) {
            WarningDraw(t);

        } else if (state == INTRO) {
            IntroDraw();

        } else if (state == TITLE) {
            if (hasMenuBackground) {
                DrawTexturePro(menuBackground,
                    (Rectangle){ 0, 0, (float)menuBackground.width, (float)menuBackground.height },
                    (Rectangle){ 0, 0, W, H },
                    (Vector2){ 0, 0 }, 0, WHITE);
            }

            MenuDraw(t);

            const char *title = "HANDSHAKE HERO";
            const char *prompt = "CLICK TO CONNECT";

            FxWaveText(title, 82, 20, t);
            if ((int)(t * 2) % 2 == 0)
            DrawText(prompt, (W - MeasureText(prompt, 10)) / 2, 155, 10, C1);

            // Credits button
            Rectangle b = CREDITS_BTN;
            const char *label = "CREDITS";
            int lx = (int)(b.x + (b.width - MeasureText(label, 10)) / 2);
            if (overCredits) {
                DrawRectangleRec(b, C1);
                DrawText(label, lx, (int)b.y + 3, 10, C0);
            } else {
                DrawRectangleRec(b, C0);
                DrawRectangleLinesEx(b, 1, C1);
                DrawText(label, lx, (int)b.y + 3, 10, C1);
            }

        } else if (state == CREDITS) {
            DrawCenteredText("CREDITS", 12, 20, C1);
            DrawLine(100, 36, 220, 36, C1);

            const char *n1 = "Nixietab", *n2 = "Wabaano";
            DrawText(n1, W / 4 - MeasureText(n1, 20) / 2, 50, 20, C1);
            DrawText(n2, 3 * W / 4 - MeasureText(n2, 20) / 2, 50, 20, C1);

            DrawCenteredText("And thanks to all the people who helped", 88, 10, C1);
            DrawCenteredText("testing and with recommendations!!", 100, 10, C1);

            DrawCenteredText("Released under GPL 2.0", 124, 10, C1);
            DrawCenteredText("Made with love in Argentina", 136, 10, C1);

            if ((int)(t * 2) % 2 == 0)
                DrawCenteredText("CLICK TO GO BACK", 164, 10, C1);

            int fx = (W - FLAG_W) / 2, fy = H - FLAG_H - 8;
            if (flag.id) {
                DrawTexturePro(flag,
                    (Rectangle){ 0, 0, (float)flag.width, (float)flag.height },
                    (Rectangle){ (float)fx, (float)fy, FLAG_W, FLAG_H },
                    (Vector2){ 0, 0 }, 0, WHITE);
            } else {
                // Placeholder until assets
                DrawRectangle(fx, fy, FLAG_W, FLAG_H / 3, C1);
                DrawRectangle(fx, fy + 2 * FLAG_H / 3, FLAG_W, FLAG_H / 3, C1);
                DrawRectangleLines(fx, fy, FLAG_W, FLAG_H, C1);
                DrawCircleLines(fx + FLAG_W / 2, fy + FLAG_H / 2, 4, C1);
            }

        } else if (state == DIAL) {
            DialBackground();
            DialLine();
            DialCard();
            DialRing(160, 130, 69);

            for (int i = 0; i < 10; i++) {
                float ha = (-10 - 27.0f * i + rot) * DEG2RAD;
                int x = 160 + (int)(52 * cosf(ha));
                int yy = 130 + (int)(52 * sinf(ha));

                if (digit < 4 && i == num[digit])
                    DrawCircle(x, yy, 10, C1);
                else
                    DrawCircleLines(x, yy, 10, C1);

                DrawText(TextFormat("%d", (i + 1) % 10), x - 2, yy - 4, 10,
                         digit < 4 && i == num[digit] ? C0 : C1);
            }

            // Finger stop sits under the spot where the wound hole comes to rest,
            // so the hole drops into the dip of the needle, kept level
            float a = DIAL_REST_ANG * DEG2RAD;

            if (hasNeedle) {
                int hx = 160 + (int)(52 * cosf(a));      // same rounding as the holes
                int hy = 130 + (int)(52 * sinf(a));
                DrawTexture(needle, hx + NEEDLE_DX, hy + NEEDLE_DY, WHITE);
            } else {
                float spread = 7.0f * DEG2RAD;
                a += 14.0f * DEG2RAD;                    // just past the resting hole
                Vector2 p1 = { 160 + 46 * cosf(a), 130 + 46 * sinf(a) };
                Vector2 p2 = { 160 + 68 * cosf(a + spread), 130 + 68 * sinf(a + spread) };
                Vector2 p3 = { 160 + 68 * cosf(a - spread), 130 + 68 * sinf(a - spread) };
                DrawTriangle(p1, p2, p3, C1);
            }

            for (int i = 0; i < 4; i++)
                FxDigit(i < digit ? TextFormat("%d", (num[i] + 1) % 10) : "_",
                        250 + i * 14, 20, i == digit - 1);

            DrawCenteredText("SPIN!", 8, 20, C1);

        } else if (state == RING) {
            const float ringOn = 1.8f, ringOff = 1.2f;
            const float ringCycle = ringOn + ringOff;
            const float ringEnd = 2 * ringCycle;
            const float answerDur = 12.0f;

            DrawCenteredText("RING...", 6, 20, C1);
            if (t >= 6.0f) DrawCenteredText("Catch That Tune!", 32, 10, C1);

            if (t < ringEnd) {
                bool ringing = fmodf(t, ringCycle) < ringOn;
                int cx = 160, cy = 130;

                if (ringing)
                    cx += ((int)(t * 30) % 2) ? 3 : -3;

                if (hasTelefono)
                    DrawTexture(telefono, cx - telefono.width / 2,
                                cy - telefono.height / 2, WHITE);

                if (ringing) {
                    for (int w = 1; w <= 3; w++) {
                        float rad = 40 + w * 14 + fmodf(t * 40, 14);
                        DrawCircleLines(cx, cy, (int)rad, C1);
                    }
                    DrawCenteredText("RINGBACK", 205, 10, C1);
                } else {
                    DrawCenteredText(". . .", 205, 10, C1);
                }

            } else if (t < ringEnd + answerDur) {
                FxCatch(toneY, zoneY, answerLock, (ringEnd + answerDur - t) / answerDur, t);
            }

        } else if (state == REPEAT) {
            bool listen = t < 2.3f;
            DrawCenteredText(listen ? "LISTEN..." : "REPEAT!", 6, 20, C1);
            for (int i = 0; i < 4; i++) {
                if (!listen && i < k) DrawRectangle(128 + i * 18, 214, 10, 10, C1);
                else DrawRectangleLines(128 + i * 18, 214, 10, 10, C1);
            }

            for (int side = 0; side < 2; side++) {
                int x = 40 + side * 140;
                bool lit = listen
                    ? (shown >= 0 && seq[shown] == side && fmodf(t - 0.5f, 0.45f) < 0.25f)
                    : (IsMouseButtonDown(0) && (m.x > W / 2) == side);

                if (lit)
                    DrawRectangle(x, 70, 100, 130, C1);
                else
                    DrawRectangleLines(x, 70, 100, 130, C1);

                DrawText(side ? "HIGH" : "LOW",
                    x + (100 - MeasureText(side ? "HIGH" : "LOW", 10)) / 2,
                    130, 10, lit ? C0 : C1);
            }

        } else if (state == ECHO) {
            EchoGui(barX, barRes, barCount, gateX, echoHP, judge, judgeT, t);

        } else if (state == FLIP) {
            float prevA = 0, prevB = 0;
            float swap = swapT > 0 ? 1 - swapT / WAVE_SWAP : 1;   // 0..1
            float amp = swapT > 0 ? fabsf(1 - 2 * swap) : 1;
            amp *= amp * (3 - 2 * amp);
            bool leaving = swapT > 0 && swap < 0.5f;

            for (int x = 0; x < W; x++) {
                float u = (float)x / W - 0.5f;
                float a = 120 + 40 * amp * sinf(2 * PI * (leaving ? oldCycles : syncCycles) * u
                                                + (leaving ? oldPhase : syncPhase) - t * 6);
                float b = 120 + 40 * amp * sinf(2 * PI * (leaving ? oldCycles : myCycles) * u
                                                + (leaving ? oldPhase : myPhase) - t * 6);

                if (x == 0) {
                    prevA = a;
                    prevB = b;
                }

                int top = (int)fminf(a, prevA) - 8;
                int bottom = (int)fmaxf(a, prevA) + 8;
                DrawRectangle(x, top, 1, bottom - top, C1);

                int y0 = (int)fminf(b, prevB) - 2;
                int y1 = (int)fmaxf(b, prevB) + 2;

                for (int yy = y0; yy < y1; yy++)
                    DrawPixel(x, yy, (yy >= top && yy < bottom) ? C0 : C1);

                prevA = a;
                prevB = b;
            }

            if (swapT > 0) {
                int px = (int)(W * swap);
                DrawRectangle(px - 12, 118, 24, 5, C1);
                DrawRectangle(px - 3, 110, 6, 21, C1);
            }

            SyncGui(k, syncHold, syncOn, t);

        } else if (state == SCRUB) {
            int phase = (int)(t * 6);
            bool done = scrubHold > 0;

            ScrubBackground();

            for (int j = SCRUB_Y0; j < SCRUB_Y1; j++) {
                for (int i = SCRUB_X0; i < SCRUB_X1; i++) {
                    if (!dirty[j][i]) continue;
                    int n = (i * 7 + j * 11 + phase) % 5;
                    DrawRectangle(i * 4, j * 4, 4, 4, n ? C1 : C0);
                }
            }

            for (int e = 1; e < 5 && !done; e++) {
                int age = (trailHead - e + 6) % 6;
                int rad = 14 - age * 2;
                if (rad < 3) continue;

                for (int a = 0; a < 360; a += 45) {
                    float angle = a * DEG2RAD;
                    int px = (int)(brushTrail[e].x + rad * cosf(angle));
                    int py = (int)(brushTrail[e].y + rad * sinf(angle));
                    DrawRectangle(px - 1, py - 1, 3, 3, C0);
                    DrawPixel(px, py, C1);
                }
            }

            ScrubGui(done ? 1 : fminf(clean / GOAL, 1), t, done);
            if (!done) ScrubCursor(m, t);

        } else if (state == WAVE) {
            RideDraw(bps, y, wasOn, t, t / (LENGTH + 1.5f), LENGTH);

        } else if (state == AUTH) {
            const Vector2 core = { 160, 128 };

            if (octUnlocked >= 4) FxLinks(4, core);
            DrawCircle((int)core.x, (int)core.y, 2, C1);
            for (int q = 0; q < 4; q++)
                DrawRectangle((int)(core.x + 7 * cosf(t * 4 + q * PI / 2)) - 1,
                              (int)(core.y + 7 * sinf(t * 4 + q * PI / 2)) - 1, 2, 2, C1);

            for (int i = 0; i < MAX_SPIDERS; i++) {
                if (spiders[i].active)
                    DrawQuadSpider(&spiders[i], spider);
            }

            DrawCircleLines((int)m.x, (int)m.y, 10, C1);

            FxZap();

            DrawRectangle(0, 0, W, 34, C0);
            DrawLine(0, 34, W, 34, C1);
            const char *goal = "DEFEND THE CONNECTION, GET THE IP";
            DrawText(goal, 84 + (W - 84 - MeasureText(goal, 10)) / 2, 4, 10, C1);

            for (int i = 0; i < 4; i++) {
                int sx = 72 + i * 44;
                const char *slot = (i < octUnlocked) ? TextFormat("%d", octVal[i]) : "___";
                bool got = i < octUnlocked;
                bool show = got && (octUnlocked < 4 || (int)(t * 10) % 2);
                if (show) DrawRectangle(sx, 17, 36, 14, C1);
                DrawText(slot, sx + (36 - MeasureText(slot, 10)) / 2, 19, 10, show ? C0 : C1);
                if (i < 3)
                    DrawText(".", sx + 38, 19, 10, C1);
            }

        } else if (state == OUTRO) {
            OutroDraw(t);

        } else if (state == DONE) {
            if (downloadFile == NULL)
                downloadFile = FILE_LIST[0];

            DoneGui(downloadFile, bps, fallback, t, runTime, modem);
        }

        if (state == RING) {
            FxShutter(t / 0.5f);
        }

        if (transT < TRANS_DUR && (state != RING || t >= 6.0f))
            DrawTransition(transT / TRANS_DUR);

        FxDraw(state >= OUTRO ? 0 : (int)state);   // no pips from the outro on
        EndTextureMode();

        BeginDrawing();
        ClearBackground(C0);

        DrawTexturePro(rt.texture,
            (Rectangle){ 0, 0, W, -H },
            FxShakeRect(dst, scale),
            (Vector2){ 0, 0 }, 0, WHITE);
        FxTear(rt.texture, dst, scale);

        EndDrawing();
    }

    ScrubUnload();
    if (hasNeedle) UnloadTexture(needle);
    if (hasMenuBackground) UnloadTexture(menuBackground);
    if (hasTelefono) UnloadTexture(telefono);
    if (hasModem) UnloadTexture(modem);
    if (spider.id) UnloadTexture(spider);
    if (flag.id) UnloadTexture(flag);

    DoneUnload();
    IntroUnload();
    WarningUnload();
    DialUnload();

    UnloadRenderTexture(rt);
    UnloadAudioStream(stream);
    CloseAudioDevice();
    CloseWindow();

    return 0;
}