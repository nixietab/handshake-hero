//ECHO screen scope, gate, echoes and noise meter
#ifndef ECHO_H
#define ECHO_H

#include "raylib.h"
#include "palette.h"
#include <math.h>

#define ECHO_Y       130
#define ECHO_HIT     18      // half width of the gate
#define ECHO_PERFECT 6
#define ECHO_EDGE    290     // echoes show up from here

static float echoResAt[4];
static float echoGhost = 100;       // trails behind the noise meter

static void EchoWave(float x, float size, int sign, bool dotted) {
    static const Vector2 shape[5] = {
        { -10, 0 }, { -4, -22 }, { 2, 18 }, { 7, -8 }, { 10, 0 }
    };
    for (int q = 0; q < 4; q++) {
        if (dotted && q % 2) continue;
        Vector2 a = { x + shape[q].x, ECHO_Y + shape[q].y * sign * size };
        Vector2 b = { x + shape[q + 1].x, ECHO_Y + shape[q + 1].y * sign * size };
        DrawLineEx(a, b, 3, C1);
    }
}

static void EchoGate(int gx, bool armed, float kick) {
    int grow = (int)(kick * 4);
    int top = 96 - grow, bottom = 164 + grow;

    for (int side = -1; side <= 1; side += 2) {
        int x = gx + side * (ECHO_HIT + grow);
        int w = armed ? 4 : 2;                       // thickens when it's time
        DrawRectangle(side < 0 ? x - w + 1 : x - 1, top, w, bottom - top, C1);
        DrawRectangle(side < 0 ? x : x - 7, top, 8, 2, C1);
        DrawRectangle(side < 0 ? x : x - 7, bottom - 2, 8, 2, C1);

        // perfect zone
        for (int y = 102; y < 160; y += 6)
            DrawRectangle(gx + side * ECHO_PERFECT, y, 1, 2, C1);
    }

    // arrows pinch the middle
    for (int i = 0; i < 5; i++) {
        DrawRectangle(gx - 4 + i, 88 + i - grow, 9 - i * 2, 1, C1);
        DrawRectangle(gx - 4 + i, 172 - i + grow, 9 - i * 2, 1, C1);
    }
}

// draws the whole screen
static void EchoGui(const float *x, const int *res, int count, float gateX,
                    float hp, const char *judge, float judgeT, float t) {
    hp = hp > 0 ? hp : 0;
    if (hp > echoGhost || t < 0.05f) echoGhost = hp;
    echoGhost += (hp - echoGhost) * fminf(GetFrameTime() * 5, 1);

    bool armed = false;
    for (int i = 0; i < count; i++) {
        if (!res[i]) {
            echoResAt[i] = -1;
            if (x[i] <= ECHO_EDGE && fabsf(x[i] - gateX) < ECHO_HIT) armed = true;
        } else if (echoResAt[i] < 0) {
            echoResAt[i] = t;
        }
    }

    // scope frame and corner brackets
    DrawRectangleLines(6, 36, 308, 166, C1);
    for (int cx = 0; cx < 2; cx++) {
        for (int cy = 0; cy < 2; cy++) {
            int bx = cx ? 304 : 4, by = cy ? 192 : 34;
            DrawRectangle(bx, cy ? by + 9 : by, 12, 3, C1);
            DrawRectangle(cx ? bx + 9 : bx, by, 3, 12, C1);
        }
    }

    // title plate
    DrawRectangle(118, 5, 84, 24, C1);
    DrawText("ECHO!", 160 - MeasureText("ECHO!", 20) / 2, 7, 20, C0);
    for (int y = 9; y < 27; y += 4) {
        DrawRectangle(104, y, 10, 2, C1);
        DrawRectangle(206, y, 10, 2, C1);
    }

    // line status
    if (hp <= 0) DrawRectangle(8, 21, 6, 6, C1);
    else DrawRectangleLines(8, 21, 6, 6, C1);
    DrawText(hp <= 0 ? "CLEAR" : "ECHOING", 19, 19, 10, C1);

    // this wave hollow = coming, filled = cancelled, cross = missed
    for (int i = 0; i < count; i++) {
        int bx = 301 - (count - 1 - i) * 17;
        DrawRectangleLines(bx, 11, 13, 13, C1);
        if (res[i] == 1) DrawRectangle(bx + 3, 14, 7, 7, C1);
        if (res[i] == 2) {
            DrawLine(bx + 3, 14, bx + 9, 20, C1);
            DrawLine(bx + 9, 14, bx + 3, 20, C1);
        }
    }

    // both ends of the line
    for (int side = 0; side < 2; side++) {
        int bx = side ? 298 : 12;
        DrawRectangle(bx, 112, 10, 37, C1);
        for (int y = 117; y < 146; y += 5) DrawRectangle(bx + 2, y, 6, 2, C0);
    }

    // the line itself, noisier with more echo left
    int fuzz = (int)(hp / 20), prev = ECHO_Y;
    for (int px = 22; px < 298; px += 4) {
        int y = px + 4 < 298 ? ECHO_Y + GetRandomValue(-fuzz, fuzz) : ECHO_Y;
        DrawLine(px, prev, px + 4, y, C1);
        prev = y;
    }

    EchoGate((int)gateX, armed, fmaxf(judgeT - 0.35f, 0) / 0.15f);

    for (int i = 0; i < count; i++) {
        if (!res[i]) {
            if (x[i] > ECHO_EDGE) continue;
            EchoWave(x[i], 1, 1, false);
            // motion trail
            for (int d = 1; d <= 3; d++)
                if (x[i] + 10 + d * 6 < 296) DrawRectangle((int)x[i] + 10 + d * 6, ECHO_Y - 1, 3, 3, C1);
            continue;
        }
        float age = t - echoResAt[i];
        if (res[i] == 1 && age < 0.35f) {            // meets its opposite and flattens
            float size = 1 - age / 0.35f;
            EchoWave(x[i], size, 1, false);
            EchoWave(x[i], size, -1, false);
        } else if (res[i] == 2 && age < 0.3f) {      // slips away, broken
            float sx = x[i] - age * 160;
            if (sx > 32) EchoWave(sx, 1, 1, true);
        }
    }

    // verdict
    if (judgeT > 0) {
        int w = MeasureText(judge, 20);
        bool perfect = judge[0] == 'P';
        DrawRectangle(160 - w / 2 - 8, 178, w + 16, 22, perfect ? C1 : C0);
        DrawRectangleLines(160 - w / 2 - 8, 178, w + 16, 22, C1);
        DrawText(judge, 160 - w / 2, 179, 20, perfect ? C0 : C1);
    }

    const char *hint = "CLICK WHEN AN ECHO IS IN THE GATE";
    DrawText(hint, 160 - MeasureText(hint, 10) / 2, 44, 10, C1);

    // noise meter, the part just removed lingers dotted
    DrawText("NOISE", 8, 214, 10, C1);
    for (int i = 0; i < 32; i++) {
        int bx = 56 + i * 8;
        float at = i * 100.0f / 32;
        if (at < hp) DrawRectangle(bx, 214, 6, 10, C1);
        else if (at < echoGhost - 0.5f) DrawRectangleLines(bx, 214, 6, 10, C1);
        else DrawRectangle(bx, 222, 6, 2, C1);
    }
}

#endif