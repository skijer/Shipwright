#include "../port/generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bk.h"
#include "../port/assets.h"
#include "../port/texture.h"

/*
 * BK model assets (modelRender.c): header offsets to the geo layout, textures, F3DEX display lists, vertices and
 * bones. Texture records are 16 bytes (Tooie's are 8): u32 offset, u16 type, pad, u8 width, u8 height, pad.
 * Matrices here take row vectors (p * M, ml's convention), which as memory are BtPose's column-major ones.
 */
#define HEADER_GEO 0x04
#define HEADER_TEXTURES 0x08
#define HEADER_GFX 0x0C
#define HEADER_VERTICES 0x10
#define HEADER_BONES 0x18
#define HEADER_BONE_VERTICES 0x28
#define VERTEX_LIST_HEADER_SIZE 0x18
#define TEXTURE_LIST_HEADER_SIZE 8
#define TEXTURE_RECORD_SIZE 16
#define BONE_LIST_HEADER_SIZE 8
#define BONE_RECORD_SIZE 16
#define GFX_LIST_HEADER_SIZE 8
#define GFX_COMMAND_SIZE 8
#define VERTEX_SIZE 16
#define BONE_VERTICES_HEADER_SIZE 4
#define BONE_POINT_SIZE 8
#define F3DEX_VERTEX_CACHE_SIZE 32
#define MATRIX_STACK_SIZE 32
#define TEXEL_FRACTION 32.0f
#define TEXTURE_SCALE_ONE 65536.0f
#define LOD_NEAR_DISTANCE 1.0f
#define RENDER_TILE 0
#define TEXTURE_SEGMENT 0x02
#define NO_TEXTURE (-1)
#define CACHED_MODEL_COUNT 16
#define GEO_MAX_DEPTH 64
#define DEGREES_TO_RADIANS (3.14159265f / 180.0f)
#define G_TX_MIRROR 0x1
#define G_TX_CLAMP 0x2
#define OPAQUE_ALPHA 255

typedef float BkMatrix[4][4];

enum TextureType {
    TEXTURE_CI4 = 0x01,
    TEXTURE_CI8 = 0x02,
    TEXTURE_RGBA16 = 0x04,
    TEXTURE_RGBA32 = 0x08,
    TEXTURE_IA8 = 0x10,
};

enum GeoCommand {
    GEO_BILLBOARD = 0x00,
    GEO_SORT = 0x01,
    GEO_BONE = 0x02,
    GEO_LOAD_DL = 0x03,
    GEO_SKINNING = 0x05,
    GEO_CALL = 0x06,
    GEO_LOAD_DL_2 = 0x07,
    GEO_LOD = 0x08,
    GEO_SELECTOR = 0x0C,
    GEO_DRAW_DISTANCE = 0x0D,
    GEO_UNK_E = 0x0E,
    GEO_CAMERA = 0x0F,
};

enum F3dexOpcode {
    F3DEX_VERTEX = 0x04,
    F3DEX_DISPLAY_LIST = 0x06,
    F3DEX_TRIANGLE_2 = 0xB1,
    F3DEX_END_DISPLAY_LIST = 0xB8,
    F3DEX_TEXTURE = 0xBB,
    F3DEX_POP_MATRIX = 0xBD,
    F3DEX_TRIANGLE_1 = 0xBF,
    F3DEX_SET_TILE_SIZE = 0xF2,
    F3DEX_SET_TILE = 0xF5,
    F3DEX_SET_TEXTURE_IMAGE = 0xFD,
};

typedef struct BkModelTexture {
    TextureFormat format;
    uint32_t imageOffset;
    const uint8_t* pixels;
    const uint8_t* palette;
    uint8_t* rgba;
    uint32_t wrapFlags;
    bool hasWrapFlags;
    bool hasTransparentTexels;
} BkModelTexture;

typedef struct BkModel {
    int32_t assetId;
    const uint8_t* data;
    size_t size;
    uint32_t geoOffset;
    uint32_t gfxOffset;
    uint32_t verticesOffset;
    uint32_t bonesOffset;
    uint32_t boneVerticesOffset;
    float boneScale;
    uint16_t boneCount;
    uint16_t textureCount;
    BkModelTexture* textures;
} BkModel;

static BkModel models[CACHED_MODEL_COUNT];

static void SetFormat(TextureFormat* format, uint16_t type)
{
    if (type & TEXTURE_CI4) {
        format->format = 2;
        format->size = 0;
    } else if (type & TEXTURE_CI8) {
        format->format = 2;
        format->size = 1;
    } else if (type & TEXTURE_IA8) {
        format->format = 3;
        format->size = 1;
    } else if (type & TEXTURE_RGBA16) {
        format->format = 0;
        format->size = 2;
    } else {
        format->format = 0;
        format->size = 3;
    }
}

static uint32_t GetPaletteSize(uint16_t type)
{
    if (type & TEXTURE_CI4) {
        return 16 * 2;
    }
    return (type & TEXTURE_CI8) ? 256 * 2 : 0;
}

/* Colour-indexed textures carry their RGBA16 palette right before the texels. */
static bool ReadTextures(BkModel* model)
{
    uint32_t listOffset = ReadBigEndian16(model->data + HEADER_TEXTURES);
    if (listOffset == 0) {
        return true;
    }
    model->textureCount = ReadBigEndian16(model->data + listOffset + 4);
    model->textures = calloc(model->textureCount, sizeof(BkModelTexture));
    if (model->textures == NULL) {
        return false;
    }
    uint32_t texelsStart = listOffset + TEXTURE_LIST_HEADER_SIZE + model->textureCount * TEXTURE_RECORD_SIZE;
    for (uint16_t index = 0; index < model->textureCount; index++) {
        const uint8_t* record = model->data + listOffset + TEXTURE_LIST_HEADER_SIZE + index * TEXTURE_RECORD_SIZE;
        uint32_t offset = ReadBigEndian32(record);
        uint16_t type = ReadBigEndian16(record + 4);
        BkModelTexture* texture = &model->textures[index];
        SetFormat(&texture->format, type);
        texture->format.width = record[8];
        texture->format.height = record[9];
        texture->imageOffset = offset + GetPaletteSize(type);
        if (texelsStart + texture->imageOffset + GetTextureByteSize(&texture->format) > model->size) {
            return false;
        }
        texture->palette = GetPaletteSize(type) != 0 ? model->data + texelsStart + offset : NULL;
        texture->pixels = model->data + texelsStart + texture->imageOffset;
    }
    return true;
}

static void FreeModel(BkModel* model)
{
    for (uint16_t index = 0; index < model->textureCount; index++) {
        free(model->textures[index].rgba);
    }
    free(model->textures);
    memset(model, 0, sizeof(*model));
}

static bool ReadModel(BkModel* model, int32_t assetId)
{
    model->assetId = assetId;
    model->data = GetBkAsset(assetId, &model->size);
    if (model->data == NULL || model->size < HEADER_BONE_VERTICES + 4) {
        return false;
    }
    model->geoOffset = ReadBigEndian32(model->data + HEADER_GEO);
    model->gfxOffset = ReadBigEndian32(model->data + HEADER_GFX);
    model->verticesOffset = ReadBigEndian32(model->data + HEADER_VERTICES) + VERTEX_LIST_HEADER_SIZE;
    model->bonesOffset = ReadBigEndian32(model->data + HEADER_BONES);
    model->boneVerticesOffset = ReadBigEndian32(model->data + HEADER_BONE_VERTICES);
    if (model->bonesOffset != 0) {
        model->boneScale = ReadBigEndianFloat(model->data + model->bonesOffset);
        model->boneCount = ReadBigEndian16(model->data + model->bonesOffset + 4);
    }
    return model->geoOffset < model->size && model->gfxOffset < model->size && model->boneCount <= BT_MAX_BONES &&
           ReadTextures(model);
}

static BkModel* GetModel(int32_t assetId)
{
    BkModel* freeSlot = NULL;
    for (int32_t index = 0; index < CACHED_MODEL_COUNT; index++) {
        if (models[index].data != NULL && models[index].assetId == assetId) {
            return &models[index];
        }
        if (models[index].data == NULL && freeSlot == NULL) {
            freeSlot = &models[index];
        }
    }
    if (freeSlot == NULL) {
        LogMessage(BT_LOG_WARNING, "BK model 0x%X: the model cache is full", assetId);
        return NULL;
    }
    if (!ReadModel(freeSlot, assetId)) {
        LogMessage(BT_LOG_WARNING, "BK asset 0x%X is not a model", assetId);
        FreeModel(freeSlot);
        return NULL;
    }
    return freeSlot;
}

void FreeBkModels(void)
{
    for (int32_t index = 0; index < CACHED_MODEL_COUNT; index++) {
        FreeModel(&models[index]);
    }
}

bool IsBkModelId(int32_t modelId)
{
    return modelId >= BT_BK_MODEL_BASE;
}

static void SetIdentity(BkMatrix out)
{
    memset(out, 0, sizeof(BkMatrix));
    for (int32_t index = 0; index < 4; index++) {
        out[index][index] = 1.0f;
    }
}

/* ml's operations go before the current matrix: m = op * m. */
static void PreMultiply(BkMatrix m, BkMatrix op)
{
    BkMatrix result;
    for (int32_t row = 0; row < 4; row++) {
        for (int32_t column = 0; column < 4; column++) {
            result[row][column] = op[row][0] * m[0][column] + op[row][1] * m[1][column] + op[row][2] * m[2][column]
                + op[row][3] * m[3][column];
        }
    }
    memcpy(m, result, sizeof(BkMatrix));
}

static void Translate(BkMatrix m, float x, float y, float z)
{
    BkMatrix op;
    SetIdentity(op);
    op[3][0] = x;
    op[3][1] = y;
    op[3][2] = z;
    PreMultiply(m, op);
}

static void Scale(BkMatrix m, const float scale[3])
{
    BkMatrix op;
    SetIdentity(op);
    op[0][0] = scale[0];
    op[1][1] = scale[1];
    op[2][2] = scale[2];
    PreMultiply(m, op);
}

/* mlMtxRotRoll, mlMtxRotYaw, then mlMtxRotPitch: the pitch ends up applied first. */
static void Rotate(BkMatrix m, float pitch, float yaw, float roll)
{
    float cosX = cosf(pitch * DEGREES_TO_RADIANS);
    float sinX = sinf(pitch * DEGREES_TO_RADIANS);
    float cosY = cosf(yaw * DEGREES_TO_RADIANS);
    float sinY = sinf(yaw * DEGREES_TO_RADIANS);
    float cosZ = cosf(roll * DEGREES_TO_RADIANS);
    float sinZ = sinf(roll * DEGREES_TO_RADIANS);
    BkMatrix rollMatrix = { { cosZ, sinZ, 0, 0 }, { -sinZ, cosZ, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } };
    BkMatrix yawMatrix = { { cosY, 0, -sinY, 0 }, { 0, 1, 0, 0 }, { sinY, 0, cosY, 0 }, { 0, 0, 0, 1 } };
    BkMatrix pitchMatrix = { { 1, 0, 0, 0 }, { 0, cosX, sinX, 0 }, { 0, -sinX, cosX, 0 }, { 0, 0, 0, 1 } };
    PreMultiply(m, rollMatrix);
    PreMultiply(m, yawMatrix);
    PreMultiply(m, pitchMatrix);
}

/* anim_defrag.c's bone walk: the parent's matrix, then the bone's channels about its pivot. */
static void PoseBone(const BkModel* model, uint16_t index, const BkBoneChannels* channels, BtBone* bones)
{
    const uint8_t* record = model->data + model->bonesOffset + BONE_LIST_HEADER_SIZE + index * BONE_RECORD_SIZE;
    BtBone* bone = &bones[index];
    BkMatrix matrix;
    for (int32_t axis = 0; axis < 3; axis++) {
        bone->pivot[axis] = ReadBigEndianFloat(record + axis * 4);
    }
    bone->boneId = (int16_t)ReadBigEndian16(record + 12);
    bone->parentIndex = (int16_t)ReadBigEndian16(record + 14);
    if (bone->parentIndex < 0 || bone->parentIndex >= index) {
        bone->parentIndex = -1;
        SetIdentity(matrix);
    } else {
        memcpy(matrix, bones[bone->parentIndex].matrix, sizeof(BkMatrix));
    }
    bool hasChannels = channels != NULL && bone->boneId >= 0 && bone->boneId < BT_MAX_BONES;
    if (hasChannels) {
        const float* values = channels[bone->boneId].values;
        float k = model->boneScale;
        BkMatrix rotation;
        Translate(matrix, bone->pivot[0] + k * values[6], bone->pivot[1] + k * values[7], bone->pivot[2] + k * values[8]);
        SetIdentity(rotation);
        Rotate(rotation, values[0], values[1], values[2]);
        PreMultiply(matrix, rotation);
        Scale(matrix, values + 3);
        Translate(matrix, -bone->pivot[0], -bone->pivot[1], -bone->pivot[2]);
    }
    memcpy(bone->matrix, matrix, sizeof(BkMatrix));
}

bool BuildBkPose(int32_t modelAssetId, const BkBoneChannels* channels, BtPose* outPose)
{
    const BkModel* model = GetModel(modelAssetId);
    if (model == NULL || model->boneCount == 0) {
        return false;
    }
    outPose->modelId = BT_BK_MODEL_BASE + modelAssetId;
    outPose->skeletonScale = model->boneScale;
    outPose->boneCount = model->boneCount;
    for (uint16_t index = 0; index < model->boneCount; index++) {
        PoseBone(model, index, channels, outPose->bones);
    }
    return true;
}

typedef struct PlacedVertex {
    bool isPlaced;
    float position[3];
} PlacedVertex;

typedef struct CachedVertex {
    bool isLoaded;
    float position[3];
    float uv[2];
    uint8_t color[4];
} CachedVertex;

/*
 * The geo walk and the RSP keep separate matrix stacks: a skinning list pops the RSP's back to the parent bone, so a
 * joint's vertices load under the parent while the walk is still inside the child.
 */
typedef struct MatrixStack {
    const BkMatrix* matrices[MATRIX_STACK_SIZE];
    int32_t depth;
} MatrixStack;

typedef struct Skinner {
    BtMesh* mesh;
    BkModel* model;
    const BkMatrix* bones;
    const uint8_t* selectors;
    MatrixStack walk;
    MatrixStack rsp;
    CachedVertex cache[F3DEX_VERTEX_CACHE_SIZE];
    // The model's vertices its bones place before it is drawn; NULL for the models drawn bone by bone.
    PlacedVertex* placed;
    uint32_t placedCount;
    int32_t texture;
    bool isTextureOn;
    float scaleS;
    float scaleT;
    float tileS;
    float tileT;
    uint32_t tileWrapFlags;
} Skinner;

static const BkMatrix identityMatrix = { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } };

static void PushMatrix(MatrixStack* stack, const BkMatrix* matrix)
{
    if (stack->depth + 1 < MATRIX_STACK_SIZE) {
        stack->matrices[++stack->depth] = matrix;
    }
}

static void PopMatrix(MatrixStack* stack)
{
    if (stack->depth > 0) {
        stack->depth--;
    }
}

static const uint8_t* ReadAt(const Skinner* skinner, uint32_t offset)
{
    return skinner->model->data + offset;
}

static int32_t FindTexture(const BkModel* model, uint32_t imageOffset)
{
    for (uint16_t index = 0; index < model->textureCount; index++) {
        if (model->textures[index].imageOffset == imageOffset) {
            return index;
        }
    }
    return NO_TEXTURE;
}

static bool DecodeModelTexture(BkModelTexture* texture)
{
    if (texture->rgba != NULL) {
        return true;
    }
    size_t texelCount = (size_t)texture->format.width * texture->format.height;
    texture->rgba = malloc(texelCount * 4);
    if (texture->rgba == NULL || !DecodeTexture(&texture->format, texture->pixels, texture->palette, texture->rgba)) {
        free(texture->rgba);
        texture->rgba = NULL;
        return false;
    }
    for (size_t texel = 0; texel < texelCount && !texture->hasTransparentTexels; texel++) {
        texture->hasTransparentTexels = texture->rgba[texel * 4 + 3] < OPAQUE_ALPHA;
    }
    return true;
}

static uint32_t ComputeTriangleFlags(Skinner* skinner, const CachedVertex* corners[3])
{
    uint32_t flags = 0;
    for (int32_t corner = 0; corner < 3; corner++) {
        if (corners[corner]->color[3] < OPAQUE_ALPHA) {
            flags |= BT_MESH_TRANSLUCENT;
        }
    }
    if (skinner->texture == NO_TEXTURE || !skinner->isTextureOn) {
        return flags;
    }
    BkModelTexture* texture = &skinner->model->textures[skinner->texture];
    if (DecodeModelTexture(texture) && texture->hasTransparentTexels) {
        flags |= BT_MESH_ALPHA_TEST;
    }
    if (!texture->hasWrapFlags) {
        texture->wrapFlags = skinner->tileWrapFlags;
        texture->hasWrapFlags = true;
    }
    return flags;
}

static void ComputeFaceNormal(const BtMeshTriangle* triangle, float normal[3])
{
    const float* a = triangle->vertices[0].position;
    const float* b = triangle->vertices[1].position;
    const float* c = triangle->vertices[2].position;
    float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    float ac[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
    normal[0] = ab[1] * ac[2] - ab[2] * ac[1];
    normal[1] = ab[2] * ac[0] - ab[0] * ac[2];
    normal[2] = ab[0] * ac[1] - ab[1] * ac[0];
    float length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    for (int32_t axis = 0; axis < 3; axis++) {
        normal[axis] = length > 0.0f ? normal[axis] / length : 0.0f;
    }
}

static void AddTriangle(Skinner* skinner, int32_t a, int32_t b, int32_t c)
{
    BtMesh* mesh = skinner->mesh;
    const int32_t indices[3] = { a / 2, b / 2, c / 2 };
    const CachedVertex* corners[3];
    for (int32_t corner = 0; corner < 3; corner++) {
        if (indices[corner] >= F3DEX_VERTEX_CACHE_SIZE || !skinner->cache[indices[corner]].isLoaded) {
            return;
        }
        corners[corner] = &skinner->cache[indices[corner]];
    }
    if (mesh->triangleCount >= mesh->capacity) {
        return;
    }
    BtMeshTriangle* triangle = &mesh->triangles[mesh->triangleCount++];
    bool isTextured = skinner->isTextureOn && skinner->texture != NO_TEXTURE;
    const TextureFormat* format = isTextured ? &skinner->model->textures[skinner->texture].format : NULL;
    triangle->textureIndex = isTextured ? skinner->texture : -1;
    triangle->flags = ComputeTriangleFlags(skinner, corners);
    for (int32_t corner = 0; corner < 3; corner++) {
        BtMeshVertex* vertex = &triangle->vertices[corner];
        memcpy(vertex->position, corners[corner]->position, sizeof(vertex->position));
        for (int32_t channel = 0; channel < 4; channel++) {
            vertex->color[channel] = corners[corner]->color[channel] / 255.0f;
        }
        vertex->uv[0] = format != NULL ? corners[corner]->uv[0] / (float)format->width : 0.0f;
        vertex->uv[1] = format != NULL ? corners[corner]->uv[1] / (float)format->height : 0.0f;
    }
    float normal[3];
    ComputeFaceNormal(triangle, normal);
    for (int32_t corner = 0; corner < 3; corner++) {
        memcpy(triangle->vertices[corner].normal, normal, sizeof(normal));
    }
}

static void TransformPoint(const BkMatrix matrix, const float local[3], float out[3])
{
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = local[0] * matrix[0][axis] + local[1] * matrix[1][axis] + local[2] * matrix[2][axis] + matrix[3][axis];
    }
}

static void ReadPoint(const uint8_t* bytes, float out[3])
{
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = (int16_t)ReadBigEndian16(bytes + axis * 2);
    }
}

/* One point pinned to a bone and the vertices that follow it: s16 xyz, u8 bone, u8 count, then their s16 indices. */
static uint32_t PlaceBonePoint(Skinner* skinner, uint32_t offset)
{
    const uint8_t* record = ReadAt(skinner, offset);
    uint8_t bone = record[6];
    uint8_t vertexCount = record[7];
    uint32_t end = offset + BONE_POINT_SIZE + vertexCount * 2u;
    if (bone >= skinner->model->boneCount || end > skinner->model->size) {
        return end;
    }
    float local[3];
    float position[3];
    ReadPoint(record, local);
    TransformPoint(skinner->bones[bone], local, position);
    for (uint8_t index = 0; index < vertexCount; index++) {
        uint16_t vertex = ReadBigEndian16(record + BONE_POINT_SIZE + index * 2);
        if (vertex < skinner->placedCount) {
            skinner->placed[vertex].isPlaced = true;
            memcpy(skinner->placed[vertex].position, position, sizeof(position));
        }
    }
    return end;
}

/* The walrus's display lists carry no bones: its model lists every point's bone apart instead. */
static void PlaceBoneVertices(Skinner* skinner)
{
    const BkModel* model = skinner->model;
    uint32_t offset = model->boneVerticesOffset;
    if (offset == 0 || offset + BONE_VERTICES_HEADER_SIZE > model->size) {
        return;
    }
    skinner->placedCount = (uint32_t)(model->size - model->verticesOffset) / VERTEX_SIZE;
    skinner->placed = calloc(skinner->placedCount, sizeof(PlacedVertex));
    if (skinner->placed == NULL) {
        return;
    }
    uint16_t pointCount = ReadBigEndian16(model->data + offset);
    offset += BONE_VERTICES_HEADER_SIZE;
    for (uint16_t index = 0; index < pointCount && offset + BONE_POINT_SIZE <= model->size; index++) {
        offset = PlaceBonePoint(skinner, offset);
    }
}

static void ReadVertexPosition(const Skinner* skinner, uint32_t vertex, const uint8_t* raw, float out[3])
{
    if (skinner->placed != NULL && vertex < skinner->placedCount && skinner->placed[vertex].isPlaced) {
        memcpy(out, skinner->placed[vertex].position, sizeof(skinner->placed[vertex].position));
        return;
    }
    ReadPoint(raw, out);
}

/* The RSP transforms a vertex when it is loaded, so skinned joints keep vertices loaded under the previous bone. */
static void LoadVertices(Skinner* skinner, int32_t first, int32_t count, uint32_t address)
{
    const BkMatrix* matrix = skinner->rsp.matrices[skinner->rsp.depth];
    uint32_t sourceOffset = skinner->model->verticesOffset + (address & 0xFFFFFF);
    for (int32_t index = 0; index < count && first + index < F3DEX_VERTEX_CACHE_SIZE; index++) {
        if (sourceOffset + (uint32_t)(index + 1) * VERTEX_SIZE > skinner->model->size) {
            return;
        }
        const uint8_t* raw = ReadAt(skinner, sourceOffset + index * VERTEX_SIZE);
        float local[3];
        CachedVertex* cached = &skinner->cache[first + index];
        ReadVertexPosition(skinner, (address & 0xFFFFFF) / VERTEX_SIZE + (uint32_t)index, raw, local);
        TransformPoint(*matrix, local, cached->position);
        cached->uv[0] = (int16_t)ReadBigEndian16(raw + 8) * skinner->scaleS / TEXEL_FRACTION - skinner->tileS;
        cached->uv[1] = (int16_t)ReadBigEndian16(raw + 10) * skinner->scaleT / TEXEL_FRACTION - skinner->tileT;
        memcpy(cached->color, raw + 12, sizeof(cached->color));
        cached->isLoaded = true;
    }
}

static uint32_t ToWrapFlags(uint32_t clampS, uint32_t clampT)
{
    uint32_t flags = 0;
    flags |= (clampS & G_TX_MIRROR) ? BT_TEXTURE_MIRROR_S : 0;
    flags |= (clampS & G_TX_CLAMP) ? BT_TEXTURE_CLAMP_S : 0;
    flags |= (clampT & G_TX_MIRROR) ? BT_TEXTURE_MIRROR_T : 0;
    flags |= (clampT & G_TX_CLAMP) ? BT_TEXTURE_CLAMP_T : 0;
    return flags;
}

static void SetTile(Skinner* skinner, uint32_t word1)
{
    if (((word1 >> 24) & 7) == RENDER_TILE) {
        skinner->tileWrapFlags = ToWrapFlags((word1 >> 8) & 3, (word1 >> 18) & 3);
    }
}

/* Palette loads point before the texels of their texture, so only the texel load matches one. */
static void SetTextureImage(Skinner* skinner, uint32_t word1)
{
    int32_t texture = FindTexture(skinner->model, word1 & 0xFFFFFF);
    if ((word1 >> 24) == TEXTURE_SEGMENT && texture != NO_TEXTURE) {
        skinner->texture = texture;
    }
}

static void SetTexture(Skinner* skinner, bool isOn, uint32_t word1)
{
    skinner->isTextureOn = isOn;
    skinner->scaleS = (word1 >> 16) / TEXTURE_SCALE_ONE;
    skinner->scaleT = (word1 & 0xFFFF) / TEXTURE_SCALE_ONE;
}

static void SetTileSize(Skinner* skinner, uint32_t word0)
{
    skinner->tileS = ((word0 >> 12) & 0xFFF) / 4.0f;
    skinner->tileT = (word0 & 0xFFF) / 4.0f;
}

static void AddTriangleWord(Skinner* skinner, uint32_t word)
{
    AddTriangle(skinner, (word >> 16) & 0xFF, (word >> 8) & 0xFF, word & 0xFF);
}

/* One F3DEX command; false when the list ends there. */
static bool RunF3dexCommand(Skinner* skinner, uint32_t word0, uint32_t word1)
{
    switch (word0 >> 24) {
        case F3DEX_VERTEX:
            LoadVertices(skinner, ((word0 >> 16) & 0xFF) / 2, (word0 >> 10) & 0x3F, word1);
            return true;
        case F3DEX_TRIANGLE_1:
            AddTriangleWord(skinner, word1);
            return true;
        case F3DEX_TRIANGLE_2:
            AddTriangleWord(skinner, word0);
            AddTriangleWord(skinner, word1);
            return true;
        case F3DEX_TEXTURE:
            SetTexture(skinner, (word0 & 0xFF) != 0, word1);
            return true;
        case F3DEX_SET_TEXTURE_IMAGE:
            SetTextureImage(skinner, word1);
            return true;
        case F3DEX_SET_TILE:
            SetTile(skinner, word1);
            return true;
        case F3DEX_SET_TILE_SIZE:
            SetTileSize(skinner, word0);
            return true;
        case F3DEX_POP_MATRIX:
            PopMatrix(&skinner->rsp);
            return true;
        case F3DEX_DISPLAY_LIST:
            return ((word0 >> 16) & 0xFF) == 0;
        case F3DEX_END_DISPLAY_LIST:
            return false;
        default:
            return true;
    }
}

/* Calls into segment 3 reach per-frame material lists the game builds, not geometry. */
static void RunDisplayList(Skinner* skinner, int32_t index)
{
    uint32_t listStart = skinner->model->gfxOffset + GFX_LIST_HEADER_SIZE;
    uint32_t commandCount = ReadBigEndian32(ReadAt(skinner, skinner->model->gfxOffset));
    for (uint32_t at = (uint32_t)index; at < commandCount; at++) {
        if (listStart + (at + 1) * GFX_COMMAND_SIZE > skinner->model->size) {
            return;
        }
        const uint8_t* command = ReadAt(skinner, listStart + at * GFX_COMMAND_SIZE);
        if (!RunF3dexCommand(skinner, ReadBigEndian32(command), ReadBigEndian32(command + 4))) {
            return;
        }
    }
}

static void RunGeo(Skinner* skinner, uint32_t offset, int32_t depth);

static void RunBranch(Skinner* skinner, uint32_t offset, int32_t branch, int32_t depth)
{
    if (branch != 0) {
        RunGeo(skinner, offset + branch, depth + 1);
    }
}

static void RunBone(Skinner* skinner, uint32_t offset, int32_t depth)
{
    uint8_t branch = *ReadAt(skinner, offset + 8);
    int8_t boneIndex = (int8_t)*ReadAt(skinner, offset + 9);
    bool hasBone = boneIndex >= 0 && boneIndex < skinner->model->boneCount;
    if (hasBone) {
        PushMatrix(&skinner->walk, &skinner->bones[boneIndex]);
        PushMatrix(&skinner->rsp, &skinner->bones[boneIndex]);
    }
    RunBranch(skinner, offset, branch, depth);
    if (hasBone) {
        PopMatrix(&skinner->walk);
        PopMatrix(&skinner->rsp);
    }
}

/* modelRender_geoCmd_SKINNING: the first list runs as is, each later one after loading the walk's matrix again. */
static void RunSkinning(Skinner* skinner, uint32_t offset)
{
    uint32_t at = offset + 8;
    RunDisplayList(skinner, (int16_t)ReadBigEndian16(ReadAt(skinner, at)));
    for (at += 2; at + 2 <= skinner->model->size && ReadBigEndian16(ReadAt(skinner, at)) != 0; at += 2) {
        PushMatrix(&skinner->rsp, skinner->walk.matrices[skinner->walk.depth]);
        RunDisplayList(skinner, (int16_t)ReadBigEndian16(ReadAt(skinner, at)));
    }
}

static void RunSelector(Skinner* skinner, uint32_t offset, int32_t depth)
{
    int16_t count = (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 8));
    int16_t index = (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 10));
    int32_t selection = (index > 0 && index < BK_SELECTOR_COUNT) ? (int8_t)skinner->selectors[index] : 0;
    if (selection > 0 && selection <= count) {
        RunBranch(skinner, offset, (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 12 + (selection - 1) * 4)), depth);
        return;
    }
    for (int32_t bits = -selection, branch = 0; selection < 0 && branch < count; bits >>= 1, branch++) {
        if (bits & 1) {
            RunBranch(skinner, offset, (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 12 + branch * 4)), depth);
        }
    }
}

/* The closest level of detail. */
static void RunLod(Skinner* skinner, uint32_t offset, int32_t depth)
{
    float farthest = ReadBigEndianFloat(ReadAt(skinner, offset + 8));
    float nearest = ReadBigEndianFloat(ReadAt(skinner, offset + 12));
    if (nearest < LOD_NEAR_DISTANCE && LOD_NEAR_DISTANCE <= farthest) {
        RunBranch(skinner, offset, (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 0x1C)), depth);
    }
}

static void RunGeoCommand(Skinner* skinner, uint32_t offset, int32_t depth)
{
    uint32_t command = ReadBigEndian32(ReadAt(skinner, offset));
    switch (command) {
        case GEO_BILLBOARD:
        case GEO_CAMERA:
            RunBranch(skinner, offset, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 8)), depth);
            break;
        case GEO_SORT:
            RunBranch(skinner, offset, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 0x22)), depth);
            RunBranch(skinner, offset, (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 0x24)), depth);
            break;
        case GEO_BONE:
            RunBone(skinner, offset, depth);
            break;
        case GEO_LOAD_DL:
            RunDisplayList(skinner, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 8)));
            break;
        case GEO_SKINNING:
            RunSkinning(skinner, offset);
            break;
        case GEO_CALL:
            RunBranch(skinner, offset, (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 8)), depth);
            break;
        case GEO_LOAD_DL_2:
            RunDisplayList(skinner, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 10)));
            break;
        case GEO_LOD:
            RunLod(skinner, offset, depth);
            break;
        case GEO_SELECTOR:
            RunSelector(skinner, offset, depth);
            break;
        case GEO_DRAW_DISTANCE:
            RunBranch(skinner, offset, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 0x14)), depth);
            break;
        case GEO_UNK_E:
            RunBranch(skinner, offset, (int16_t)ReadBigEndian16(ReadAt(skinner, offset + 0x10)), depth);
            break;
        default:
            LogMessage(BT_LOG_DEBUG, "BK model 0x%X: geo command 0x%X skipped", skinner->model->assetId, command);
            break;
    }
}


static void RunGeo(Skinner* skinner, uint32_t offset, int32_t depth)
{
    if (depth > GEO_MAX_DEPTH) {
        return;
    }
    while (offset + 8 <= skinner->model->size) {
        int32_t next = (int32_t)ReadBigEndian32(ReadAt(skinner, offset + 4));
        RunGeoCommand(skinner, offset, depth);
        if (next <= 0) {
            return;
        }
        offset += next;
    }
}

bool BuildBkMesh(int32_t modelAssetId, const BtPose* pose, const uint8_t selectors[BK_SELECTOR_COUNT], BtMesh* outMesh)
{
    static const uint8_t noSelectors[BK_SELECTOR_COUNT];
    BkModel* model = GetModel(modelAssetId);
    outMesh->triangleCount = 0;
    outMesh->modelId = BT_BK_MODEL_BASE + modelAssetId;
    if (model == NULL || outMesh->triangles == NULL) {
        return false;
    }
    BkMatrix* bones = calloc(BT_MAX_BONES, sizeof(BkMatrix));
    if (bones == NULL) {
        return false;
    }
    for (uint16_t index = 0; index < model->boneCount; index++) {
        if (pose != NULL && index < pose->boneCount) {
            memcpy(bones[index], pose->bones[index].matrix, sizeof(BkMatrix));
        } else {
            SetIdentity(bones[index]);
        }
    }
    Skinner skinner = { 0 };
    skinner.mesh = outMesh;
    skinner.model = model;
    skinner.bones = (const BkMatrix*)bones;
    skinner.selectors = selectors != NULL ? selectors : noSelectors;
    skinner.walk.matrices[0] = &identityMatrix;
    skinner.rsp.matrices[0] = &identityMatrix;
    skinner.texture = NO_TEXTURE;
    skinner.scaleS = 1.0f;
    skinner.scaleT = 1.0f;
    PlaceBoneVertices(&skinner);
    RunGeo(&skinner, model->geoOffset, 0);
    free(skinner.placed);
    free(bones);
    return outMesh->triangleCount > 0;
}

uint32_t GetBkModelTextureCount(int32_t modelAssetId)
{
    const BkModel* model = GetModel(modelAssetId);
    return model != NULL ? model->textureCount : 0;
}

bool GetBkModelTexture(int32_t modelAssetId, uint32_t textureIndex, BtTexture* outTexture)
{
    BkModel* model = GetModel(modelAssetId);
    memset(outTexture, 0, sizeof(*outTexture));
    if (model == NULL || textureIndex >= model->textureCount) {
        return false;
    }
    BkModelTexture* texture = &model->textures[textureIndex];
    if (!DecodeModelTexture(texture)) {
        return false;
    }
    outTexture->width = texture->format.width;
    outTexture->height = texture->format.height;
    outTexture->wrapFlags = texture->wrapFlags;
    outTexture->rgba = texture->rgba;
    return true;
}
