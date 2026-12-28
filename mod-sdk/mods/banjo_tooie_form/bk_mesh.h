#ifndef BK_MESH_H
#define BK_MESH_H

#include <stdint.h>

#include "bk_model.h"

#define BK_SELECTOR_COUNT 64
#define BK_MATERIAL_MAX 64
#define BK_NO_TEXTURE (-1)

typedef struct BkVertex {
    float position[3];
    // In texels of the triangle's texture.
    float uv[2];
    uint8_t color[4];
} BkVertex;

typedef struct BkMaterial {
    int16_t texture;
    // G_TX_WRAP / G_TX_MIRROR / G_TX_CLAMP bits and masks of the render tile.
    uint8_t clampS;
    uint8_t clampT;
    uint8_t maskS;
    uint8_t maskT;
} BkMaterial;

typedef struct BkTriangle {
    BkVertex corners[3];
    uint8_t material;
} BkTriangle;

typedef struct BkMesh {
    BkTriangle* triangles;
    uint32_t triangleCount;
    uint32_t capacity;
    BkMaterial materials[BK_MATERIAL_MAX];
    uint32_t materialCount;
} BkMesh;

// One bit per bone index of a model.
typedef struct BkBoneSet {
    uint32_t words[BK_BONE_MAX / 32];
} BkBoneSet;

typedef struct BkPosedModel {
    const BkModel* model;
    const BkMatrix* bones;
    // Picks the geo selector branches (eyes, instruments...); 0 hides a selector's branches.
    const int16_t* selectors;
    // Only the triangles the geo draws under these bones; NULL keeps them all.
    const BkBoneSet* keptBones;
} BkPosedModel;

void BkMesh_Build(BkMesh* mesh, const BkPosedModel* posed);
void BkMesh_Free(BkMesh* mesh);

static inline void BkBoneSet_Add(BkBoneSet* set, int32_t boneIndex) {
    set->words[boneIndex / 32] |= 1u << (boneIndex % 32);
}

static inline bool BkBoneSet_Has(const BkBoneSet* set, int32_t boneIndex) {
    return boneIndex >= 0 && boneIndex < BK_BONE_MAX && (set->words[boneIndex / 32] & (1u << (boneIndex % 32)));
}

#endif
