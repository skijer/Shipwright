#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "model.h"
#include "assets.h"
#include "texture.h"
#include "../bk/bk.h"

/*
 * Model assets (big-endian): 0x04 geo list, 0x08 u16 texture setup, 0x0A u16 geo type, 0x0C display
 * lists, 0x10 vertex setup, 0x18 skeleton, 0x38 per-vertex s8 normals, 0x46 u16 vertex count.
 * Display lists are F3DEX2 with segment 1 = vertices, 2 = texture data, 3 = render-mode table.
 */
#define MODEL_MAGIC 0xB
#define MODEL_HEADER_SIZE 0x50
#define HEADER_GEO 0x04
#define HEADER_TEXTURE_SETUP 0x08
#define HEADER_GEO_TYPE 0x0A
#define HEADER_GFX 0x0C
#define HEADER_VERTEX_SETUP 0x10
#define HEADER_BONE_VERTICES 0x28
#define HEADER_NORMALS 0x38
#define HEADER_VERTEX_COUNT 0x46
#define BONE_VERTICES_HEADER_SIZE 4
#define BONE_VERTEX_GROUP_HEADER_SIZE 6
#define BONE_VERTEX_POINT_SIZE 6
#define BONE_VERTEX_NEXT_POINT (-1)
#define VERTEX_SETUP_HEADER_SIZE 0x18
#define GFX_SETUP_HEADER_SIZE 8
#define TEXTURE_SETUP_HEADER_SIZE 8
#define TEXTURE_ENTRY_SIZE 8
#define VERTEX_SIZE 16
#define NORMAL_SIZE 4
#define GFX_COMMAND_SIZE 8

/*
 * Geo type 0x40 models skin through a matrix palette: func_800AE598 copies the bone matrices and
 * func_800DE498 points segment 5 at bone 0; the lists load them with G_MTX before each vertex load.
 */
#define GEO_TYPE_MATRIX_PALETTE 0x40
#define GEO_TYPE_RGBA16_MIP_MAPS 0x2
#define GEO_TYPE_CI8_MIP_MAPS 0x80
#define GEO_TYPE_CI4_MIP_MAPS 0x100

/* Geo command ids and layouts from the handler table D_8012306C (func_800DE2A4 dispatches). */
#define GEO_SORT 0x01
#define GEO_BONE 0x02
#define GEO_DRAW_DL 0x03
#define GEO_MULTI_SKIN 0x05
#define GEO_CALL 0x06
#define GEO_LOAD_DL_INDIRECT 0x07
#define GEO_VECTOR 0x0A
#define GEO_LOD 0x08
#define GEO_SELECTOR 0x0C
#define GEO_CULL_SPHERE 0x0E
#define GEO_LOAD_DL 0x11
#define GEO_JOINT_SKIN 0x16
#define GEO_SKIN 0x18
#define GEO_NESTING_LIMIT 64
/* The display list indices at 0x08 end where the per-matrix vertex counts start (0x14). */
#define SKIN_MAX_LISTS 6
#define LOD_VIEW_DISTANCE 1.0f

#define SEGMENT_VERTICES 1
#define SEGMENT_TEXTURES 2
#define SEGMENT_RENDER_MODES 3
#define SEGMENT_BONE_MATRICES 5
#define RENDER_MODE_ENTRY_SIZE 0x10
#define RENDER_MODE_ALPHA_TEST 1

#define G_VTX 0x01
#define G_TRI1 0x05
#define G_TRI2 0x06
#define G_QUAD 0x07
#define G_TEXTURE 0xD7
#define G_POPMTX 0xD8
#define G_MTX 0xDA
#define G_MTX_PUSH 0x1
#define G_MTX_LOAD 0x2
#define G_MTX_PROJECTION 0x4
#define G_GEOMETRYMODE 0xD9
#define G_DL 0xDE
#define G_ENDDL 0xDF
#define G_LOADBLOCK 0xF3
#define G_LOADTILE 0xF4
#define G_SETTILE 0xF5
#define G_SETTILESIZE 0xF2
#define G_LOADTLUT 0xF0
#define G_SETTIMG 0xFD
#define G_DL_BRANCH 1
#define MATRIX_BYTES 0x40

#define G_ZBUFFER 0x1
#define G_SHADE 0x4
#define G_CULL_FRONT 0x200
#define G_CULL_BACK 0x400
#define G_TEXTURE_GEN 0x40000
#define G_SHADING_SMOOTH 0x200000
#define DEFAULT_GEOMETRY_MODE (G_ZBUFFER | G_SHADE | G_CULL_BACK | G_SHADING_SMOOTH)

#define VERTEX_BUFFER_SIZE 64
#define TILE_COUNT 8
#define TMEM_LOAD_SLOTS 32
#define TLUT_TMEM 0x100
#define TLUT_TMEM_PER_PALETTE 16
#define TEXTURE_SCALE_ONE 65536.0f
#define MAX_CACHED_MODELS 512
#define MAX_MODEL_TEXTURES 128

typedef struct ModelLayout {
    const u8* data;
    size_t size;
    u32 geo;
    u32 gfx;
    u32 gfxCount;
    u32 vertices;
    u32 vertexCount;
    u32 normals;
    u32 textureData;
    u32 boneVertices;
} ModelLayout;

/* A vertex the bones place themselves, whatever matrix its display list draws under. */
typedef struct BoneVertex {
    bool isPlaced;
    float position[3];
} BoneVertex;

typedef struct TileState {
    u32 format;
    u32 size;
    u32 tmem;
    u32 palette;
    u32 clampMirrorS;
    u32 clampMirrorT;
    u32 shiftS;
    u32 shiftT;
    u32 upperLeftS;
    u32 upperLeftT;
    u32 lowerRightS;
    u32 lowerRightT;
} TileState;

typedef struct TmemLoad {
    u32 tmem;
    u32 address;
} TmemLoad;

typedef struct TextureKey {
    u32 imageAddress;
    u32 paletteAddress;
    TextureFormat format;
    u32 wrapFlags;
} TextureKey;

typedef struct ModelTexture {
    TextureKey key;
    uint8_t* rgba;
} ModelTexture;

typedef struct ModelTextures {
    int32_t modelId;
    bool isScanned;
    uint32_t count;
    ModelTexture textures[MAX_MODEL_TEXTURES];
} ModelTextures;

typedef struct BufferedVertex {
    float position[3];
    float normal[3];
    float color[4];
    float s;
    float t;
} BufferedVertex;

typedef struct RenderState {
    u32 geometryMode;
    bool isTextureOn;
    u32 renderTile;
    float scaleS;
    float scaleT;
    u32 imageAddress;
    u32 renderMode;
    TileState tiles[TILE_COUNT];
    TmemLoad loads[TMEM_LOAD_SLOTS];
    u32 loadCount;
} RenderState;

typedef struct MeshBuilder {
    const ModelLayout* model;
    const BtPose* pose;
    ModelTextures* textures;
    BtMesh* mesh;
    BtDrawCall* calls;
    uint32_t callCapacity;
    uint32_t callCount;
    RenderState state;
    BufferedVertex buffer[VERTEX_BUFFER_SIZE];
    s32 matrixStack[GEO_NESTING_LIMIT];
    s32 stackDepth;
    bool isMatrixPalette;
    s32 paletteStack[GEO_NESTING_LIMIT];
    s32 paletteDepth;
    s32 nesting;
    ModelVectorVisitor visitVector;
    void* visitContext;
    BoneVertex* boneVertices; // one per model vertex, or NULL when bones place none
} MeshBuilder;

/* D_8011B9B0: one G_SETOTHERMODE_L render mode + G_ENDDL per 0x10-byte entry. */
static const uint32_t renderModeDisplayList[] = {
    0xE200001C, 0x0F0A4000, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C192048, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184240, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C1841C8, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184240, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C1841C8, 0xDF000000, 0x00000000,
    0xE200001C, 0x0F0A4000, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C192048, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184240, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C1841C8, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184240, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C1841C8, 0xDF000000, 0x00000000,
    0xE200001C, 0xCB024000, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8112048, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104240, 0xDF000000, 0x00000000,
    0xE200001C, 0xC81041C8, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104240, 0xDF000000, 0x00000000,
    0xE200001C, 0xC81041C8, 0xDF000000, 0x00000000,
    0xE200001C, 0xCB024000, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8112048, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104240, 0xDF000000, 0x00000000,
    0xE200001C, 0xC81041C8, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104240, 0xDF000000, 0x00000000,
    0xE200001C, 0xC81041C8, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C1843C8, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184E50, 0xDF000000, 0x00000000,
    0xE200001C, 0x0C184DD8, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104E50, 0xDF000000, 0x00000000,
    0xE200001C, 0xC8104DD8, 0xDF000000, 0x00000000,
};

/* D_80122DF0, D_80122EB0, D_80122F70: mip-map tiles 2..6 for geo types 0x2, 0x80 and 0x100 (RGBA16, CI8, CI4). */
static const uint32_t rgba16MipTiles[] = {
    0xF5101000, 0x02014050,
    0xF2000000, 0x0207C07C,
    0xF5101100, 0x03010441,
    0xF2000000, 0x0303C03C,
    0xF5101104, 0x0400C832,
    0xF2000000, 0x0401C01C,
    0xF5101106, 0x05008C23,
    0xF2000000, 0x0500C00C,
    0xF5101107, 0x06005014,
    0xF2000000, 0x06004004,
    0xE3000D01, 0x00000000,
    0xE3000F00, 0x00010000,
    0xDF000000, 0x00000000,
};

static const uint32_t ci8MipTiles[] = {
    0xF5480800, 0x02014050,
    0xF2000000, 0x0207C07C,
    0xF5480880, 0x03010441,
    0xF2000000, 0x0303C03C,
    0xF5480882, 0x0400C832,
    0xF2000000, 0x0401C01C,
    0xF54808A2, 0x05008C23,
    0xF2000000, 0x0500C00C,
    0xF54808B2, 0x06005014,
    0xF2000000, 0x06004004,
    0xE3000D01, 0x00000000,
    0xE3000F00, 0x00010000,
    0xDF000000, 0x00000000,
};

static const uint32_t ci4MipTiles[] = {
    0xF5400400, 0x02014050,
    0xF2000000, 0x0207C07C,
    0xF5400440, 0x03010441,
    0xF2000000, 0x0303C03C,
    0xF5400441, 0x0400C832,
    0xF2000000, 0x0401C01C,
    0xF5400451, 0x05008C23,
    0xF2000000, 0x0500C00C,
    0xF5400459, 0x06005014,
    0xF2000000, 0x06004004,
    0xE3000D01, 0x00000000,
    0xE3000F00, 0x00010000,
    0xDF000000, 0x00000000,
};

static s32 selectors[MODEL_SELECTOR_COUNT];
static ModelTextures* modelTextures[MAX_CACHED_MODELS];
static const u8* vertexPalette;
static size_t vertexPaletteSize;
static const float identityMatrix[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };

void func_800DF3E0(void)
{
    memset(selectors, 0, sizeof(selectors));
}

void func_800DF744(s32 index, s32 value)
{
    if (index < 0 || index >= MODEL_SELECTOR_COUNT) {
        LogMessage(BT_LOG_WARNING, "model selector %d is out of range", index);
        return;
    }
    selectors[index] = value;
}

void SetModelVertexPalette(int32_t paletteId)
{
    vertexPalette = paletteId != 0 ? GetAsset(paletteId, &vertexPaletteSize) : NULL;
}

/* func_800B25D8 with dbpalette_entrypoint_0: the vertex flag picks a palette word whose low three bytes scale R, G, B. */
static void ApplyVertexPalette(const u8* vertex, float color[4])
{
    size_t offset = (size_t)(ReadBigEndian16(vertex + 6) & 0x1FF) * 4;
    if (vertexPalette == NULL || offset + 4 > vertexPaletteSize) {
        return;
    }
    for (int channel = 0; channel < 3; channel++) {
        color[channel] *= vertexPalette[offset + 3 - channel] / 256.0f;
    }
}

static bool ReadModelLayout(int32_t modelId, ModelLayout* out)
{
    size_t size = 0;
    const u8* data = GetAsset(modelId, &size);
    if (data == NULL || size < MODEL_HEADER_SIZE || ReadBigEndian32(data) != MODEL_MAGIC) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->data = data;
    out->size = size;
    out->geo = ReadBigEndian32(data + HEADER_GEO);
    out->gfx = ReadBigEndian32(data + HEADER_GFX);
    u32 vertexSetup = ReadBigEndian32(data + HEADER_VERTEX_SETUP);
    u32 textureSetup = ReadBigEndian16(data + HEADER_TEXTURE_SETUP);
    if (out->geo == 0 || out->gfx == 0 || vertexSetup == 0 || out->gfx + GFX_SETUP_HEADER_SIZE > size) {
        return false;
    }
    out->gfxCount = ReadBigEndian32(data + out->gfx);
    out->vertices = vertexSetup + VERTEX_SETUP_HEADER_SIZE;
    out->vertexCount = ReadBigEndian16(data + HEADER_VERTEX_COUNT);
    out->normals = ReadBigEndian32(data + HEADER_NORMALS);
    out->boneVertices = ReadBigEndian32(data + HEADER_BONE_VERTICES);
    if (textureSetup != 0) {
        u32 textureCount = ReadBigEndian16(data + textureSetup + 4);
        out->textureData = textureSetup + TEXTURE_SETUP_HEADER_SIZE + textureCount * TEXTURE_ENTRY_SIZE;
    }
    bool isInBounds = out->gfx + GFX_SETUP_HEADER_SIZE + (size_t)out->gfxCount * GFX_COMMAND_SIZE <= size
        && out->vertices + (size_t)out->vertexCount * VERTEX_SIZE <= size
        && (out->normals == 0 || out->normals + (size_t)out->vertexCount * NORMAL_SIZE <= size);
    return isInBounds;
}

static const u8* ResolveTextureAddress(const ModelLayout* model, u32 address, size_t byteCount)
{
    if ((address >> 24) != SEGMENT_TEXTURES || model->textureData == 0) {
        return NULL;
    }
    size_t offset = model->textureData + (address & 0xFFFFFF);
    return offset + byteCount <= model->size ? model->data + offset : NULL;
}

static ModelTextures* FindModelTextures(int32_t modelId)
{
    for (int index = 0; index < MAX_CACHED_MODELS; index++) {
        if (modelTextures[index] != NULL && modelTextures[index]->modelId == modelId) {
            return modelTextures[index];
        }
    }
    for (int index = 0; index < MAX_CACHED_MODELS; index++) {
        if (modelTextures[index] == NULL) {
            modelTextures[index] = calloc(1, sizeof(ModelTextures));
            if (modelTextures[index] != NULL) {
                modelTextures[index]->modelId = modelId;
            }
            return modelTextures[index];
        }
    }
    LogMessage(BT_LOG_WARNING, "model texture cache is full (%d models)", MAX_CACHED_MODELS);
    return NULL;
}

void FreeModelTextures(void)
{
    for (int index = 0; index < MAX_CACHED_MODELS; index++) {
        if (modelTextures[index] == NULL) {
            continue;
        }
        for (uint32_t texture = 0; texture < modelTextures[index]->count; texture++) {
            free(modelTextures[index]->textures[texture].rgba);
        }
        free(modelTextures[index]);
        modelTextures[index] = NULL;
    }
}

static bool AreTextureKeysEqual(const TextureKey* a, const TextureKey* b)
{
    return a->imageAddress == b->imageAddress && a->paletteAddress == b->paletteAddress && a->format.format == b->format.format
        && a->format.size == b->format.size && a->format.width == b->format.width && a->format.height == b->format.height
        && a->wrapFlags == b->wrapFlags;
}

static int32_t DecodeModelTexture(const ModelLayout* model, ModelTextures* textures, const TextureKey* key)
{
    if (textures->count >= MAX_MODEL_TEXTURES) {
        return -1;
    }
    const u8* image = ResolveTextureAddress(model, key->imageAddress, GetTextureByteSize(&key->format));
    const u8* palette = IsColorIndexed(&key->format) ? ResolveTextureAddress(model, key->paletteAddress, 2) : NULL;
    uint8_t* rgba = malloc((size_t)key->format.width * key->format.height * 4);
    if (image == NULL || rgba == NULL || !DecodeTexture(&key->format, image, palette, rgba)) {
        free(rgba);
        return -1;
    }
    ModelTexture* texture = &textures->textures[textures->count];
    texture->key = *key;
    texture->rgba = rgba;
    return (int32_t)textures->count++;
}

static int32_t FindOrDecodeTexture(const ModelLayout* model, ModelTextures* textures, const TextureKey* key)
{
    for (uint32_t index = 0; index < textures->count; index++) {
        if (AreTextureKeysEqual(&textures->textures[index].key, key)) {
            return (int32_t)index;
        }
    }
    return DecodeModelTexture(model, textures, key);
}

static u32 FindTmemSource(const RenderState* state, u32 tmem)
{
    for (u32 index = state->loadCount; index > 0; index--) {
        if (state->loads[index - 1].tmem == tmem) {
            return state->loads[index - 1].address;
        }
    }
    return 0;
}

static void RecordTmemLoad(RenderState* state, u32 tmem)
{
    for (u32 index = 0; index < state->loadCount; index++) {
        if (state->loads[index].tmem == tmem) {
            state->loads[index].address = state->imageAddress;
            return;
        }
    }
    if (state->loadCount < TMEM_LOAD_SLOTS) {
        state->loads[state->loadCount].tmem = tmem;
        state->loads[state->loadCount].address = state->imageAddress;
        state->loadCount++;
    }
}

static u32 ConvertWrapFlags(const TileState* tile)
{
    u32 flags = 0;
    flags |= (tile->clampMirrorS & 1) != 0 ? BT_TEXTURE_MIRROR_S : 0;
    flags |= (tile->clampMirrorS & 2) != 0 ? BT_TEXTURE_CLAMP_S : 0;
    flags |= (tile->clampMirrorT & 1) != 0 ? BT_TEXTURE_MIRROR_T : 0;
    flags |= (tile->clampMirrorT & 2) != 0 ? BT_TEXTURE_CLAMP_T : 0;
    return flags;
}

static bool DescribeRenderTileTexture(const RenderState* state, TextureKey* out)
{
    const TileState* tile = &state->tiles[state->renderTile];
    memset(out, 0, sizeof(*out));
    out->imageAddress = FindTmemSource(state, tile->tmem);
    if (out->imageAddress == 0) {
        return false;
    }
    out->format.format = tile->format;
    out->format.size = tile->size;
    out->format.width = ((tile->lowerRightS - tile->upperLeftS) >> 2) + 1;
    out->format.height = ((tile->lowerRightT - tile->upperLeftT) >> 2) + 1;
    out->wrapFlags = ConvertWrapFlags(tile);
    if (IsColorIndexed(&out->format)) {
        u32 paletteTmem = tile->size == 0 ? TLUT_TMEM + tile->palette * TLUT_TMEM_PER_PALETTE : TLUT_TMEM;
        out->paletteAddress = FindTmemSource(state, paletteTmem);
    }
    return true;
}

static int32_t ResolveCurrentTexture(MeshBuilder* builder)
{
    if (!builder->state.isTextureOn || builder->textures == NULL) {
        return -1;
    }
    TextureKey key;
    if (!DescribeRenderTileTexture(&builder->state, &key)) {
        return -1;
    }
    return FindOrDecodeTexture(builder->model, builder->textures, &key);
}

static void TransformPoint(const float* matrix, const float in[3], float out[3])
{
    for (int axis = 0; axis < 3; axis++) {
        out[axis] = matrix[axis] * in[0] + matrix[4 + axis] * in[1] + matrix[8 + axis] * in[2] + matrix[12 + axis];
    }
}

static void TransformNormal(const float* matrix, const float in[3], float out[3])
{
    for (int axis = 0; axis < 3; axis++) {
        out[axis] = matrix[axis] * in[0] + matrix[4 + axis] * in[1] + matrix[8 + axis] * in[2];
    }
    float length = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    if (length > 0.0f) {
        for (int axis = 0; axis < 3; axis++) {
            out[axis] /= length;
        }
    }
}

/* The pop count of the display list so far picks an enclosing geo bone, as the RSP matrix stack does. */
static const float* GetMatrixAtPopLevel(const MeshBuilder* builder, u32 popLevel)
{
    s32 depth = builder->stackDepth - 1 - (s32)popLevel;
    if (builder->pose == NULL || depth < 0) {
        return identityMatrix;
    }
    s32 slot = builder->matrixStack[depth];
    if (slot < 0 || (u32)slot >= builder->pose->boneCount) {
        return identityMatrix;
    }
    return builder->pose->bones[slot].matrix;
}

static const float* GetBoneMatrix(const MeshBuilder* builder, s32 slot)
{
    if (builder->pose == NULL || slot < 0 || (u32)slot >= builder->pose->boneCount) {
        return identityMatrix;
    }
    return builder->pose->bones[slot].matrix;
}

static const float* GetVertexMatrix(const MeshBuilder* builder, u32 popLevel)
{
    if (!builder->isMatrixPalette) {
        return GetMatrixAtPopLevel(builder, popLevel);
    }
    return builder->paletteDepth > 0 ? GetBoneMatrix(builder, builder->paletteStack[builder->paletteDepth - 1]) : identityMatrix;
}

/* The palette entries are absolute model-space matrices, so a load replaces and never multiplies. */
static void LoadPaletteMatrix(MeshBuilder* builder, u32 w0, u32 w1)
{
    u32 params = (w0 & 0xFF) ^ G_MTX_PUSH;
    if ((w1 >> 24) != SEGMENT_BONE_MATRICES || (params & G_MTX_PROJECTION) != 0 || !builder->isMatrixPalette) {
        return;
    }
    s32 slot = (s32)((w1 & 0xFFFFFF) / MATRIX_BYTES);
    bool isPush = (params & G_MTX_PUSH) != 0 || builder->paletteDepth == 0;
    if (isPush && builder->paletteDepth >= GEO_NESTING_LIMIT) {
        return;
    }
    if (isPush) {
        builder->paletteDepth++;
    }
    builder->paletteStack[builder->paletteDepth - 1] = slot;
}

static void PopPaletteMatrices(MeshBuilder* builder, u32 count)
{
    builder->paletteDepth = (s32)count < builder->paletteDepth ? builder->paletteDepth - (s32)count : 0;
}

/* The vertices that share the group's points: each index takes the current point, NEXT_POINT moves on to the next. */
static const u8* PlaceGroupVertices(MeshBuilder* builder, const u8* group, const u8* indices)
{
    const u8* end = builder->model->data + builder->model->size;
    const u8* point = group + BONE_VERTEX_GROUP_HEADER_SIZE;
    const float* matrix = GetBoneMatrix(builder, (s16)ReadBigEndian16(group));
    for (; indices + 2 <= end && (s16)ReadBigEndian16(indices) >= BONE_VERTEX_NEXT_POINT; indices += 2) {
        s32 vertexIndex = (s16)ReadBigEndian16(indices);
        if (vertexIndex == BONE_VERTEX_NEXT_POINT) {
            point += BONE_VERTEX_POINT_SIZE;
            continue;
        }
        if ((u32)vertexIndex >= builder->model->vertexCount || point + BONE_VERTEX_POINT_SIZE > end) {
            continue;
        }
        const float local[3] = { (s16)ReadBigEndian16(point), (s16)ReadBigEndian16(point + 2), (s16)ReadBigEndian16(point + 4) };
        builder->boneVertices[vertexIndex].isPlaced = true;
        TransformPoint(matrix, local, builder->boneVertices[vertexIndex].position);
    }
    return indices + 2;
}

/* dbanim_entrypoint_0: a skinned model (Banjo's backpacks) lists the vertices of each bone, moved before it is drawn. */
static void PlaceBoneVertices(MeshBuilder* builder)
{
    const ModelLayout* model = builder->model;
    if (model->boneVertices == 0 || builder->pose == NULL || model->boneVertices + BONE_VERTICES_HEADER_SIZE > model->size) {
        return;
    }
    builder->boneVertices = calloc(model->vertexCount, sizeof(BoneVertex));
    if (builder->boneVertices == NULL) {
        return;
    }
    const u8* list = model->data + model->boneVertices;
    const u8* end = model->data + model->size;
    bool hasNormals = ReadBigEndian16(list) != 0;
    s32 groupCount = (s16)ReadBigEndian16(list + 2);
    const u8* group = list + BONE_VERTICES_HEADER_SIZE;
    for (s32 index = 0; index < groupCount && group + BONE_VERTEX_GROUP_HEADER_SIZE <= end; index++) {
        u32 pointCount = ReadBigEndian16(group + 2);
        u32 normalCount = hasNormals ? ReadBigEndian16(group + 4) : 0;
        const u8* indices = group + BONE_VERTEX_GROUP_HEADER_SIZE + pointCount * BONE_VERTEX_POINT_SIZE + normalCount * NORMAL_SIZE;
        group = PlaceGroupVertices(builder, group, indices);
    }
}

static void LoadVertices(MeshBuilder* builder, u32 w0, u32 w1, u32 popLevel)
{
    u32 count = (w0 >> 12) & 0xFF;
    u32 end = (w0 >> 1) & 0x7F;
    if ((w1 >> 24) != SEGMENT_VERTICES || count > end || end > VERTEX_BUFFER_SIZE) {
        return;
    }
    const ModelLayout* model = builder->model;
    u32 firstVertex = (w1 & 0xFFFFFF) / VERTEX_SIZE;
    const float* matrix = GetVertexMatrix(builder, popLevel);
    for (u32 index = 0; index < count; index++) {
        u32 vertexIndex = firstVertex + index;
        if (vertexIndex >= model->vertexCount) {
            return;
        }
        const u8* vertex = model->data + model->vertices + (size_t)vertexIndex * VERTEX_SIZE;
        BufferedVertex* slot = &builder->buffer[end - count + index];
        float position[3] = { (s16)ReadBigEndian16(vertex), (s16)ReadBigEndian16(vertex + 2), (s16)ReadBigEndian16(vertex + 4) };
        float normal[3] = { 0.0f, 1.0f, 0.0f };
        if (model->normals != 0) {
            const u8* stored = model->data + model->normals + (size_t)vertexIndex * NORMAL_SIZE;
            normal[0] = (s8)stored[0];
            normal[1] = (s8)stored[1];
            normal[2] = (s8)stored[2];
        } else if ((builder->state.geometryMode & G_TEXTURE_GEN) != 0) {
            /* The RSP reads a shiny vertex's colour bytes as its normal; such a model has no normal table. */
            normal[0] = (s8)vertex[12];
            normal[1] = (s8)vertex[13];
            normal[2] = (s8)vertex[14];
        }
        if (builder->boneVertices != NULL && builder->boneVertices[vertexIndex].isPlaced) {
            memcpy(position, builder->boneVertices[vertexIndex].position, sizeof(position));
        }
        TransformPoint(matrix, position, slot->position);
        TransformNormal(matrix, normal, slot->normal);
        slot->s = (s16)ReadBigEndian16(vertex + 8);
        slot->t = (s16)ReadBigEndian16(vertex + 10);
        for (int channel = 0; channel < 4; channel++) {
            slot->color[channel] = vertex[12 + channel] / 255.0f;
        }
        ApplyVertexPalette(vertex, slot->color);
    }
}

static float ApplyTileShift(float coordinate, u32 shift)
{
    if (shift == 0) {
        return coordinate;
    }
    if (shift <= 10) {
        return coordinate / (float)(1 << shift);
    }
    return coordinate * (float)(1 << (16 - shift));
}

static void ComputeUv(const MeshBuilder* builder, const BufferedVertex* vertex, float uv[2])
{
    const RenderState* state = &builder->state;
    const TileState* tile = &state->tiles[state->renderTile];
    float width = (float)(((tile->lowerRightS - tile->upperLeftS) >> 2) + 1);
    float height = (float)(((tile->lowerRightT - tile->upperLeftT) >> 2) + 1);
    float s = ApplyTileShift(vertex->s / 32.0f * state->scaleS, tile->shiftS) - tile->upperLeftS / 4.0f;
    float t = ApplyTileShift(vertex->t / 32.0f * state->scaleT, tile->shiftT) - tile->upperLeftT / 4.0f;
    uv[0] = s / width;
    uv[1] = t / height;
}

static u32 GetTriangleFlags(const RenderState* state)
{
    u32 flags = 0;
    if ((state->geometryMode & (G_CULL_FRONT | G_CULL_BACK)) == 0) {
        flags |= BT_MESH_DOUBLE_SIDED;
    }
    if ((state->geometryMode & G_TEXTURE_GEN) != 0) {
        flags |= BT_MESH_ENVIRONMENT_MAPPED;
    }
    if (state->renderMode == RENDER_MODE_ALPHA_TEST) {
        flags |= BT_MESH_ALPHA_TEST;
    } else if (state->renderMode > RENDER_MODE_ALPHA_TEST) {
        flags |= BT_MESH_TRANSLUCENT;
    }
    return flags;
}

static void EmitTriangle(MeshBuilder* builder, u32 a, u32 b, u32 c)
{
    a /= 2;
    b /= 2;
    c /= 2;
    if (a >= VERTEX_BUFFER_SIZE || b >= VERTEX_BUFFER_SIZE || c >= VERTEX_BUFFER_SIZE) {
        return;
    }
    int32_t textureIndex = ResolveCurrentTexture(builder);
    BtMesh* mesh = builder->mesh;
    if (mesh == NULL || mesh->triangleCount >= mesh->capacity) {
        return;
    }
    BtMeshTriangle* triangle = &mesh->triangles[mesh->triangleCount++];
    const u32 corners[3] = { a, b, c };
    for (int corner = 0; corner < 3; corner++) {
        const BufferedVertex* source = &builder->buffer[corners[corner]];
        BtMeshVertex* vertex = &triangle->vertices[corner];
        memcpy(vertex->position, source->position, sizeof(vertex->position));
        memcpy(vertex->normal, source->normal, sizeof(vertex->normal));
        memcpy(vertex->color, source->color, sizeof(vertex->color));
        vertex->uv[0] = 0.0f;
        vertex->uv[1] = 0.0f;
        if (textureIndex >= 0) {
            ComputeUv(builder, source, vertex->uv);
        }
    }
    triangle->textureIndex = textureIndex;
    triangle->flags = GetTriangleFlags(&builder->state);
}

static void SetTile(RenderState* state, u32 w0, u32 w1)
{
    TileState* tile = &state->tiles[(w1 >> 24) & 7];
    tile->format = (w0 >> 21) & 7;
    tile->size = (w0 >> 19) & 3;
    tile->tmem = w0 & 0x1FF;
    tile->palette = (w1 >> 20) & 0xF;
    tile->clampMirrorT = (w1 >> 18) & 3;
    tile->shiftT = (w1 >> 10) & 0xF;
    tile->clampMirrorS = (w1 >> 8) & 3;
    tile->shiftS = w1 & 0xF;
}

static void SetTileSize(RenderState* state, u32 w0, u32 w1)
{
    TileState* tile = &state->tiles[(w1 >> 24) & 7];
    tile->upperLeftS = (w0 >> 12) & 0xFFF;
    tile->upperLeftT = w0 & 0xFFF;
    tile->lowerRightS = (w1 >> 12) & 0xFFF;
    tile->lowerRightT = w1 & 0xFFF;
}

static void SetTextureState(RenderState* state, u32 w0, u32 w1)
{
    state->isTextureOn = ((w0 >> 1) & 0x7F) != 0;
    state->renderTile = (w0 >> 8) & 7;
    state->scaleS = (w1 >> 16) / TEXTURE_SCALE_ONE;
    state->scaleT = (w1 & 0xFFFF) / TEXTURE_SCALE_ONE;
}

/* Returns false when the list ends or branches away. */
static bool RunGfxCommand(MeshBuilder* builder, u32 w0, u32 w1, u32* popLevel)
{
    RenderState* state = &builder->state;
    switch (w0 >> 24) {
        case G_VTX:
            LoadVertices(builder, w0, w1, *popLevel);
            return true;
        case G_TRI1:
            EmitTriangle(builder, (w0 >> 16) & 0xFF, (w0 >> 8) & 0xFF, w0 & 0xFF);
            return true;
        case G_TRI2:
        case G_QUAD:
            EmitTriangle(builder, (w0 >> 16) & 0xFF, (w0 >> 8) & 0xFF, w0 & 0xFF);
            EmitTriangle(builder, (w1 >> 16) & 0xFF, (w1 >> 8) & 0xFF, w1 & 0xFF);
            return true;
        case G_POPMTX:
            *popLevel += w1 / MATRIX_BYTES;
            PopPaletteMatrices(builder, w1 / MATRIX_BYTES);
            return true;
        case G_MTX:
            LoadPaletteMatrix(builder, w0, w1);
            return true;
        case G_GEOMETRYMODE:
            state->geometryMode = (state->geometryMode & (w0 & 0xFFFFFF)) | w1;
            return true;
        case G_TEXTURE:
            SetTextureState(state, w0, w1);
            return true;
        case G_SETTIMG:
            state->imageAddress = w1;
            return true;
        case G_SETTILE:
            SetTile(state, w0, w1);
            return true;
        case G_SETTILESIZE:
            SetTileSize(state, w0, w1);
            return true;
        case G_LOADBLOCK:
        case G_LOADTILE:
        case G_LOADTLUT:
            RecordTmemLoad(state, state->tiles[(w1 >> 24) & 7].tmem);
            return true;
        case G_DL:
            if ((w1 >> 24) == SEGMENT_RENDER_MODES) {
                state->renderMode = (w1 & 0xFFFFFF) / RENDER_MODE_ENTRY_SIZE;
            }
            return ((w0 >> 16) & 0xFF) != G_DL_BRANCH;
        case G_ENDDL:
            return false;
        default:
            return true;
    }
}

/* Pops inside a list only pick the matrix of its later vertex loads; the geo walk owns the stack. */
static void RunDisplayList(MeshBuilder* builder, u32 gfxIndex)
{
    const ModelLayout* model = builder->model;
    u32 popLevel = 0;
    for (u32 index = gfxIndex; index < model->gfxCount; index++) {
        const u8* command = model->data + model->gfx + GFX_SETUP_HEADER_SIZE + (size_t)index * GFX_COMMAND_SIZE;
        if (!RunGfxCommand(builder, ReadBigEndian32(command), ReadBigEndian32(command + 4), &popLevel)) {
            return;
        }
    }
}

/* func_800DE498 calls one of these before the geo walk; NULL when the model is not mip-mapped. */
static const uint32_t* GetMipTileSetup(const ModelLayout* model, uint32_t* outCommandCount)
{
    u32 geoType = ReadBigEndian16(model->data + HEADER_GEO_TYPE);
    *outCommandCount = (uint32_t)(sizeof(rgba16MipTiles) / sizeof(rgba16MipTiles[0]) / 2);
    if ((geoType & GEO_TYPE_RGBA16_MIP_MAPS) != 0) {
        return rgba16MipTiles;
    }
    if ((geoType & GEO_TYPE_CI8_MIP_MAPS) != 0) {
        return ci8MipTiles;
    }
    if ((geoType & GEO_TYPE_CI4_MIP_MAPS) != 0) {
        return ci4MipTiles;
    }
    *outCommandCount = 0;
    return NULL;
}

static void ApplyMipTileSetup(MeshBuilder* builder)
{
    uint32_t commandCount = 0;
    const uint32_t* commands = GetMipTileSetup(builder->model, &commandCount);
    u32 popLevel = 0;
    for (uint32_t index = 0; commands != NULL && index < commandCount; index++) {
        RunGfxCommand(builder, commands[index * 2], commands[index * 2 + 1], &popLevel);
    }
}

static u32 CountDisplayListPops(const ModelLayout* model, u32 gfxIndex)
{
    u32 popCount = 0;
    for (u32 index = gfxIndex; index < model->gfxCount; index++) {
        const u8* command = model->data + model->gfx + GFX_SETUP_HEADER_SIZE + (size_t)index * GFX_COMMAND_SIZE;
        u32 opcode = ReadBigEndian32(command) >> 24;
        if (opcode == G_ENDDL) {
            break;
        }
        if (opcode == G_POPMTX) {
            popCount += ReadBigEndian32(command + 4) / MATRIX_BYTES;
        }
    }
    return popCount;
}

static void RecordDrawCall(MeshBuilder* builder, u32 gfxIndex)
{
    if (builder->callCount >= builder->callCapacity) {
        builder->callCount++;
        return;
    }
    BtDrawCall* call = &builder->calls[builder->callCount++];
    u32 levelCount = CountDisplayListPops(builder->model, gfxIndex) + 1;
    call->displayListIndex = gfxIndex;
    call->matrixLevelCount = levelCount < BT_DRAW_MAX_MATRIX_LEVELS ? levelCount : BT_DRAW_MAX_MATRIX_LEVELS;
    for (u32 level = 0; level < BT_DRAW_MAX_MATRIX_LEVELS; level++) {
        s32 depth = builder->stackDepth - 1 - (s32)level;
        call->boneIndices[level] = depth >= 0 ? builder->matrixStack[depth] : -1;
    }
}

static void DrawDisplayList(MeshBuilder* builder, u32 gfxIndex)
{
    if (builder->visitVector != NULL) {
        return;
    }
    if (builder->calls != NULL) {
        RecordDrawCall(builder, gfxIndex);
        return;
    }
    RunDisplayList(builder, gfxIndex);
}

static void WalkGeo(MeshBuilder* builder, u32 offset);

static void WalkGeoChild(MeshBuilder* builder, u32 offset, s32 relative)
{
    if (relative != 0) {
        WalkGeo(builder, (u32)((s32)offset + relative));
    }
}

static void VisitBone(MeshBuilder* builder, u32 offset)
{
    const u8* command = builder->model->data + offset;
    if (builder->stackDepth >= GEO_NESTING_LIMIT) {
        return;
    }
    builder->matrixStack[builder->stackDepth++] = command[9];
    WalkGeoChild(builder, offset, command[8]);
    builder->stackDepth--;
}

/* func_800DD56C: 0 hides, n > 0 draws child n - 1, a negative value draws the children in its bit mask. */
static void VisitSelector(MeshBuilder* builder, u32 offset)
{
    const u8* command = builder->model->data + offset;
    s32 childCount = (s16)ReadBigEndian16(command + 8);
    s32 index = (s16)ReadBigEndian16(command + 10);
    if (index <= 0 || index >= MODEL_SELECTOR_COUNT || selectors[index] == 0) {
        return;
    }
    s32 selection = selectors[index];
    if (selection > 0) {
        if (selection <= childCount) {
            WalkGeoChild(builder, offset, (s32)ReadBigEndian32(command + 12 + (selection - 1) * 4));
        }
        return;
    }
    u32 mask = (u32)-selection;
    for (s32 child = 0; child < childCount; child++, mask >>= 1) {
        if ((mask & 1) != 0) {
            WalkGeoChild(builder, offset, (s32)ReadBigEndian32(command + 12 + child * 4));
        }
    }
}

/* func_800DD728 and func_800DD07C: every list after the first draws with the current matrix pushed again. */
static void VisitSkin(MeshBuilder* builder, u32 offset)
{
    const u8* command = builder->model->data + offset;
    for (u32 list = 0; list < SKIN_MAX_LISTS; list++) {
        u32 gfxIndex = ReadBigEndian16(command + 8 + list * 2);
        if (list > 0 && gfxIndex == 0) {
            return;
        }
        DrawDisplayList(builder, gfxIndex);
    }
}

/* func_800DD214: the game picks by camera distance; libbt always draws the nearest level. */
static void VisitLod(MeshBuilder* builder, u32 offset)
{
    const u8* command = builder->model->data + offset;
    float maxDistance = ReadBigEndianFloat(command + 8);
    float minDistance = ReadBigEndianFloat(command + 12);
    if (minDistance < LOD_VIEW_DISTANCE && LOD_VIEW_DISTANCE <= maxDistance) {
        WalkGeoChild(builder, offset, (s32)ReadBigEndian32(command + 0x1C));
    }
}

/* func_800DD410 records a point in the space of the bone it names (-1: the root), as attachments read. */
static void VisitVector(MeshBuilder* builder, u32 offset)
{
    const u8* command = builder->model->data + offset;
    float local[3];
    float placed[3];
    if (builder->visitVector == NULL) {
        return;
    }
    for (int axis = 0; axis < 3; axis++) {
        local[axis] = ReadBigEndianFloat(command + 0xC + axis * 4);
    }
    TransformPoint(GetBoneMatrix(builder, (s16)ReadBigEndian16(command + 0xA)), local, placed);
    builder->visitVector(builder->visitContext, (s16)ReadBigEndian16(command + 8), placed);
}

static size_t GetGeoCommandSize(u32 command, const u8* bytes, size_t available)
{
    switch (command) {
        case GEO_SORT:
            return 0x28;
        case GEO_MULTI_SKIN:
        case GEO_SKIN:
            return 0x30;
        case GEO_LOD:
            return 0x20;
        case GEO_SELECTOR:
            return available < 0xC ? 0xC : 0xC + (size_t)ReadBigEndian16(bytes + 8) * 4;
        case GEO_CULL_SPHERE:
            return 0x12;
        case GEO_JOINT_SKIN:
        case GEO_VECTOR:
            return 0x18;
        default:
            return 0xC;
    }
}

static void VisitGeoCommand(MeshBuilder* builder, u32 offset, u32 command)
{
    const u8* bytes = builder->model->data + offset;
    size_t available = builder->model->size - offset;
    if (GetGeoCommandSize(command, bytes, available) > available) {
        LogMessage(BT_LOG_WARNING, "geo command 0x%X at 0x%X runs past the model", command, offset);
        return;
    }
    switch (command) {
        case GEO_SORT:
            WalkGeoChild(builder, offset, (s16)ReadBigEndian16(bytes + 0x22));
            WalkGeoChild(builder, offset, (s32)ReadBigEndian32(bytes + 0x24));
            return;
        case GEO_BONE:
            VisitBone(builder, offset);
            return;
        case GEO_MULTI_SKIN:
        case GEO_SKIN:
            VisitSkin(builder, offset);
            return;
        case GEO_CALL:
            WalkGeoChild(builder, offset, (s32)ReadBigEndian32(bytes + 8));
            return;
        case GEO_DRAW_DL:
        case GEO_JOINT_SKIN:
            DrawDisplayList(builder, ReadBigEndian16(bytes + 8));
            return;
        case GEO_LOAD_DL_INDIRECT:
            DrawDisplayList(builder, ReadBigEndian16(bytes + 10));
            return;
        case GEO_LOD:
            VisitLod(builder, offset);
            return;
        case GEO_SELECTOR:
            VisitSelector(builder, offset);
            return;
        case GEO_CULL_SPHERE:
            WalkGeoChild(builder, offset, (s16)ReadBigEndian16(bytes + 0x10));
            return;
        case GEO_LOAD_DL:
            DrawDisplayList(builder, ReadBigEndian16(bytes + 8));
            return;
        case GEO_VECTOR:
            VisitVector(builder, offset);
            return;
        default:
            return;
    }
}

static void WalkGeo(MeshBuilder* builder, u32 offset)
{
    if (builder->nesting >= GEO_NESTING_LIMIT) {
        return;
    }
    builder->nesting++;
    while (offset + 8 <= builder->model->size) {
        u32 command = ReadBigEndian32(builder->model->data + offset);
        u32 next = ReadBigEndian32(builder->model->data + offset + 4);
        VisitGeoCommand(builder, offset, command);
        if (next == 0 || offset + next >= builder->model->size) {
            break;
        }
        offset += next;
    }
    builder->nesting--;
}

static void ResetRenderState(RenderState* state)
{
    memset(state, 0, sizeof(*state));
    state->geometryMode = DEFAULT_GEOMETRY_MODE;
    state->scaleS = 1.0f;
    state->scaleT = 1.0f;
}

static bool IsMatrixPalette(const ModelLayout* model)
{
    return (ReadBigEndian16(model->data + HEADER_GEO_TYPE) & GEO_TYPE_MATRIX_PALETTE) != 0;
}

/* Registers every texture in list order so texture indices do not depend on selectors or pose. */
static void ScanModelTextures(const ModelLayout* model, ModelTextures* textures)
{
    MeshBuilder* builder = calloc(1, sizeof(MeshBuilder));
    if (builder == NULL) {
        return;
    }
    builder->model = model;
    builder->textures = textures;
    ResetRenderState(&builder->state);
    ApplyMipTileSetup(builder);
    RunDisplayList(builder, 0);
    for (u32 index = 0; index + 1 < model->gfxCount; index++) {
        const u8* command = model->data + model->gfx + GFX_SETUP_HEADER_SIZE + (size_t)index * GFX_COMMAND_SIZE;
        if ((ReadBigEndian32(command) >> 24) == G_ENDDL) {
            RunDisplayList(builder, index + 1);
        }
    }
    textures->isScanned = true;
    free(builder);
}

static ModelTextures* GetScannedModelTextures(const ModelLayout* model, int32_t modelId)
{
    ModelTextures* textures = FindModelTextures(modelId);
    if (textures != NULL && !textures->isScanned) {
        ScanModelTextures(model, textures);
    }
    return textures;
}

bool BuildModelMesh(int32_t modelId, const BtPose* pose, BtMesh* outMesh)
{
    ModelLayout model;
    outMesh->modelId = modelId;
    outMesh->triangleCount = 0;
    if (!ReadModelLayout(modelId, &model)) {
        return false;
    }
    MeshBuilder* builder = calloc(1, sizeof(MeshBuilder));
    if (builder == NULL) {
        return false;
    }
    builder->model = &model;
    builder->pose = pose;
    builder->isMatrixPalette = IsMatrixPalette(&model);
    builder->textures = GetScannedModelTextures(&model, modelId);
    builder->mesh = outMesh;
    ResetRenderState(&builder->state);
    ApplyMipTileSetup(builder);
    PlaceBoneVertices(builder);
    WalkGeo(builder, model.geo);
    free(builder->boneVertices);
    free(builder);
    return true;
}

bool bt_get_model_mesh(int32_t modelId, BtMesh* outMesh)
{
    memset(&outMesh->transform, 0, sizeof(outMesh->transform));
    outMesh->transform.scale = 1.0f;
    memcpy(outMesh->transform.matrix, identityMatrix, sizeof(identityMatrix));
    for (s32 channel = 0; channel < 4; channel++) {
        outMesh->transform.tintColor[channel] = 1.0f;
    }
    if (IsBkModelId(modelId)) {
        return BuildBkMesh(modelId - BT_BK_MODEL_BASE, NULL, NULL, outMesh);
    }
    return BuildModelMesh(modelId, NULL, outMesh);
}

bool VisitModelVectors(int32_t modelId, const BtPose* pose, ModelVectorVisitor visit, void* context)
{
    ModelLayout model;
    if (!ReadModelLayout(modelId, &model)) {
        return false;
    }
    MeshBuilder* builder = calloc(1, sizeof(MeshBuilder));
    if (builder == NULL) {
        return false;
    }
    builder->model = &model;
    builder->pose = pose;
    builder->visitVector = visit;
    builder->visitContext = context;
    WalkGeo(builder, model.geo);
    free(builder);
    return true;
}

uint32_t bt_get_model_texture_count(int32_t modelId)
{
    if (IsBkModelId(modelId)) {
        return GetBkModelTextureCount(modelId - BT_BK_MODEL_BASE);
    }
    ModelLayout model;
    if (!ReadModelLayout(modelId, &model)) {
        return 0;
    }
    ModelTextures* textures = GetScannedModelTextures(&model, modelId);
    return textures != NULL ? textures->count : 0;
}

bool bt_get_model_texture(int32_t modelId, uint32_t textureIndex, BtTexture* outTexture)
{
    if (IsBkModelId(modelId)) {
        return GetBkModelTexture(modelId - BT_BK_MODEL_BASE, textureIndex, outTexture);
    }
    memset(outTexture, 0, sizeof(*outTexture));
    if (textureIndex >= bt_get_model_texture_count(modelId)) {
        return false;
    }
    const ModelTexture* texture = &FindModelTextures(modelId)->textures[textureIndex];
    outTexture->width = texture->key.format.width;
    outTexture->height = texture->key.format.height;
    outTexture->wrapFlags = texture->key.wrapFlags;
    outTexture->rgba = texture->rgba;
    return true;
}

uint32_t BuildModelDrawCalls(int32_t modelId, BtDrawCall* outCalls, uint32_t capacity)
{
    ModelLayout model;
    if (!ReadModelLayout(modelId, &model) || IsMatrixPalette(&model)) {
        return 0;
    }
    MeshBuilder* builder = calloc(1, sizeof(MeshBuilder));
    if (builder == NULL) {
        return 0;
    }
    builder->model = &model;
    builder->calls = outCalls;
    builder->callCapacity = capacity;
    WalkGeo(builder, model.geo);
    uint32_t callCount = builder->callCount < capacity ? builder->callCount : capacity;
    if (builder->callCount > capacity) {
        LogMessage(BT_LOG_WARNING, "model 0x%X needs %u draw calls (capacity %u)", modelId, builder->callCount, capacity);
    }
    free(builder);
    return callCount;
}

const uint32_t* bt_get_render_mode_display_list(uint32_t* outCommandCount)
{
    *outCommandCount = (uint32_t)(sizeof(renderModeDisplayList) / sizeof(renderModeDisplayList[0]) / 2);
    return renderModeDisplayList;
}

bool bt_get_model_data(int32_t modelId, BtModelData* outData)
{
    ModelLayout model;
    memset(outData, 0, sizeof(*outData));
    if (!ReadModelLayout(modelId, &model)) {
        return false;
    }
    outData->displayLists = model.data + model.gfx + GFX_SETUP_HEADER_SIZE;
    outData->displayListCommandCount = model.gfxCount;
    outData->vertices = model.data + model.vertices;
    outData->vertexCount = model.vertexCount;
    outData->normals = model.normals != 0 ? model.data + model.normals : NULL;
    if (model.textureData != 0) {
        outData->textureData = model.data + model.textureData;
        outData->textureDataSize = model.gfx > model.textureData ? model.gfx - model.textureData : 0;
    }
    outData->setupDisplayList = GetMipTileSetup(&model, &outData->setupCommandCount);
    return true;
}
