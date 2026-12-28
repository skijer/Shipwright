#ifndef TOOIE_HUD_H
#define TOOIE_HUD_H

#include "tooie_host.h"

// While Banjo is out, libbt's port of Banjo-Tooie's HUD replaces Link's; textboxes and the pause menu stay.
void TooieHud_Register(const SOHModApi* api);
// How far down OoT's screen the honeycomb meter reaches between left and right this frame; 0 while it is away.
float TooieHud_FindMeterBottom(float left, float right);
uint32_t TooieHud_CountDraws(void);
// The frame's HUD as libbt laid it out, in Banjo-Tooie's 304x228 screen.
uint32_t TooieHud_ReadDraws(BtHudDraw* outDraws, uint32_t capacity);
// Test probes photograph the same frame without the HUD to check the drawn HUD against libbt's draws.
void TooieHud_SetHiddenForProbe(bool isHidden);

// One whole sprite, glyph or model texture at a place on OoT's 320x240 screen, tinted by color.
typedef struct TooieScreenImage {
    BtHudImageKind imageKind;
    int32_t assetId;
    uint32_t index;
    float left;
    float top;
    float width;
    float height;
    uint8_t color[4];
} TooieScreenImage;

// Assumes an overlay setup (Gfx_SetupDL_39Overlay) is already in the list. False when the image is not in the ROM.
bool TooieHud_DrawScreenImage(Gfx** gfx, const TooieScreenImage* image);

#endif
