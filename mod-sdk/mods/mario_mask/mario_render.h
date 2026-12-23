#ifndef MARIO_RENDER_H
#define MARIO_RENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"
#include "mario_mesh.h"

struct SM64MarioGeometryBuffers;

typedef struct MarioSuit {
    Color_RGB8 cap;
    Color_RGB8 shirt;
    Color_RGB8 overalls;
} MarioSuit;

// Beside SM64's flags, on a bit it leaves unused: the metal cap's look in gold.
#define MARIO_LOOK_GOLD 0x08000000u
#define MARIO_GOLD_TEXTURE_WIDTH 64
#define MARIO_GOLD_TEXTURE_HEIGHT 32

// Keeps the atlas libsm64 decoded from the ROM; it must outlive every draw.
void MarioRender_SetTextureAtlas(const uint8_t* atlas);
// Draws the triangles of Mario's last tick moved by `offset` (game units). `marioFlags` picks the cap looks;
// `suit` recolours his clothes, NULL keeps them.
void MarioRender_DrawMesh(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, Vec3f offset,
                          uint32_t marioFlags, const MarioSuit* suit);
// Draws them with the point `root` (libsm64 units) of the mesh at `position` (game units), lit by the room as an
// actor standing there: anchoring a live Mario at his own position lets frame interpolation move him smoothly.
void MarioRender_DrawMeshAt(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, const float* root,
                            Vec3f position, uint32_t marioFlags, const MarioSuit* suit);
// The room's light on a prop at `position` whose shade is already baked under SM64's light, blended by Ship Shading.
void MarioRender_GetPropTint(PlayState* play, Vec3f position, uint8_t* outTint);
// A mesh of ours at the current matrix, lit by the room corner by corner as Mario is.
void MarioRender_DrawLitMesh(PlayState* play, const MarioMesh* mesh, uint8_t alpha);
// A mesh of ours at the current matrix in SM64's metal, gilded; plain gold paint while the ROM is not read.
void MarioRender_DrawGoldMesh(PlayState* play, MarioMesh* mesh, const uint8_t* tint);
// That metal for the icon painter, big-endian RGBA16; NULL while the ROM is not read.
const uint8_t* MarioRender_GetGoldTexture(void);
// The same triangles at the current matrix, `scale` per game unit: a get-item model.
void MarioRender_DrawMeshHere(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, uint32_t marioFlags,
                              float scale);

#endif
