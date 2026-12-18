//health warning
#ifndef WARNING_H
#define WARNING_H

#include "raylib.h"
#include "palette.h"
#include "assets.h"

#define WARNING_ICON "assets/warning.png"
#define WARNING_WAIT 0.5f

static Texture2D warningIcon;

static void WarningLoad(Texture2D (*load)(const char *)) {
    if (AssetExists(WARNING_ICON)) warningIcon = load(WARNING_ICON);
}

static void WarningUnload(void) {
    if (warningIcon.id) UnloadTexture(warningIcon);
}

static void WarningCenter(const char *text, int y, int size) {
    DrawText(text, 160 - MeasureText(text, size) / 2, y, size, C1);
}

static void WarningDraw(float t) {
    int x = 149, y = 24;

    if (warningIcon.id) {
        DrawTexture(warningIcon, x, y, WHITE);
    } else {
        for (int r = 0; r < 19; r++) {
            int in = r * 10 / 18;
            DrawRectangle(x + 10 - in, y + r, 2, 1, C1);
            DrawRectangle(x + 10 + in, y + r, 2, 1, C1);
        }
        DrawRectangle(x, y + 17, 22, 2, C1);
        DrawRectangle(x + 10, y + 6, 2, 7, C1);
        DrawRectangle(x + 10, y + 14, 2, 2, C1);
    }

    WarningCenter("HEALTH WARNING", 52, 20);

    WarningCenter("THIS GAME HAS FLASHING IMAGES AND", 88, 10);
    WarningCenter("IS NOT SUITABLE FOR PEOPLE WITH", 101, 10);
    WarningCenter("PHOTOSENSITIVE EPILEPSY.", 114, 10);

    WarningCenter("IF YOU FEEL DIZZY, OR NOTICE TWITCHING", 140, 10);
    WarningCenter("OR CHANGES IN YOUR VISION, STOP", 153, 10);
    WarningCenter("PLAYING AND SEE A DOCTOR.", 166, 10);

    if (t > WARNING_WAIT) WarningCenter("CLICK TO CONTINUE", 204, 10);
}

#endif