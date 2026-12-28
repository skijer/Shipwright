// HUD icons rendered from the player's ROMs: a posed model drawn once into a framebuffer and kept as a 32x32 texture.
#ifndef TOOIE_ICON_PAINT_H
#define TOOIE_ICON_PAINT_H

#include "tooie_portraits.h"

#define TOOIE_ICON_TEXELS 32
#define TOOIE_ICON_SLOTS 192

typedef struct TooieModelPart {
    BtModelPortrait pose;
    float scale;
} TooieModelPart;

typedef struct TooieModelIcon {
    TooieModelPart parts[TOOIE_ICON_MAX_PARTS];
    uint32_t partCount;
    float bandLow;
    float bandHigh;
    float yawDegrees;
    float pitchDegrees;
} TooieModelIcon;

// The icon's RGBA texels, or NULL until it has been painted: asking queues it. A slot always holds the same icon.
const uint8_t* TooieIconPaint_Find(uint32_t slot, const TooieModelIcon* icon);
// A ROM sprite that is already icon-sized, or NULL.
const void* TooieIconPaint_FindSprite(int32_t spriteId);
// Paints what was asked for this frame; registered after everything that asks.
void TooieIconPaint_Register(const SOHModApi* api);

#endif
