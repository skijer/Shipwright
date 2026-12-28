#ifndef BK_RENDER_H
#define BK_RENDER_H

#include "bk_mesh.h"
#include "tooie_host.h"

// Vertices keep this many steps per Banjo-Kazooie unit; whole units would bend the seams.
#define BK_RENDER_PRECISION 4.0f

typedef struct BkRenderPlacement {
    // Model space (vertices times BK_RENDER_PRECISION) to the world.
    const MtxF* matrix;
    // The room's light, multiplied into the model's vertex colours.
    const uint8_t* tint;
} BkRenderPlacement;

// Draws a Banjo-Kazooie mesh opaque, with its model's own textures, as the game draws its actors.
void BkRender_DrawMesh(PlayState* play, const BkMesh* mesh, const BkModel* model, const BkRenderPlacement* placement);

#endif
