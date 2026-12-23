#ifndef MARIO_HUD_H
#define MARIO_HUD_H

#include <stdint.h>

#include "mario_host.h"
#include "mario_icons.h"

typedef struct MarioBox {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
} MarioBox;

typedef struct MarioLabel {
    const char* text;
    float left;
    float top;
    float scale;
    Color_RGBA8 color;
} MarioLabel;

// Flat drawing over the game's 320 by 240 screen. The list is the mod's own: the game's overlay has no room for text.
// Begin and End pair up; NULL when this frame's lists are full.
Gfx* MarioHud_Begin(PlayState* play);
void MarioHud_End(PlayState* play, Gfx* gfx);
void MarioHud_Fill(Gfx** gfx, MarioBox box, Color_RGBA8 color);
void MarioHud_Frame(Gfx** gfx, MarioBox box, Color_RGBA8 color);
// A `size` square RGBA32 texture stretched over `box`; nothing for NULL.
void MarioHud_Picture(Gfx** gfx, const void* texture, int32_t size, MarioBox box, Color_RGBA8 color);
// The same with a MARIO_ICON_SIZE one.
void MarioHud_Icon(Gfx** gfx, const void* texture, MarioBox box, Color_RGBA8 color);
void MarioHud_DPad(Gfx** gfx, MarioBox box, uint8_t alpha);
void MarioHud_Text(Gfx** gfx, const MarioLabel* label);
float MarioHud_GetTextWidth(const char* text, float scale);

#endif
