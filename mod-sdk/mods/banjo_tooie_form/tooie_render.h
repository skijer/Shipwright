#ifndef TOOIE_RENDER_H
#define TOOIE_RENDER_H

#include "tooie_host.h"

// Draws libbt's skinned mesh at `position` (game units) placed by its transform, lit like the room.
// facingYaw turns the model only when the mesh carries no transform; backpackColor paints Banjo's backpack, or NULL.
void TooieRender_DrawMesh(PlayState* play, const BtMesh* mesh, Vec3f position, float facingYaw,
                          const Color_RGB8* backpackColor);
// A skinned mesh placed by its own transform, seen from a view inside it: only the triangles facing the view and
// clear of it are drawn.
void TooieRender_DrawMeshAroundView(PlayState* play, const BtMesh* mesh, Vec3f position, Vec3f view);
// Draws an effect or prop mesh placed by transform (its matrix, no pivot), every triangle faded by alpha.
void TooieRender_DrawFadedMesh(PlayState* play, const BtMesh* mesh, Vec3f position, const BtModelTransform* transform,
                               float alpha);

// Where a mesh goes in a list of its own: model maps Banjo-Tooie units to the view, tint multiplies its colours.
typedef struct TooieListPlacement {
    MtxF model;
    uint8_t tint[3];
} TooieListPlacement;

// Opaque triangles first. Assumes the list already holds the projection: portraits rendered off the world's lists.
void TooieRender_DrawMeshInList(PlayState* play, Gfx** displayList, const BtMesh* mesh,
                                const TooieListPlacement* placement);

// The model matrix that places a mesh by transform at position (game units); vertices count unitsPerVertex
// Banjo-Tooie units each.
void TooieRender_MakeModelMatrix(Vec3f position, const BtModelTransform* transform, float unitsPerVertex, MtxF* matrix);
// The room's light (and a player light) at position, times the transform's tint.
void TooieRender_ComputeTint(PlayState* play, Vec3f position, const BtModelTransform* transform, uint8_t* outTint);
// A transform that only turns the model to face facingYaw (heading 0 faces +z, 90 faces +x).
void TooieRender_MakeFacingTransform(float facingYaw, BtModelTransform* transform);

#endif
