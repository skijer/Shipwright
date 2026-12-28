// The save editor's pictures: ROM sprites, painted icons and Banjo caught in a move, drawn with ModUI.
#ifndef TOOIE_EDITOR_ICONS_H
#define TOOIE_EDITOR_ICONS_H

#include "tooie_unlocks.h"

typedef struct TooieEditorSpot {
    float left;
    float top;
    float size;
    // 0 draws nothing, 1 as it is.
    float alpha;
} TooieEditorSpot;

// 32x32 RGBA texels, or NULL while a picture is being painted or its ROM is missing.
const uint8_t* TooieEditorIcons_FindSprite(int32_t spriteId);
const uint8_t* TooieEditorIcons_FindForm(TooieUnlockForm form);
const uint8_t* TooieEditorIcons_FindShoe(TooieUnlockShoe shoe);
const uint8_t* TooieEditorIcons_FindMove(TooieUnlockMove move);
void TooieEditorIcons_Draw(const uint8_t* icon, const TooieEditorSpot* spot);

#endif
