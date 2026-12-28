// Banjo Story Mode's items: which move each OoT item unlocks and how it looks. The move keeps its own controls.
#ifndef TOOIE_STORY_ITEMS_H
#define TOOIE_STORY_ITEMS_H

#include "tooie_host.h"
#include "tooie_moves.h"

typedef struct TooieStoryLook {
    // Resource name of the move's name and, for icons rendered from models, of its icon; it is also its message key.
    const char* key;
    // The Banjo-Tooie sprite of the icon, or 0 when move's model icon stands for it.
    int32_t sprite;
    TooieMove move;
    // The get-item model, 0 for the icon itself.
    int32_t model;
    float modelScale;
    const char* text;
    // The game's own get-item drawing and textbox it replaces.
    int16_t drawIds[2];
    uint16_t textIds[2];
    uint8_t items[2];
} TooieStoryLook;

// The game is in Story Mode and Banjo stands in for Link: his items show as the moves they unlock.
bool TooieStoryItems_AreShown(void);
void TooieStoryItems_Register(const SOHModApi* api);
uint32_t TooieStoryItems_CountLooks(void);
const TooieStoryLook* TooieStoryItems_GetLook(uint32_t index);

#endif
