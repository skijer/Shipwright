// Live 3D portraits of Banjo's forms: libbt poses each model from the player's ROMs, the GPU renders it into a
// framebuffer of its own (as the pause screen renders Link) and the page draws that as a texture. No image ships.
#ifndef TOOIE_PORTRAITS_H
#define TOOIE_PORTRAITS_H

#include "tooie_host.h"

typedef enum TooieLook {
    TOOIE_LOOK_PAIR,
    TOOIE_LOOK_PAIR_DRAGON,
    TOOIE_LOOK_BANJO,
    TOOIE_LOOK_KAZOOIE,
    TOOIE_LOOK_DRAGON_KAZOOIE,
    TOOIE_LOOK_MUMBO,
    TOOIE_LOOK_GOLDEN_GOLIATH,
    TOOIE_LOOK_STONY,
    TOOIE_LOOK_DETONATOR,
    TOOIE_LOOK_MONEY_VAN,
    TOOIE_LOOK_SNOWBALL,
    TOOIE_LOOK_BEE,
    TOOIE_LOOK_WASHING_MACHINE,
    TOOIE_LOOK_SUBMARINE,
    TOOIE_LOOK_DADDY_TREX,
    TOOIE_LOOK_BK_TERMITE,
    TOOIE_LOOK_BK_PUMPKIN,
    TOOIE_LOOK_BK_WALRUS,
    TOOIE_LOOK_BK_CROCODILE,
    TOOIE_LOOK_COUNT,
} TooieLook;

// The model's colours times tint, on an opaque background.
typedef struct TooiePortraitDraw {
    TooieLook look;
    int16_t left;
    int16_t top;
    int16_t width;
    int16_t height;
    Color_RGB8 background;
    Color_RGB8 tint;
} TooiePortraitDraw;

// Every draw of a frame goes between these two: the renders land on the frame's work list, ahead of the page.
// Each draw owns a framebuffer by its place in the frame's order, sized by its first draw: the layout is fixed.
void TooiePortraits_BeginFrame(PlayState* play);
void TooiePortraits_EndFrame(PlayState* play);
// The look standing still in its cell, or turning through its idle in the preview. False when its model cannot be
// read (no Banjo-Kazooie ROM): the caller marks the cell instead.
bool TooiePortraits_DrawStill(PlayState* play, Gfx** overlay, const TooiePortraitDraw* draw);
bool TooiePortraits_DrawPreview(PlayState* play, Gfx** overlay, const TooiePortraitDraw* draw);

#define TOOIE_ICON_MAX_PARTS 2
#define TOOIE_ICON_RENDER_SIZE 128
// Framebuffers keep an opaque alpha, so icons render on this key colour (magenta), read back as RGBA5551.
#define TOOIE_ICON_KEY_RGBA5551 0xF83F

// A mesh in an icon's scene, scaled about the model's origin.
typedef struct TooieIconPart {
    const BtMesh* mesh;
    float scale;
} TooieIconPart;

// bandLow and bandHigh pick the share of the scene's height the icon frames (0 its bottom, 1 its top).
typedef struct TooieIconScene {
    TooieIconPart parts[TOOIE_ICON_MAX_PARTS];
    uint32_t partCount;
    float bandLow;
    float bandHigh;
    float yawDegrees;
    // How far above the model the icon looks down from, on top of the portraits' own slight tilt.
    float pitchDegrees;
} TooieIconScene;

// HUD icons render between this and TooiePortraits_EndFrame, in slots of their own. A frame never holds both.
void TooiePortraits_BeginIconFrame(PlayState* play);
// Renders the scene on the key colour into the frame's next icon slot; once the GPU has drawn the frame it copies the
// render into readback (TOOIE_ICON_RENDER_SIZE squared RGBA5551 texels, rows top down).
bool TooiePortraits_RenderIcon(PlayState* play, const TooieIconScene* scene, uint16_t* readback);

#endif
