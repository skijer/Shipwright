// Text in Banjo-Tooie's own font, glyph by glyph from the ROM, on screen coordinates (320x240). Titles fill the
// letters with one of the game's text sprites, as its menus paint theirs.
#ifndef TOOIE_TEXT_H
#define TOOIE_TEXT_H

#include "tooie_host.h"

#define TOOIE_TEXT_SCALE 0.5f
#define TOOIE_TEXT_FILL_NONE 0
#define TOOIE_TEXT_FILL_GOLD 0xC26
#define TOOIE_TEXT_FILL_BLUE 0xC28

typedef enum TooieTextAlign {
    TOOIE_TEXT_LEFT,
    TOOIE_TEXT_CENTER,
    TOOIE_TEXT_RIGHT,
} TooieTextAlign;

typedef struct TooieText {
    const char* text;
    // The edge or centre align names.
    float x;
    float top;
    // Wider text shrinks to fit; 0 for no limit.
    float maxWidth;
    TooieTextAlign align;
    Color_RGBA8 color;
    // 0 for TOOIE_TEXT_SCALE.
    float scale;
    int32_t fill;
    bool hasShadow;
} TooieText;

void TooieText_Draw(Gfx** gfx, const TooieText* text);
float TooieText_Measure(const char* text, float scale);
float TooieText_GetLineHeight(float scale);

#endif
