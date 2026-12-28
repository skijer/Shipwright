#ifndef LIBBT_MODEL_H
#define LIBBT_MODEL_H

/* Banjo-Tooie model assets (magic 0xB) turned into posed triangle meshes and RGBA8 textures. */
#include "port.h"

/* D_8012C850: geo selector values the draw code sets before each model draw. */
#define MODEL_SELECTOR_COUNT 60

void func_800DF3E0(void);
void func_800DF744(s32 index, s32 value);

/* The multiplayer colour sets (func_80093070): paletteId's words tint the vertex colours of the next builds; 0 clears. */
void SetModelVertexPalette(int32_t paletteId);
/* pose may be NULL for the bind pose. */
bool BuildModelMesh(int32_t modelId, const BtPose* pose, BtMesh* outMesh);
/* Records the G_DL calls of the geo walk under the current selectors; returns how many were written. */
uint32_t BuildModelDrawCalls(int32_t modelId, BtDrawCall* outCalls, uint32_t capacity);
void FreeModelTextures(void);

/* Geo vector commands (0x0A) of the selected parts: vectorId and the point in model space. */
typedef void (*ModelVectorVisitor)(void* context, s32 vectorId, const float position[3]);
bool VisitModelVectors(int32_t modelId, const BtPose* pose, ModelVectorVisitor visit, void* context);

#endif
