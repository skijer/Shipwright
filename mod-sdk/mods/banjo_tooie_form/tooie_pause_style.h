// Banjo-Tooie's menu look for the pause page, drawn from the ROM's own sprites: its dark textbox, a frame of its gold
// text fill, the button sprites of its prompts and the speakers' portraits. Screen coordinates are OoT's 320x240.
#ifndef TOOIE_PAUSE_STYLE_H
#define TOOIE_PAUSE_STYLE_H

#include "tooie_host.h"

#define TOOIE_SPRITE_A_BUTTON 0xB58
#define TOOIE_SPRITE_B_BUTTON 0xB59
#define TOOIE_SPRITE_C_UP 0xB5C
#define TOOIE_SPRITE_C_DOWN 0xB5D
#define TOOIE_SPRITE_JIGGY 0xBE6
#define TOOIE_SPRITE_BANJO_HEAD 0xB89
#define TOOIE_SPRITE_HUMBA_HEAD 0xBA4
#define TOOIE_SPRITE_MUMBO_HEAD 0xBD9

typedef struct TooieBox {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
} TooieBox;

void TooiePauseStyle_DrawFill(Gfx** gfx, TooieBox box, Color_RGBA8 color);
// A gold border of the given thickness inside box, outlined in black.
void TooiePauseStyle_DrawGoldFrame(Gfx** gfx, TooieBox box, int32_t thickness, uint8_t alpha);
// The game's textbox: black, in a gold frame; opaque, as the vanilla page lies beneath.
void TooiePauseStyle_DrawTextbox(Gfx** gfx, TooieBox box);
// Frame of a sprite, square, multiplied by color. False when the ROM has no such sprite.
bool TooiePauseStyle_DrawSprite(Gfx** gfx, int32_t spriteId, uint32_t frame, float left, float top, float size,
                                Color_RGBA8 color);
uint32_t TooiePauseStyle_CountFrames(int32_t spriteId);
// A button sprite and its label from left; returns the width taken.
float TooiePauseStyle_DrawPrompt(Gfx** gfx, int32_t buttonSprite, const char* label, float left, float top);
float TooiePauseStyle_MeasurePrompt(const char* label);

#endif
