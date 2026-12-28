#include "rayman_model.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>

#include "rayman_parts.h"
#include "rayman_rom.h"

#define VERTEX_BUFFER_SLOTS 32
#define VERTICES_PER_BATCH 30
#define MAX_PART_VERTICES 4096
#define MAX_PART_COMMANDS 2048
#define OBJECTS_ENTRY_SIZE 12
#define OBJECTS_ENTRY_SCALE 6
// The fix's engine struct lists the scales an objects table entry may give its object (Raymap's poScales).
#define ENGINE_STRUCT_TYPE 0
#define VECTOR3_ARRAY_TYPE 127
#define ENGINE_OBJECT_SCALES 26
#define ENGINE_OBJECT_SCALE_COUNT 30
#define VISUAL_LIST_ENTRY_SIZE 8
#define ALPHA_TEST_THRESHOLD 0x40
#define GLOW_SIZE 32
#define GLOW_HALF_EXTENT 50
#define SPRITE_HALF_EXTENT 50
#define MAX_FIGURES 24
#define MAX_LOOKS 8
// Game materials 801A and 801B are Rayman's gloves; frame 1 is the gold texture the golden fist chromes them with
// (rayman2-spike/out/enemies/fist_upgrades.md, section 2).
#define GLOVE_MATERIAL_LEFT 0x801A
#define GLOVE_MATERIAL_RIGHT 0x801B
#define GOLD_GLOVE_FRAME 1
#define TEXTURE_ENTRY_SIZE 4
// As many players' chests as keep their own colour at once.
#define MAX_CHESTS 32
#define CHEST_TEXTURE_SIZE 32
// The purple of Rayman's chest: green this share of red at most, blue this share at least; the brightest is this red.
#define PURPLE_GREEN_MAX 0.7f
#define PURPLE_BLUE_MIN 0.7f
#define PURPLE_FULL_LIGHT 110.0f
#define MATERIAL_TEXTURES 12
#define MATERIAL_TEXTURE_COUNT 14
#define NORMAL_UNIT 127.0f
#define ICON_VISIBLE_ALPHA 16
#define ICON_MIN_REACH 4

#define OPCODE_VTX 0x04
#define OPCODE_TRI2 0xB1
#define OPCODE_MODIFY_VTX 0xB2
#define OPCODE_END_DL 0xB8
#define OPCODE_TRI1 0xBF
#define MODIFY_RGBA 0x10
#define MODIFY_ST 0x14

#define TEXTURE_I4 0x1
#define TEXTURE_I8 0x2
#define TEXTURE_TRANSPARENT 0x8
#define TEXTURE_MIRROR_T 0x10
#define TEXTURE_MIRROR_S 0x20
#define TEXTURE_REPEAT_T 0x40
#define TEXTURE_REPEAT_S 0x80
#define TEXTURE_TRANSLUCENT 0x400
#define MATERIAL_BACK_FACES 0x100
#define TEXTURE_INFO_PALETTE 2
#define TEXTURE_INFO_ALPHA 4
#define TEXTURE_INFO_WIDTH 6
#define TEXTURE_INFO_HEIGHT 7
#define TEXTURE_INFO_FLAGS 8
#define GEOMETRY_COLLIDE_VERTICES 8
#define GEOMETRY_VISUAL_LIST 12
#define GEOMETRY_COLLIDE_VERTEX_COUNT 14
#define GEOMETRY_VISUAL_COUNT 18
#define GEOMETRY_VERTEX_COLORS 24
#define GEOMETRY_LOOK_AT 26
#define SPRITE_SCALE_Y 4
#define SPRITE_MATERIAL 8
#define SPRITE_VERTEX 10

#define FAMILY_OBJECTS_TABLE 2
#define STATE_AUTO_NEXT 6
#define STATE_SPEED 16
#define ANIMATION_REFERENCE_ANIM 6

typedef struct RomVertex {
    int16_t position[3];
    int16_t uv[2];
    uint8_t color[4];
} RomVertex;

typedef struct DisplayListBuilder {
    Gfx* commands;
    uint32_t count;
    uint32_t capacity;
    RaymanFigure* owner;
    // Every material blended, so a faded figure lets the scene show through its opaque parts too.
    bool isFading;
    bool hasGoldenGloves;
    const uint32_t* chestTexels;
    // The part is drawn mirrored, which turns its triangles inside out unless they are wound the other way.
    bool isMirrored;
} DisplayListBuilder;

typedef struct FigureSprite {
    // Centre in the part's own space, in Rayman 2 metres.
    float centre[3];
    float halfWidth;
    float halfHeight;
    bool isTranslucent;
    Gfx* displayList;
} FigureSprite;

// How a geometric object turns to the camera (Raymap's LookAtMode). Such objects are flat in their own Y-Z plane, so
// their X axis is the one turned toward the viewer.
typedef enum LookAtMode {
    LOOK_AT_NONE,
    LOOK_AT_VIEW,
    LOOK_AT_CAMERA_YAW,
    LOOK_AT_VIEW_ALIGNED,
    LOOK_AT_CAMERA,
} LookAtMode;

typedef struct BodyPart {
    Gfx* displayList;
    Gfx* fadingDisplayList;
    float scale;
    // The objects table's scale: Rayman's left hands and shoes are his right ones mirrored by (-1, 1, 1).
    float objectScale[3];
    LookAtMode lookAtMode;
    FigureSprite* sprites;
    uint32_t spriteCount;
} BodyPart;

typedef struct PartMaterial {
    const void* texels;
    const void* palette;
    uint8_t format;
    uint8_t size;
    uint16_t width;
    uint16_t height;
    uint16_t textureFlags;
    uint16_t materialFlags;
    bool hasTexture;
    bool isTranslucent;
} PartMaterial;

struct RaymanFigure {
    BodyPart* parts;
    uint32_t partCount;
    RaymanFigureState* states;
    uint32_t stateCount;
    void** allocations;
    uint32_t allocationCount;
    uint32_t allocationCapacity;
};

typedef struct CachedFigure {
    int32_t level;
    uint16_t family;
    uint16_t objectsTable;
    RaymanFigure* figure;
    uint32_t references;
    bool isUsed;
} CachedFigure;

// A texture with a separate I4 alpha map, merged into RGBA32 once and kept for good: the renderer caches texels by
// address, so these are never freed and reused.
typedef struct CombinedTexture {
    uint32_t infoOffset;
    uint8_t* texels;
} CombinedTexture;

typedef struct ElementGeometry {
    RomVertex* vertices;
    uint32_t vertexCount;
    uint16_t (*triangles)[3];
    uint32_t triangleCount;
} ElementGeometry;

typedef struct FigureBuild {
    RaymanFigure* figure;
    ElementGeometry geometry;
    bool hasSprites;
    bool hasGoldenGloves;
    // The painted chest texture; with it only the parts that wear it are built.
    const uint32_t* chestTexels;
} FigureBuild;

// Rayman's torso objects over a chest texture of their own, repainted in place when another player takes the slot.
typedef struct PaintedChest {
    RaymanFigure figure;
    Color_RGB8 color;
    uint32_t lastFrame;
    bool isBuilt;
    uint32_t texels[CHEST_TEXTURE_SIZE * CHEST_TEXTURE_SIZE];
} PaintedChest;

// A camera-facing sprite unfolded from its quarter texture. One RGBA32 texel per word: the renderer reads an odd
// texture address as a segmented one.
typedef struct GlowStorage {
    RaymanGlow glow;
    uint32_t texels[GLOW_SIZE * GLOW_SIZE];
    Vtx vertices[4];
    Gfx displayList[24];
} GlowStorage;

typedef struct CachedLook {
    uint16_t index;
    bool isMaterial;
    bool isTried;
    GlowStorage storage;
} CachedLook;

typedef struct DrawPlacement {
    PlayState* play;
    Vec3f position;
    int16_t yaw;
    float size;
    Gfx** displayList;
    bool isFading;
} DrawPlacement;

static RaymanFigure sRayman;
static RaymanFigure sGoldenRayman;
static bool sIsLoaded;
static bool sIsGoldenLoaded;
static PaintedChest sChests[MAX_CHESTS];
static PartMaterial sChestMaterial;
static CachedFigure sFigures[MAX_FIGURES];
static CombinedTexture* sCombinedTextures;
static uint32_t sCombinedTextureCount;
static CachedLook sLooks[MAX_LOOKS];

static const uint8_t* At(uint32_t offset) {
    return RaymanRom_GetData() + offset;
}

static bool KeepAllocation(RaymanFigure* figure, void* memory) {
    if (figure->allocationCount == figure->allocationCapacity) {
        const uint32_t capacity = (figure->allocationCapacity == 0) ? 32 : figure->allocationCapacity * 2;
        void** grown = realloc(figure->allocations, capacity * sizeof(void*));

        if (grown == NULL) {
            free(memory);
            return false;
        }
        figure->allocations = grown;
        figure->allocationCapacity = capacity;
    }
    figure->allocations[figure->allocationCount++] = memory;
    return true;
}

// Everything a figure owns is listed on it, so an evicted figure frees in one sweep.
static void* AllocateOwned(RaymanFigure* figure, size_t size) {
    void* memory = calloc(1, size > 0 ? size : 1);

    if (memory == NULL || !KeepAllocation(figure, memory)) {
        return NULL;
    }
    return memory;
}

static void FreeFigure(RaymanFigure* figure) {
    for (uint32_t index = 0; index < figure->allocationCount; index++) {
        free(figure->allocations[index]);
    }
    free(figure->allocations);
    free(figure);
}

static Gfx* NextCommand(DisplayListBuilder* builder) {
    if (builder->count == builder->capacity) {
        const uint32_t capacity = (builder->capacity == 0) ? 256 : builder->capacity * 2;
        Gfx* grown = realloc(builder->commands, capacity * sizeof(Gfx));

        if (grown == NULL) {
            return NULL;
        }
        builder->commands = grown;
        builder->capacity = capacity;
    }
    return &builder->commands[builder->count++];
}

// Every gbi macro writes into the slot handed out here; a builder that ran out of memory writes into a scratch slot.
static Gfx* Emit(DisplayListBuilder* builder) {
    static Gfx sScratch;
    Gfx* slot = NextCommand(builder);

    return (slot != NULL) ? slot : &sScratch;
}

static Gfx* FinishDisplayList(DisplayListBuilder* builder) {
    gDPPipeSync(Emit(builder));
    gSPEndDisplayList(Emit(builder));
    return KeepAllocation(builder->owner, builder->commands) ? builder->commands : NULL;
}

static uint8_t CountMaskBits(uint32_t size) {
    uint8_t bits = 0;

    while ((1u << (bits + 1)) <= size) {
        bits++;
    }
    return bits;
}

static uint32_t GetClampMode(uint16_t flags, uint16_t mirrorFlag, uint16_t repeatFlag) {
    if (flags & mirrorFlag) {
        return G_TX_MIRROR | G_TX_WRAP;
    }
    return (flags & repeatFlag) ? G_TX_WRAP : G_TX_CLAMP;
}

static void UnpackRgba5551(uint16_t texel, uint8_t* rgba) {
    rgba[0] = (uint8_t)(((texel >> 11) & 0x1F) * 255 / 31);
    rgba[1] = (uint8_t)(((texel >> 6) & 0x1F) * 255 / 31);
    rgba[2] = (uint8_t)(((texel >> 1) & 0x1F) * 255 / 31);
    rgba[3] = (texel & 1) ? 255 : 0;
}

static void DecodeTexel(const PartMaterial* material, uint32_t index, uint8_t* rgba) {
    const uint8_t* texels = material->texels;

    if (texels == NULL) {
        memset(rgba, 0xFF, 4);
        return;
    }
    if (material->size == G_IM_SIZ_32b) {
        memcpy(rgba, texels + index * 4, 4);
        return;
    }
    if (material->size == G_IM_SIZ_16b) {
        UnpackRgba5551(Rayman_ReadU16(texels + index * 2), rgba);
        return;
    }

    const bool isFourBit = material->size == G_IM_SIZ_4b;
    const uint32_t value = isFourBit ? ((texels[index / 2] >> ((index & 1) ? 0 : 4)) & 0xF) : texels[index];

    if (material->format == G_IM_FMT_CI) {
        UnpackRgba5551(Rayman_ReadU16((const uint8_t*)material->palette + value * 2), rgba);
        return;
    }
    memset(rgba, isFourBit ? value * 17 : value, 3);
    rgba[3] = 255;
}

static const uint8_t* CombineAlpha(const PartMaterial* main, uint32_t infoOffset, const uint8_t* alpha) {
    for (uint32_t index = 0; index < sCombinedTextureCount; index++) {
        if (sCombinedTextures[index].infoOffset == infoOffset) {
            return sCombinedTextures[index].texels;
        }
    }

    const uint32_t texelCount = (uint32_t)main->width * main->height;
    CombinedTexture* grown = realloc(sCombinedTextures, (sCombinedTextureCount + 1) * sizeof(CombinedTexture));
    uint8_t* texels = malloc(texelCount * 4);

    if (grown == NULL || texels == NULL) {
        free(texels);
        sCombinedTextures = (grown != NULL) ? grown : sCombinedTextures;
        return NULL;
    }
    sCombinedTextures = grown;
    for (uint32_t index = 0; index < texelCount; index++) {
        DecodeTexel(main, index, texels + index * 4);
        texels[index * 4 + 3] = (uint8_t)(((alpha[index / 2] >> ((index & 1) ? 0 : 4)) & 0xF) * 17);
    }
    sCombinedTextures[sCombinedTextureCount++] = (CombinedTexture){ infoOffset, texels };
    return texels;
}

static void ReadMainTexture(uint16_t textureIndex, uint16_t paletteIndex, PartMaterial* material) {
    uint32_t tableIndex = textureIndex;

    if (material->textureFlags & TEXTURE_I4) {
        material->size = G_IM_SIZ_4b;
    } else if (material->textureFlags & TEXTURE_I8) {
        material->size = G_IM_SIZ_8b;
        tableIndex += RaymanRom_GetI8TableStart();
    } else {
        material->size = G_IM_SIZ_16b;
        tableIndex += RaymanRom_GetRgbaTableStart();
    }

    const uint32_t texelOffset = RaymanRom_GetTexturePointer(tableIndex & 0xFFFF);
    const uint32_t paletteOffset = (paletteIndex != RAYMAN_NO_INDEX)
                                       ? RaymanRom_FindAnywhere(RAYMAN_TYPE_PALETTE, paletteIndex)
                                       : RAYMAN_NOT_FOUND;

    if (material->size == G_IM_SIZ_16b) {
        material->format = G_IM_FMT_RGBA;
    } else {
        material->format = (paletteOffset != RAYMAN_NOT_FOUND) ? G_IM_FMT_CI : G_IM_FMT_I;
    }
    material->palette = (paletteOffset != RAYMAN_NOT_FOUND) ? At(paletteOffset) : NULL;
    material->texels = (texelOffset != RAYMAN_NOT_FOUND) ? At(texelOffset) : NULL;
    material->hasTexture = material->texels != NULL;
}

// The texture's alpha comes from a second I4 map, indexed straight into the texture pointer table.
static void ApplyAlphaTexture(uint32_t infoOffset, uint16_t alphaIndex, PartMaterial* material) {
    const uint32_t alphaOffset = RaymanRom_GetTexturePointer(alphaIndex);
    const uint8_t* combined =
        (alphaOffset != RAYMAN_NOT_FOUND) ? CombineAlpha(material, infoOffset, At(alphaOffset)) : NULL;

    if (combined == NULL) {
        return;
    }
    material->texels = combined;
    material->palette = NULL;
    material->format = G_IM_FMT_RGBA;
    material->size = G_IM_SIZ_32b;
    material->hasTexture = true;
    material->isTranslucent = true;
}

static uint32_t FindTextureInfo(uint32_t materialOffset, uint16_t frame) {
    const uint32_t texturesOffset =
        RaymanRom_Find(RAYMAN_TYPE_VISUAL_MATERIAL_TEXTURES, Rayman_ReadU16(At(materialOffset + MATERIAL_TEXTURES)));
    const uint32_t refOffset =
        (texturesOffset != RAYMAN_NOT_FOUND)
            ? RaymanRom_Find(RAYMAN_TYPE_TEXTURE_INFO_REF, Rayman_ReadU16(At(texturesOffset + frame * TEXTURE_ENTRY_SIZE)))
            : RAYMAN_NOT_FOUND;

    return (refOffset != RAYMAN_NOT_FOUND) ? RaymanRom_Find(RAYMAN_TYPE_TEXTURE_INFO, Rayman_ReadU16(At(refOffset)))
                                           : RAYMAN_NOT_FOUND;
}

// A material animates through its texture frames; the frame past its last falls back to the first.
static bool ReadMaterialFrame(uint16_t materialIndex, uint16_t frame, PartMaterial* material) {
    const uint32_t materialOffset = RaymanRom_Find(RAYMAN_TYPE_VISUAL_MATERIAL, materialIndex);

    *material = (PartMaterial){ 0 };
    if (materialOffset == RAYMAN_NOT_FOUND) {
        return false;
    }
    material->materialFlags = Rayman_ReadU16(At(materialOffset + 18));

    const uint16_t textureCount = Rayman_ReadU16(At(materialOffset + MATERIAL_TEXTURE_COUNT));

    if (textureCount == 0) {
        return true;
    }

    const uint32_t infoOffset = FindTextureInfo(materialOffset, (frame < textureCount) ? frame : 0);

    if (infoOffset == RAYMAN_NOT_FOUND) {
        return true;
    }

    const uint16_t textureIndex = Rayman_ReadU16(At(infoOffset));
    const uint16_t alphaIndex = Rayman_ReadU16(At(infoOffset + TEXTURE_INFO_ALPHA));

    material->width = 1 << At(infoOffset + TEXTURE_INFO_WIDTH)[0];
    material->height = 1 << At(infoOffset + TEXTURE_INFO_HEIGHT)[0];
    material->textureFlags = Rayman_ReadU16(At(infoOffset + TEXTURE_INFO_FLAGS));
    material->isTranslucent = (material->textureFlags & TEXTURE_TRANSLUCENT) != 0;
    if (textureIndex != RAYMAN_NO_INDEX) {
        ReadMainTexture(textureIndex, Rayman_ReadU16(At(infoOffset + TEXTURE_INFO_PALETTE)), material);
    }
    if (alphaIndex != RAYMAN_NO_INDEX) {
        ApplyAlphaTexture(infoOffset, alphaIndex, material);
    }
    return true;
}

static bool ReadMaterial(uint16_t materialIndex, PartMaterial* material) {
    return ReadMaterialFrame(materialIndex, 0, material);
}

static void EmitTextureLoad(DisplayListBuilder* builder, const PartMaterial* material) {
    const void* texels = material->texels;
    const uint32_t clampS = GetClampMode(material->textureFlags, TEXTURE_MIRROR_S, TEXTURE_REPEAT_S);
    const uint32_t clampT = GetClampMode(material->textureFlags, TEXTURE_MIRROR_T, TEXTURE_REPEAT_T);
    const uint8_t maskS = CountMaskBits(material->width);
    const uint8_t maskT = CountMaskBits(material->height);

    if (material->format == G_IM_FMT_CI) {
        gDPSetTextureLUT(Emit(builder), G_TT_RGBA16);
        if (material->size == G_IM_SIZ_4b) {
            gDPLoadTLUT_pal16(Emit(builder), 0, material->palette);
        } else {
            gDPLoadTLUT_pal256(Emit(builder), material->palette);
        }
    } else {
        gDPSetTextureLUT(Emit(builder), G_TT_NONE);
    }
    switch (material->size) {
        case G_IM_SIZ_4b:
            gDPLoadTextureBlock_4b(Emit(builder), texels, material->format, material->width, material->height, 0,
                                   clampS, clampT, maskS, maskT, G_TX_NOLOD, G_TX_NOLOD);
            break;
        case G_IM_SIZ_8b:
            gDPLoadTextureBlock(Emit(builder), texels, material->format, G_IM_SIZ_8b, material->width, material->height,
                                0, clampS, clampT, maskS, maskT, G_TX_NOLOD, G_TX_NOLOD);
            break;
        case G_IM_SIZ_32b:
            gDPLoadTextureBlock(Emit(builder), texels, G_IM_FMT_RGBA, G_IM_SIZ_32b, material->width, material->height,
                                0, clampS, clampT, maskS, maskT, G_TX_NOLOD, G_TX_NOLOD);
            break;
        default:
            gDPLoadTextureBlock(Emit(builder), texels, G_IM_FMT_RGBA, G_IM_SIZ_16b, material->width, material->height,
                                0, clampS, clampT, maskS, maskT, G_TX_NOLOD, G_TX_NOLOD);
            break;
    }
}

static void EmitRenderMode(DisplayListBuilder* builder, const PartMaterial* material) {
    if (builder->isFading && (material->textureFlags & TEXTURE_TRANSPARENT)) {
        gDPSetRenderMode(Emit(builder), G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        gDPSetAlphaCompare(Emit(builder), G_AC_THRESHOLD);
        gDPSetBlendColor(Emit(builder), 0, 0, 0, ALPHA_TEST_THRESHOLD);
    } else if (material->isTranslucent || builder->isFading) {
        gDPSetRenderMode(Emit(builder), G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        gDPSetAlphaCompare(Emit(builder), G_AC_NONE);
    } else if (material->textureFlags & TEXTURE_TRANSPARENT) {
        gDPSetRenderMode(Emit(builder), G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
        gDPSetAlphaCompare(Emit(builder), G_AC_THRESHOLD);
        gDPSetBlendColor(Emit(builder), 0, 0, 0, ALPHA_TEST_THRESHOLD);
    } else {
        gDPSetRenderMode(Emit(builder), G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        gDPSetAlphaCompare(Emit(builder), G_AC_NONE);
    }
}

// Sprites face the camera, so they are never culled and never lit.
static void EmitMaterial(DisplayListBuilder* builder, const PartMaterial* material, bool isLit, bool isSprite) {
    const bool isCulled = !isSprite && !(material->materialFlags & MATERIAL_BACK_FACES);

    gDPPipeSync(Emit(builder));
    gSPClearGeometryMode(Emit(builder), G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode(Emit(builder), G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH | (isLit ? G_LIGHTING : 0) |
                                          (isCulled ? G_CULL_BACK : 0));
    EmitRenderMode(builder, material);
    if (!material->hasTexture) {
        gSPTexture(Emit(builder), 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineLERP(Emit(builder), 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE, 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE);
        return;
    }
    gSPTexture(Emit(builder), 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    EmitTextureLoad(builder, material);
    gDPSetCombineLERP(Emit(builder), TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0,
                      PRIMITIVE, 0);
}

static RomVertex ReadRomVertex(const uint8_t* bytes) {
    RomVertex vertex;

    for (int32_t axis = 0; axis < 3; axis++) {
        vertex.position[axis] = Rayman_ReadS16(bytes + axis * 2);
    }
    vertex.uv[0] = Rayman_ReadS16(bytes + 8);
    vertex.uv[1] = Rayman_ReadS16(bytes + 10);
    memcpy(vertex.color, bytes + 12, 4);
    return vertex;
}

static void WriteVtx(Vtx* out, const RomVertex* vertex) {
    for (int32_t axis = 0; axis < 3; axis++) {
        out->v.ob[axis] = vertex->position[axis];
    }
    out->v.flag = 0;
    out->v.tc[0] = vertex->uv[0];
    out->v.tc[1] = vertex->uv[1];
    memcpy(out->v.cn, vertex->color, 4);
}

static uint32_t AddVertex(ElementGeometry* geometry, RomVertex vertex) {
    if (geometry->vertexCount == MAX_PART_VERTICES) {
        return geometry->vertexCount - 1;
    }
    geometry->vertices[geometry->vertexCount] = vertex;
    return geometry->vertexCount++;
}

static void AddTriangle(ElementGeometry* geometry, const uint32_t* slots, uint32_t a, uint32_t b, uint32_t c) {
    if (geometry->triangleCount == MAX_PART_COMMANDS * 2) {
        return;
    }
    geometry->triangles[geometry->triangleCount][0] = (uint16_t)slots[a & 0x1F];
    geometry->triangles[geometry->triangleCount][1] = (uint16_t)slots[b & 0x1F];
    geometry->triangles[geometry->triangleCount][2] = (uint16_t)slots[c & 0x1F];
    geometry->triangleCount++;
}

static void ApplyModifyVertex(ElementGeometry* geometry, uint32_t* slots, uint32_t high, uint32_t low) {
    const uint32_t slot = ((high >> 1) & 0x7FFF) & 0x1F;
    RomVertex vertex = geometry->vertices[slots[slot]];

    if (((high >> 16) & 0xFF) == MODIFY_RGBA) {
        vertex.color[0] = (uint8_t)(low >> 24);
        vertex.color[1] = (uint8_t)(low >> 16);
        vertex.color[2] = (uint8_t)(low >> 8);
        vertex.color[3] = (uint8_t)low;
    } else if (((high >> 16) & 0xFF) == MODIFY_ST) {
        vertex.uv[0] = (int16_t)(low >> 16);
        vertex.uv[1] = (int16_t)(low & 0xFFFF);
    }
    slots[slot] = AddVertex(geometry, vertex);
}

// Replays the element's F3DEX (GBI1) list the way the RSP would, into a plain triangle list.
static void ReplayCommands(const uint8_t* commands, uint32_t commandCount, const uint8_t* vertices,
                           uint32_t vertexCount, ElementGeometry* geometry) {
    uint32_t slots[VERTEX_BUFFER_SLOTS] = { 0 };

    for (uint32_t index = 0; index < MIN(vertexCount, VERTEX_BUFFER_SLOTS); index++) {
        slots[index] = AddVertex(geometry, ReadRomVertex(vertices + index * 16));
    }
    for (uint32_t index = 0; index < commandCount; index++) {
        const uint32_t high = Rayman_ReadU32(commands + index * 8);
        const uint32_t low = Rayman_ReadU32(commands + index * 8 + 4);

        switch (high >> 24) {
            case OPCODE_VTX: {
                const uint32_t first = (high >> 17) & 0x7F;
                const uint32_t count = (high >> 10) & 0x3F;
                const uint32_t start = (low & 0xFFFFFF) / 16;

                for (uint32_t loaded = 0; loaded < count && start + loaded < vertexCount; loaded++) {
                    slots[(first + loaded) & 0x1F] =
                        AddVertex(geometry, ReadRomVertex(vertices + (start + loaded) * 16));
                }
                break;
            }
            case OPCODE_MODIFY_VTX:
                ApplyModifyVertex(geometry, slots, high, low);
                break;
            case OPCODE_TRI1:
                AddTriangle(geometry, slots, (low >> 17) & 0x7F, (low >> 9) & 0x7F, (low >> 1) & 0x7F);
                break;
            case OPCODE_TRI2:
                AddTriangle(geometry, slots, (low >> 17) & 0x7F, (low >> 9) & 0x7F, (low >> 1) & 0x7F);
                AddTriangle(geometry, slots, (high >> 17) & 0x7F, (high >> 9) & 0x7F, (high >> 1) & 0x7F);
                break;
            case OPCODE_END_DL:
                return;
            default:
                break;
        }
    }
}

static void EmitTriangles(DisplayListBuilder* builder, const ElementGeometry* geometry) {
    for (uint32_t first = 0; first < geometry->triangleCount; first += VERTICES_PER_BATCH / 3) {
        const uint32_t count = MIN(VERTICES_PER_BATCH / 3, geometry->triangleCount - first);
        Vtx* batch = AllocateOwned(builder->owner, count * 3 * sizeof(Vtx));

        if (batch == NULL) {
            return;
        }
        for (uint32_t triangle = 0; triangle < count; triangle++) {
            for (int32_t corner = 0; corner < 3; corner++) {
                WriteVtx(&batch[triangle * 3 + corner],
                         &geometry->vertices[geometry->triangles[first + triangle][corner]]);
            }
        }
        gSPVertex(Emit(builder), (uintptr_t)batch, count * 3, 0);
        for (uint32_t triangle = 0; triangle < count; triangle++) {
            const uint32_t second = builder->isMirrored ? 2 : 1;

            gSP1Triangle(Emit(builder), triangle * 3, triangle * 3 + second, triangle * 3 + 3 - second, 0);
        }
    }
}

static bool IsGloveMaterial(uint16_t materialIndex) {
    return materialIndex == GLOVE_MATERIAL_LEFT || materialIndex == GLOVE_MATERIAL_RIGHT;
}

// Rayman 2 chromes the gold gloves: their texture follows the surface normal, not the glove's own UVs. Unlit
// geometry carries colours instead of normals, so its UVs are only stretched over the larger gold texture.
static void MapChrome(ElementGeometry* geometry, uint16_t materialIndex, const PartMaterial* gold, bool isLit) {
    PartMaterial silver;

    ReadMaterial(materialIndex, &silver);
    for (uint32_t index = 0; index < geometry->vertexCount; index++) {
        RomVertex* vertex = &geometry->vertices[index];

        if (!isLit) {
            vertex->uv[0] = (int16_t)(vertex->uv[0] * gold->width / MAX(silver.width, 1));
            vertex->uv[1] = (int16_t)(vertex->uv[1] * gold->height / MAX(silver.height, 1));
            continue;
        }

        const float normalX = (int8_t)vertex->color[0] / NORMAL_UNIT;
        const float normalY = (int8_t)vertex->color[1] / NORMAL_UNIT;

        vertex->uv[0] = (int16_t)((0.5f + 0.5f * normalX) * (gold->width << 5));
        vertex->uv[1] = (int16_t)((0.5f - 0.5f * normalY) * (gold->height << 5));
    }
}

static bool IsChestTexture(const PartMaterial* material) {
    return material->hasTexture && material->width == CHEST_TEXTURE_SIZE && material->height == CHEST_TEXTURE_SIZE;
}

// Keeps the original at hand for the repaints of this chest.
static void WearPaintedChest(const uint32_t* texels, PartMaterial* material) {
    sChestMaterial = *material;
    material->texels = texels;
    material->palette = NULL;
    material->format = G_IM_FMT_RGBA;
    material->size = G_IM_SIZ_32b;
}

static void BuildElement(DisplayListBuilder* builder, uint16_t elementIndex, bool isLit, ElementGeometry* geometry) {
    const uint32_t element = RaymanRom_Find(RAYMAN_TYPE_ELEMENT_TRIANGLES, elementIndex);

    if (element == RAYMAN_NOT_FOUND) {
        return;
    }

    const uint32_t commands = RaymanRom_Find(RAYMAN_TYPE_TRIANGLES_DATA, Rayman_ReadU16(At(element + 2)));
    const uint32_t vertices = RaymanRom_Find(RAYMAN_TYPE_VERTEX_ARRAY, Rayman_ReadU16(At(element + 4)));
    const uint32_t commandCount = MIN(Rayman_ReadU16(At(element + 6)) / 8u, MAX_PART_COMMANDS);
    const uint32_t vertexCount = Rayman_ReadU16(At(element + 8)) / 16u;
    const uint16_t materialIndex = Rayman_ReadU16(At(element));
    const bool isGoldGlove = builder->hasGoldenGloves && IsGloveMaterial(materialIndex);
    PartMaterial material;

    if (commands == RAYMAN_NOT_FOUND || vertices == RAYMAN_NOT_FOUND) {
        return;
    }
    ReadMaterialFrame(materialIndex, isGoldGlove ? GOLD_GLOVE_FRAME : 0, &material);
    geometry->vertexCount = 0;
    geometry->triangleCount = 0;
    ReplayCommands(At(commands), commandCount, At(vertices), vertexCount, geometry);
    if (isGoldGlove) {
        MapChrome(geometry, materialIndex, &material, isLit);
    }
    if (builder->chestTexels != NULL && IsChestTexture(&material)) {
        WearPaintedChest(builder->chestTexels, &material);
    }
    EmitMaterial(builder, &material, isLit, false);
    EmitTriangles(builder, geometry);
}

static void WriteSpriteCorner(Vtx* vertex, int32_t side, int32_t rise, int16_t s, int16_t t) {
    vertex->v.ob[0] = (int16_t)(side * SPRITE_HALF_EXTENT);
    vertex->v.ob[1] = (int16_t)(rise * SPRITE_HALF_EXTENT);
    vertex->v.ob[2] = 0;
    vertex->v.flag = 0;
    vertex->v.tc[0] = s;
    vertex->v.tc[1] = t;
    memset(vertex->v.cn, 0xFF, 4);
}

// A mirrored sprite texture holds half the picture and the quad spans it twice. Rows run down the quad as on the
// cartridge (the emulator shows the bomb's sphere so), first row at the top edge, or at the centre when mirrored.
static Gfx* BuildSpriteDisplayList(RaymanFigure* figure, const PartMaterial* material) {
    DisplayListBuilder builder = { 0 };
    Vtx* corners = AllocateOwned(figure, 4 * sizeof(Vtx));
    const int16_t right = (int16_t)(((material->textureFlags & TEXTURE_MIRROR_S) ? 2 : 1) * material->width << 5);
    const int16_t top = (int16_t)((material->textureFlags & TEXTURE_MIRROR_T) ? -(material->height << 5) : 0);
    const int16_t bottom = (int16_t)(material->height << 5);

    if (corners == NULL) {
        return NULL;
    }
    builder.owner = figure;
    WriteSpriteCorner(&corners[0], -1, -1, 0, bottom);
    WriteSpriteCorner(&corners[1], 1, -1, right, bottom);
    WriteSpriteCorner(&corners[2], 1, 1, right, top);
    WriteSpriteCorner(&corners[3], -1, 1, 0, top);
    gDPPipeSync(Emit(&builder));
    gDPSetCycleType(Emit(&builder), G_CYC_1CYCLE);
    gDPSetTexturePersp(Emit(&builder), G_TP_PERSP);
    gDPSetTextureFilter(Emit(&builder), G_TF_BILERP);
    EmitMaterial(&builder, material, false, true);
    gSPVertex(Emit(&builder), (uintptr_t)corners, 4, 0);
    gSP2Triangles(Emit(&builder), 0, 1, 2, 0, 0, 2, 3, 0);
    return FinishDisplayList(&builder);
}

static bool BuildSprite(RaymanFigure* figure, uint16_t spriteIndex, uint32_t object, FigureSprite* sprite) {
    const uint32_t element = RaymanRom_Find(RAYMAN_TYPE_ELEMENT_SPRITES, spriteIndex);
    const float scaleFactor = Rayman_ReadF32(At(object));
    const float toMetres = (scaleFactor != 0.0f) ? 1.0f / scaleFactor : 1.0f;
    PartMaterial material;

    if (element == RAYMAN_NOT_FOUND || !ReadMaterial(Rayman_ReadU16(At(element + SPRITE_MATERIAL)), &material)) {
        return false;
    }

    const uint16_t vertex = Rayman_ReadU16(At(element + SPRITE_VERTEX));
    const uint32_t vertices =
        RaymanRom_Find(RAYMAN_TYPE_COMPRESSED_VECTORS, Rayman_ReadU16(At(object + GEOMETRY_COLLIDE_VERTICES)));

    *sprite = (FigureSprite){ 0 };
    if (vertices != RAYMAN_NOT_FOUND && vertex < Rayman_ReadU16(At(object + GEOMETRY_COLLIDE_VERTEX_COUNT))) {
        for (int32_t axis = 0; axis < 3; axis++) {
            sprite->centre[axis] = Rayman_ReadS16(At(vertices + vertex * 6 + axis * 2)) * toMetres;
        }
    }
    sprite->halfWidth = Rayman_ReadF32(At(element)) * 0.5f;
    sprite->halfHeight = Rayman_ReadF32(At(element + SPRITE_SCALE_Y)) * 0.5f;
    sprite->isTranslucent = material.isTranslucent;
    sprite->displayList = BuildSpriteDisplayList(figure, &material);
    return sprite->displayList != NULL;
}

static uint32_t CountSprites(uint32_t list, uint16_t elementCount) {
    uint32_t count = 0;

    for (uint16_t index = 0; index < elementCount; index++) {
        if (Rayman_ReadU16(At(list + index * VISUAL_LIST_ENTRY_SIZE + 2)) == RAYMAN_TYPE_ELEMENT_SPRITES) {
            count++;
        }
    }
    return count;
}

static void BuildPartSprites(FigureBuild* build, uint32_t object, uint32_t list, BodyPart* part) {
    const uint16_t elementCount = Rayman_ReadU16(At(object + GEOMETRY_VISUAL_COUNT));
    const uint32_t spriteCount = CountSprites(list, elementCount);

    if (spriteCount == 0) {
        return;
    }
    part->sprites = AllocateOwned(build->figure, spriteCount * sizeof(FigureSprite));
    if (part->sprites == NULL) {
        return;
    }
    for (uint16_t index = 0; index < elementCount; index++) {
        const uint8_t* entry = At(list + index * VISUAL_LIST_ENTRY_SIZE);

        if (Rayman_ReadU16(entry + 2) != RAYMAN_TYPE_ELEMENT_SPRITES) {
            continue;
        }
        if (BuildSprite(build->figure, Rayman_ReadU16(entry), object, &part->sprites[part->spriteCount])) {
            part->spriteCount++;
        }
    }
}

static bool IsMirrored(const BodyPart* part) {
    return part->objectScale[0] * part->objectScale[1] * part->objectScale[2] < 0.0f;
}

static Gfx* BuildTriangleList(FigureBuild* build, uint32_t object, uint32_t list, const BodyPart* part, bool isFading) {
    const bool isLit = Rayman_ReadU16(At(object + GEOMETRY_VERTEX_COLORS)) == 0;
    const uint16_t elementCount = Rayman_ReadU16(At(object + GEOMETRY_VISUAL_COUNT));
    DisplayListBuilder builder = { 0 };
    bool hasTriangles = false;

    builder.owner = build->figure;
    builder.isFading = isFading;
    builder.hasGoldenGloves = build->hasGoldenGloves;
    builder.chestTexels = build->chestTexels;
    builder.isMirrored = IsMirrored(part);
    for (uint16_t index = 0; index < elementCount; index++) {
        const uint8_t* entry = At(list + index * VISUAL_LIST_ENTRY_SIZE);

        if (Rayman_ReadU16(entry + 2) == RAYMAN_TYPE_ELEMENT_TRIANGLES) {
            BuildElement(&builder, Rayman_ReadU16(entry), isLit, &build->geometry);
            hasTriangles = true;
        }
    }
    if (!hasTriangles) {
        free(builder.commands);
        return NULL;
    }
    return FinishDisplayList(&builder);
}

static void BuildPartTriangles(FigureBuild* build, uint32_t object, uint32_t list, BodyPart* part) {
    part->displayList = BuildTriangleList(build, object, list, part, false);
    if (part->displayList != NULL) {
        part->fadingDisplayList = BuildTriangleList(build, object, list, part, true);
    }
}

static bool BuildPart(FigureBuild* build, uint16_t physicalIndex, BodyPart* part) {
    const uint32_t physical = RaymanRom_Find(RAYMAN_TYPE_PHYSICAL_OBJECT, physicalIndex);
    const uint32_t object = (physical != RAYMAN_NOT_FOUND)
                                ? RaymanRom_Find(RAYMAN_TYPE_GEOMETRIC_OBJECT, Rayman_ReadU16(At(physical)))
                                : RAYMAN_NOT_FOUND;
    const uint32_t list =
        (object != RAYMAN_NOT_FOUND)
            ? RaymanRom_Find(RAYMAN_TYPE_VISUAL_LIST, Rayman_ReadU16(At(object + GEOMETRY_VISUAL_LIST)))
            : RAYMAN_NOT_FOUND;

    if (list == RAYMAN_NOT_FOUND) {
        return false;
    }

    const float scaleFactor = Rayman_ReadF32(At(object));

    part->scale = (scaleFactor != 0.0f) ? 1.0f / scaleFactor : 1.0f;
    part->lookAtMode = (LookAtMode)Rayman_ReadU16(At(object + GEOMETRY_LOOK_AT));
    BuildPartTriangles(build, object, list, part);
    if (build->hasSprites) {
        BuildPartSprites(build, object, list, part);
    }
    return part->displayList != NULL || part->spriteCount > 0;
}

// An AI can dress a family in another objects table of its level (the Ninja Henchman wears 00B4 in Astro_00).
static uint32_t FindObjectsTable(uint16_t familyIndex, uint16_t objectsTable) {
    const uint32_t family = RaymanRom_Find(RAYMAN_TYPE_FAMILY, familyIndex);

    if (family == RAYMAN_NOT_FOUND) {
        return RAYMAN_NOT_FOUND;
    }
    if (objectsTable == RAYMAN_NO_INDEX) {
        objectsTable = Rayman_ReadU16(At(family + FAMILY_OBJECTS_TABLE));
    }
    return RaymanRom_Find(RAYMAN_TYPE_OBJECTS_TABLE, objectsTable);
}

static uint16_t FindStatePosition(const uint8_t* stateIds, uint32_t stateCount, uint16_t stateId) {
    for (uint32_t index = 0; index < stateCount; index++) {
        if (Rayman_ReadU16(stateIds + index * 2) == stateId) {
            return (uint16_t)index;
        }
    }
    return RAYMAN_NO_INDEX;
}

static RaymanFigureState ReadState(const uint8_t* stateIds, uint32_t stateCount, uint32_t index) {
    const uint32_t state = RaymanRom_Find(RAYMAN_TYPE_STATE, Rayman_ReadU16(stateIds + index * 2));
    const uint32_t reference = (state != RAYMAN_NOT_FOUND)
                                   ? RaymanRom_Find(RAYMAN_TYPE_ANIMATION_REFERENCE, Rayman_ReadU16(At(state)))
                                   : RAYMAN_NOT_FOUND;
    RaymanFigureState read = { RAYMAN_NO_INDEX, RAYMAN_NO_INDEX, 0.0f };

    if (reference == RAYMAN_NOT_FOUND) {
        return read;
    }

    const uint16_t speed = Rayman_ReadU16(At(state + STATE_SPEED));

    read.anim = Rayman_ReadU16(At(reference + ANIMATION_REFERENCE_ANIM));
    read.next = FindStatePosition(stateIds, stateCount, Rayman_ReadU16(At(state + STATE_AUTO_NEXT)));
    read.framesPerSecond = (speed != 0) ? (float)speed : RaymanAnim_GetFramesPerSecond(read.anim);
    return read;
}

// The family's states in the order the game numbers them, with the FAT's auto-next links turned into positions.
static void ReadStates(uint16_t familyIndex, RaymanFigure* figure) {
    const uint32_t family = RaymanRom_Find(RAYMAN_TYPE_FAMILY, familyIndex);
    const uint32_t arrayRef = (family != RAYMAN_NOT_FOUND)
                                  ? RaymanRom_Find(RAYMAN_TYPE_STATE_ARRAY_REF, Rayman_ReadU16(At(family)))
                                  : RAYMAN_NOT_FOUND;
    const uint32_t array = (arrayRef != RAYMAN_NOT_FOUND)
                               ? RaymanRom_Find(RAYMAN_TYPE_STATE_ARRAY, Rayman_ReadU16(At(arrayRef)))
                               : RAYMAN_NOT_FOUND;

    if (array == RAYMAN_NOT_FOUND) {
        return;
    }

    const uint32_t stateCount = Rayman_ReadU16(At(arrayRef + 2));

    figure->states = AllocateOwned(figure, stateCount * sizeof(RaymanFigureState));
    if (figure->states == NULL) {
        return;
    }
    figure->stateCount = stateCount;
    for (uint32_t index = 0; index < stateCount; index++) {
        figure->states[index] = ReadState(At(array), stateCount, index);
    }
}

// Rayman 2 adds its glows onto the scene, so a texel's brightness is both its intensity and how much it shows; its
// hue is kept at full strength.
static void ReadGlowTexel(const PartMaterial* quarter, uint32_t index, uint8_t* glow) {
    uint8_t rgba[4];

    DecodeTexel(quarter, index, rgba);

    const uint8_t brightest = MAX(rgba[0], MAX(rgba[1], rgba[2]));
    const uint8_t intensity = (uint8_t)(brightest * rgba[3] / 255);

    if (brightest == 0) {
        memset(glow, intensity, 4);
        return;
    }
    for (int32_t channel = 0; channel < 3; channel++) {
        glow[channel] = (uint8_t)(rgba[channel] * 255 / brightest);
    }
    glow[3] = intensity;
}

static bool IsQuarterSprite(const PartMaterial* material) {
    return (material->textureFlags & TEXTURE_MIRROR_S) && (material->textureFlags & TEXTURE_MIRROR_T);
}

// The texel of `material` shown at (x, y) of the GLOW_SIZE square; a quarter disc mirrored both ways by the RDP is
// unfolded into the whole disc, a whole sprite is stretched over the square.
static uint32_t GetGlowTexelIndex(const PartMaterial* material, int32_t x, int32_t y) {
    const float half = (GLOW_SIZE - 1) / 2.0f;

    if (!IsQuarterSprite(material)) {
        return (y * material->height / GLOW_SIZE) * material->width + x * material->width / GLOW_SIZE;
    }

    const int32_t fromX = GLOW_SIZE - 1 - (int32_t)(fabsf(x - half) * 2.0f);
    const int32_t fromY = (int32_t)(fabsf(y - half) * 2.0f);

    return CLAMP(fromY, 0, GLOW_SIZE - 1) * GLOW_SIZE + CLAMP(fromX, 0, GLOW_SIZE - 1);
}

static void BuildGlow(GlowStorage* storage, const PartMaterial* material) {
    for (int32_t y = 0; y < GLOW_SIZE; y++) {
        for (int32_t x = 0; x < GLOW_SIZE; x++) {
            ReadGlowTexel(material, GetGlowTexelIndex(material, x, y),
                          (uint8_t*)&storage->texels[y * GLOW_SIZE + x]);
        }
    }

    const int16_t corners[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };

    for (int32_t corner = 0; corner < 4; corner++) {
        Vtx* vertex = &storage->vertices[corner];

        vertex->v.ob[0] = corners[corner][0] * GLOW_HALF_EXTENT;
        vertex->v.ob[1] = corners[corner][1] * GLOW_HALF_EXTENT;
        vertex->v.ob[2] = 0;
        vertex->v.flag = 0;
        vertex->v.tc[0] = (corners[corner][0] > 0) ? GLOW_SIZE << 5 : 0;
        vertex->v.tc[1] = (corners[corner][1] > 0) ? 0 : GLOW_SIZE << 5;
        memset(vertex->v.cn, 0xFF, 4);
    }

    Gfx* command = storage->displayList;

    gDPPipeSync(command++);
    gDPSetCycleType(command++, G_CYC_1CYCLE);
    gDPSetTexturePersp(command++, G_TP_PERSP);
    gDPSetTextureFilter(command++, G_TF_BILERP);
    gSPClearGeometryMode(command++, G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gDPSetRenderMode(command++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
    gDPSetTextureLUT(command++, G_TT_NONE);
    gSPTexture(command++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(command++, storage->texels, G_IM_FMT_RGBA, G_IM_SIZ_32b, GLOW_SIZE, GLOW_SIZE, 0, G_TX_CLAMP,
                        G_TX_CLAMP, CountMaskBits(GLOW_SIZE), CountMaskBits(GLOW_SIZE), G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineLERP(command++, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0,
                      PRIMITIVE, 0);
    gSPVertex(command++, (uintptr_t)storage->vertices, 4, 0);
    gSP2Triangles(command++, 0, 1, 2, 0, 0, 2, 3, 0);
    gDPPipeSync(command++);
    gSPEndDisplayList(command++);
    assert(command <= storage->displayList + ARRAY_COUNT(storage->displayList));
    storage->glow.displayList = storage->displayList;
}

static bool IsGlowTexture(const PartMaterial* material) {
    if (!material->hasTexture) {
        return false;
    }
    if (IsQuarterSprite(material)) {
        return material->width == GLOW_SIZE && material->height == GLOW_SIZE;
    }
    return material->width <= GLOW_SIZE && material->height <= GLOW_SIZE;
}

// The first sprite of a physical object, with its width in metres.
static bool ReadSpriteMaterial(uint16_t physicalIndex, PartMaterial* material, float* size) {
    const uint32_t physical = RaymanRom_Find(RAYMAN_TYPE_PHYSICAL_OBJECT, physicalIndex);
    const uint32_t object = (physical != RAYMAN_NOT_FOUND)
                                ? RaymanRom_Find(RAYMAN_TYPE_GEOMETRIC_OBJECT, Rayman_ReadU16(At(physical)))
                                : RAYMAN_NOT_FOUND;
    const uint32_t list =
        (object != RAYMAN_NOT_FOUND)
            ? RaymanRom_Find(RAYMAN_TYPE_VISUAL_LIST, Rayman_ReadU16(At(object + GEOMETRY_VISUAL_LIST)))
            : RAYMAN_NOT_FOUND;

    if (list == RAYMAN_NOT_FOUND || Rayman_ReadU16(At(list + 2)) != RAYMAN_TYPE_ELEMENT_SPRITES) {
        return false;
    }

    const uint32_t sprite = RaymanRom_Find(RAYMAN_TYPE_ELEMENT_SPRITES, Rayman_ReadU16(At(list)));

    if (sprite == RAYMAN_NOT_FOUND || !ReadMaterial(Rayman_ReadU16(At(sprite + SPRITE_MATERIAL)), material)) {
        return false;
    }
    *size = Rayman_ReadF32(At(sprite));
    return true;
}

// Rayman's own figure is built without sprites, which keeps his fist's glow sprite out of the body.
static void ReadObjectScale(uint16_t scaleIndex, float* scale) {
    const uint32_t engine = RaymanRom_Find(ENGINE_STRUCT_TYPE, RAYMAN_FIX);
    const uint32_t scales =
        (engine != RAYMAN_NOT_FOUND)
            ? RaymanRom_Find(VECTOR3_ARRAY_TYPE, RAYMAN_FIX | Rayman_ReadU16(At(engine + ENGINE_OBJECT_SCALES)))
            : RAYMAN_NOT_FOUND;
    const bool isListed = scales != RAYMAN_NOT_FOUND && scaleIndex != RAYMAN_NO_INDEX &&
                          scaleIndex < Rayman_ReadU16(At(engine + ENGINE_OBJECT_SCALE_COUNT));

    for (int32_t axis = 0; axis < 3; axis++) {
        scale[axis] = isListed ? Rayman_ReadF32(At(scales + (scaleIndex * 3 + axis) * 4)) : 1.0f;
    }
}

static bool IsTorso(int16_t object) {
    return RaymanParts_GetGroup(object) == RAYMAN_PART_TORSO && RaymanParts_IsAnchor(object);
}

static void BuildParts(FigureBuild* build, uint32_t objectsTable) {
    RaymanFigure* figure = build->figure;
    const uint32_t data = RaymanRom_Find(RAYMAN_TYPE_OBJECTS_TABLE_DATA, Rayman_ReadU16(At(objectsTable)));
    const uint32_t partCount = Rayman_ReadU16(At(objectsTable + 2));

    figure->parts = AllocateOwned(figure, partCount * sizeof(BodyPart));
    if (figure->parts == NULL || data == RAYMAN_NOT_FOUND) {
        return;
    }
    figure->partCount = partCount;
    for (uint32_t index = 0; index < figure->partCount; index++) {
        const uint8_t* entry = At(data + index * OBJECTS_ENTRY_SIZE);
        const uint16_t physical = Rayman_ReadU16(entry + 4);

        if (Rayman_ReadU16(entry) != 0 || (build->chestTexels != NULL && !IsTorso((int16_t)index))) {
            continue;
        }
        ReadObjectScale(Rayman_ReadU16(entry + OBJECTS_ENTRY_SCALE), figure->parts[index].objectScale);
        BuildPart(build, physical, &figure->parts[index]);
    }
}

// Assumes the caller filled the build's figure and options; the geometry scratch is the build's own.
static bool BuildFigure(FigureBuild* build, uint16_t familyIndex, uint16_t objectsTableIndex) {
    const uint32_t objectsTable = FindObjectsTable(familyIndex, objectsTableIndex);

    if (objectsTable == RAYMAN_NOT_FOUND) {
        return false;
    }
    build->geometry.vertices = malloc(MAX_PART_VERTICES * sizeof(RomVertex));
    build->geometry.triangles = malloc(MAX_PART_COMMANDS * 2 * sizeof(*build->geometry.triangles));
    if (build->geometry.vertices != NULL && build->geometry.triangles != NULL) {
        BuildParts(build, objectsTable);
        ReadStates(familyIndex, build->figure);
    }
    free(build->geometry.vertices);
    free(build->geometry.triangles);
    return build->figure->partCount > 0;
}

bool RaymanModel_LoadOnce(void) {
    static bool sIsTried = false;
    FigureBuild build = { &sRayman, { 0 }, false, false };

    if (sIsTried || !RaymanRom_IsLoaded()) {
        return sIsLoaded;
    }
    sIsTried = true;
    sIsLoaded = BuildFigure(&build, RAYMAN_FAMILY, RAYMAN_NO_INDEX);
    return sIsLoaded;
}

// The golden Rayman is a second build of the whole figure, made the first time the gloves turn gold.
static const RaymanFigure* ChooseRayman(bool hasGoldenGloves) {
    static bool sIsGoldenTried = false;
    FigureBuild build = { &sGoldenRayman, { 0 }, false, true };

    if (!hasGoldenGloves) {
        return &sRayman;
    }
    if (!sIsGoldenTried) {
        sIsGoldenTried = true;
        sIsGoldenLoaded = BuildFigure(&build, RAYMAN_FAMILY, RAYMAN_NO_INDEX);
    }
    return sIsGoldenLoaded ? &sGoldenRayman : &sRayman;
}

static bool IsPurple(const uint8_t* rgba) {
    return rgba[1] <= rgba[0] * PURPLE_GREEN_MAX && rgba[2] >= rgba[0] * PURPLE_BLUE_MIN;
}

// The white ring and the red belt keep their colours.
static void PaintChest(PaintedChest* chest, Color_RGB8 color) {
    chest->color = color;
    for (uint32_t index = 0; index < ARRAY_COUNT(chest->texels); index++) {
        uint8_t* rgba = (uint8_t*)&chest->texels[index];

        DecodeTexel(&sChestMaterial, index, rgba);
        if (IsPurple(rgba)) {
            const float light = fminf(rgba[0] / PURPLE_FULL_LIGHT, 1.0f);

            rgba[0] = (uint8_t)(color.r * light);
            rgba[1] = (uint8_t)(color.g * light);
            rgba[2] = (uint8_t)(color.b * light);
        }
    }
}

static bool IsChestColor(const PaintedChest* chest, const Color_RGB8* color) {
    return chest->isBuilt && chest->color.r == color->r && chest->color.g == color->g && chest->color.b == color->b;
}

// The chest already painted so, or the one worn longest ago.
static PaintedChest* ClaimChest(const Color_RGB8* color) {
    PaintedChest* oldest = &sChests[0];

    for (int32_t index = 0; index < MAX_CHESTS; index++) {
        if (IsChestColor(&sChests[index], color)) {
            return &sChests[index];
        }
        if (sChests[index].lastFrame < oldest->lastFrame) {
            oldest = &sChests[index];
        }
    }
    return oldest;
}

static const RaymanFigure* DressChest(PlayState* play, const Color_RGB8* color) {
    PaintedChest* chest = ClaimChest(color);

    chest->lastFrame = play->state.frames;
    if (!chest->isBuilt) {
        FigureBuild build = { .figure = &chest->figure, .chestTexels = chest->texels };

        chest->isBuilt = BuildFigure(&build, RAYMAN_FAMILY, RAYMAN_NO_INDEX) && sChestMaterial.hasTexture;
        if (!chest->isBuilt) {
            return NULL;
        }
        PaintChest(chest, *color);
    } else if (!IsChestColor(chest, color)) {
        PaintChest(chest, *color);
    }

    OPEN_DISPS(play->state.gfxCtx);
    gSPInvalidateTexCache(POLY_OPA_DISP++, (uintptr_t)chest->texels);
    CLOSE_DISPS(play->state.gfxCtx);
    return &chest->figure;
}

static CachedLook* ClaimLook(uint16_t index, bool isMaterial) {
    for (uint32_t slot = 0; slot < MAX_LOOKS; slot++) {
        CachedLook* look = &sLooks[slot];

        if (!look->isTried || (look->index == index && look->isMaterial == isMaterial)) {
            return look;
        }
    }
    return NULL;
}

static bool ReadLookMaterial(uint16_t index, bool isMaterial, PartMaterial* material, float* size) {
    if (isMaterial) {
        *size = 1.0f;
        return ReadMaterial(index, material);
    }

    const uint32_t table = RaymanRom_Find(RAYMAN_TYPE_OBJECTS_TABLE, index);
    const uint32_t data = (table != RAYMAN_NOT_FOUND)
                              ? RaymanRom_Find(RAYMAN_TYPE_OBJECTS_TABLE_DATA, Rayman_ReadU16(At(table)))
                              : RAYMAN_NOT_FOUND;

    return data != RAYMAN_NOT_FOUND && ReadSpriteMaterial(Rayman_ReadU16(At(data + 4)), material, size);
}

static const RaymanGlow* GetLook(uint16_t index, bool isMaterial) {
    CachedLook* look = ClaimLook(index, isMaterial);
    PartMaterial material;
    float size;

    if (look == NULL || !RaymanRom_IsLoaded()) {
        return NULL;
    }
    if (!look->isTried) {
        *look = (CachedLook){ index, isMaterial, true };
        if (ReadLookMaterial(index, isMaterial, &material, &size) && IsGlowTexture(&material)) {
            look->storage.glow.size = size;
            BuildGlow(&look->storage, &material);
        }
    }
    return (look->storage.glow.displayList != NULL) ? &look->storage.glow : NULL;
}

const RaymanGlow* RaymanModel_GetSpriteLook(uint16_t objectsTable) {
    return GetLook(objectsTable, false);
}

const RaymanGlow* RaymanModel_GetMaterialGlow(uint16_t visualMaterial) {
    return GetLook(visualMaterial, true);
}

typedef struct TexelBounds {
    int32_t left;
    int32_t top;
    int32_t size;
} TexelBounds;

// The square around the texels bright enough to see, centred on the sprite's centre.
static TexelBounds FindVisibleBounds(const uint32_t* texels) {
    int32_t reach = 0;

    for (int32_t y = 0; y < GLOW_SIZE; y++) {
        for (int32_t x = 0; x < GLOW_SIZE; x++) {
            const uint8_t alpha = ((const uint8_t*)&texels[y * GLOW_SIZE + x])[3];
            const int32_t distance = MAX(abs(2 * x + 1 - GLOW_SIZE), abs(2 * y + 1 - GLOW_SIZE)) / 2 + 1;

            if (alpha > ICON_VISIBLE_ALPHA) {
                reach = MAX(reach, distance);
            }
        }
    }
    reach = MAX(reach, ICON_MIN_REACH);
    return (TexelBounds){ GLOW_SIZE / 2 - reach, GLOW_SIZE / 2 - reach, reach * 2 };
}

bool RaymanModel_PaintLookIcon(uint16_t objectsTable, uint8_t* icon) {
    const RaymanGlow* look = RaymanModel_GetSpriteLook(objectsTable);

    if (look == NULL) {
        return false;
    }

    // A look's glow is the first member of its storage.
    const uint32_t* texels = ((const GlowStorage*)look)->texels;
    const TexelBounds bounds = FindVisibleBounds(texels);

    for (int32_t y = 0; y < RAYMAN_ICON_SIZE; y++) {
        for (int32_t x = 0; x < RAYMAN_ICON_SIZE; x++) {
            const int32_t fromX = bounds.left + x * bounds.size / RAYMAN_ICON_SIZE;
            const int32_t fromY = bounds.top + y * bounds.size / RAYMAN_ICON_SIZE;

            memcpy(&icon[(y * RAYMAN_ICON_SIZE + x) * 4], &texels[fromY * GLOW_SIZE + fromX], 4);
        }
    }
    return true;
}

// Unfolds a quarter sprite as BuildGlow does, at the quarter's own resolution.
static void ReadUnfoldedTexel(const PartMaterial* quarter, int32_t x, int32_t y, uint8_t* rgba) {
    const float halfWidth = (quarter->width - 1) / 2.0f;
    const float halfHeight = (quarter->height - 1) / 2.0f;
    const int32_t fromX = quarter->width - 1 - (int32_t)(fabsf(x - halfWidth) * 2.0f);
    const int32_t fromY = (int32_t)(fabsf(y - halfHeight) * 2.0f);
    const uint32_t index = CLAMP(fromY, 0, quarter->height - 1) * quarter->width + CLAMP(fromX, 0, quarter->width - 1);

    ReadGlowTexel(quarter, index, rgba);
}

static void ReadIconTexel(const PartMaterial* material, bool isQuarter, int32_t x, int32_t y, uint8_t* rgba) {
    if (isQuarter) {
        ReadUnfoldedTexel(material, x, y, rgba);
        return;
    }
    DecodeTexel(material, (uint32_t)(y * material->width + x), rgba);
}

// Weighted by alpha, so the transparent texels around a shape add no dark fringe to it.
static void AverageIconPixel(const PartMaterial* material, bool isQuarter, int32_t x, int32_t y, uint8_t* pixel) {
    const int32_t left = x * material->width / RAYMAN_ICON_SIZE;
    const int32_t right = MAX((x + 1) * material->width / RAYMAN_ICON_SIZE, left + 1);
    const int32_t top = y * material->height / RAYMAN_ICON_SIZE;
    const int32_t bottom = MAX((y + 1) * material->height / RAYMAN_ICON_SIZE, top + 1);
    uint32_t sums[4] = { 0 };

    for (int32_t fromY = top; fromY < bottom; fromY++) {
        for (int32_t fromX = left; fromX < right; fromX++) {
            uint8_t rgba[4];

            ReadIconTexel(material, isQuarter, fromX, fromY, rgba);
            for (int32_t channel = 0; channel < 3; channel++) {
                sums[channel] += rgba[channel] * rgba[3];
            }
            sums[3] += rgba[3];
        }
    }

    const uint32_t texelCount = (uint32_t)((right - left) * (bottom - top));

    for (int32_t channel = 0; channel < 3; channel++) {
        pixel[channel] = (sums[3] > 0) ? (uint8_t)(sums[channel] / sums[3]) : 0;
    }
    pixel[3] = (uint8_t)(sums[3] / texelCount);
}

bool RaymanModel_PaintMaterialIcon(uint16_t visualMaterial, uint16_t frame, bool isQuarter, uint8_t* icon) {
    PartMaterial material;

    if (!RaymanRom_IsLoaded() || !ReadMaterialFrame(visualMaterial, frame, &material) || !material.hasTexture) {
        return false;
    }
    for (int32_t y = 0; y < RAYMAN_ICON_SIZE; y++) {
        for (int32_t x = 0; x < RAYMAN_ICON_SIZE; x++) {
            AverageIconPixel(&material, isQuarter, x, y, &icon[(y * RAYMAN_ICON_SIZE + x) * 4]);
        }
    }
    return true;
}

static CachedFigure* FindCachedFigure(int32_t level, uint16_t familyIndex, uint16_t objectsTable) {
    for (uint32_t index = 0; index < MAX_FIGURES; index++) {
        CachedFigure* cached = &sFigures[index];

        if (cached->isUsed && cached->level == level && cached->family == familyIndex &&
            cached->objectsTable == objectsTable) {
            return cached;
        }
    }
    return NULL;
}

// A free slot, or else the slot of a figure nothing holds any more, freed for reuse.
static CachedFigure* ClaimCacheSlot(void) {
    CachedFigure* unreferenced = NULL;

    for (uint32_t index = 0; index < MAX_FIGURES; index++) {
        CachedFigure* cached = &sFigures[index];

        if (!cached->isUsed) {
            return cached;
        }
        if (cached->references == 0 && unreferenced == NULL) {
            unreferenced = cached;
        }
    }
    if (unreferenced != NULL && unreferenced->figure != NULL) {
        FreeFigure(unreferenced->figure);
    }
    return unreferenced;
}

// Structs without the fix bit are looked up in the level being built, so the level is set only for the build.
static RaymanFigure* BuildLevelFigure(int32_t level, uint16_t familyIndex, uint16_t objectsTable) {
    const int32_t previousLevel = RaymanRom_GetLevel();
    RaymanFigure* figure = calloc(1, sizeof(RaymanFigure));
    FigureBuild build = { figure, { 0 }, true, false };

    if (figure == NULL) {
        return NULL;
    }
    RaymanRom_SetLevel(level);
    if (!BuildFigure(&build, familyIndex, objectsTable)) {
        FreeFigure(figure);
        figure = NULL;
    }
    RaymanRom_SetLevel(previousLevel);
    return figure;
}

const RaymanFigure* RaymanModel_LoadFigure(const char* levelName, uint16_t familyIndex) {
    return RaymanModel_LoadDressedFigure(levelName, familyIndex, RAYMAN_NO_INDEX);
}

const RaymanFigure* RaymanModel_LoadDressedFigure(const char* levelName, uint16_t familyIndex, uint16_t objectsTable) {
    const int32_t level = RaymanRom_IsLoaded() ? RaymanRom_FindLevel(levelName) : -1;

    if (level < 0) {
        return NULL;
    }

    CachedFigure* cached = FindCachedFigure(level, familyIndex, objectsTable);

    if (cached == NULL) {
        cached = ClaimCacheSlot();
        if (cached == NULL) {
            return NULL;
        }
        *cached = (CachedFigure){ level, familyIndex, objectsTable,
                                  BuildLevelFigure(level, familyIndex, objectsTable), 0, true };
    }
    if (cached->figure != NULL) {
        cached->references++;
    }
    return cached->figure;
}

void RaymanModel_ReleaseFigure(const RaymanFigure* figure) {
    for (uint32_t index = 0; index < MAX_FIGURES; index++) {
        CachedFigure* cached = &sFigures[index];

        if (cached->isUsed && cached->figure == figure && cached->references > 0) {
            cached->references--;
            return;
        }
    }
}

uint32_t RaymanModel_GetStateCount(const RaymanFigure* figure) {
    return (figure != NULL) ? figure->stateCount : 0;
}

const RaymanFigureState* RaymanModel_GetState(const RaymanFigure* figure, uint32_t state) {
    return (figure != NULL && state < figure->stateCount) ? &figure->states[state] : NULL;
}

uint16_t RaymanModel_GetStateAnim(const RaymanFigure* figure, uint32_t state) {
    const RaymanFigureState* found = RaymanModel_GetState(figure, state);

    return (found != NULL) ? found->anim : RAYMAN_NO_INDEX;
}

static const float kUnitScale[3] = { 1.0f, 1.0f, 1.0f };

// Rayman 2 is Z-up with Rayman facing -Y; the game is Y-up with the player facing +Z at yaw 0.
static void MakeGameMatrix(const RaymanMatrix* world, const float* partScale, Vec3f position, int16_t yaw, float size,
                           MtxF* out) {
    const float angle = yaw * (RAYMAN_PI / 32768.0f);
    const float unit = RAYMAN_GAME_UNITS_PER_METRE * size;
    const float cosine = cosf(angle) * unit;
    const float sine = sinf(angle) * unit;
    const float place[3][3] = { { cosine, 0.0f, sine }, { 0.0f, unit, 0.0f }, { -sine, 0.0f, cosine } };
    const float axes[3][3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, -1.0f, 0.0f } };
    const float* origin = &position.x;
    float swapped[3][4] = { { 0.0f } };

    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 4; column++) {
            for (int32_t inner = 0; inner < 3; inner++) {
                swapped[row][column] += axes[row][inner] * world->m[inner][column];
            }
        }
    }
    for (int32_t column = 0; column < 4; column++) {
        for (int32_t row = 0; row < 3; row++) {
            float placed = 0.0f;

            for (int32_t inner = 0; inner < 3; inner++) {
                placed += place[row][inner] * swapped[inner][column];
            }
            out->mf[column][row] = (column < 3) ? placed * partScale[column] : placed + origin[row];
        }
        out->mf[column][3] = (column == 3) ? 1.0f : 0.0f;
    }
}

static Vec3f TransformPoint(const MtxF* matrix, const float* point) {
    float out[3];

    for (int32_t row = 0; row < 3; row++) {
        out[row] = matrix->mf[0][row] * point[0] + matrix->mf[1][row] * point[1] + matrix->mf[2][row] * point[2] +
                   matrix->mf[3][row];
    }
    return (Vec3f){ out[0], out[1], out[2] };
}

// The channel's own animated scale, averaged over its axes, grows or shrinks its sprites too.
static float GetChannelScale(const RaymanMatrix* world) {
    float total = 0.0f;

    for (int32_t column = 0; column < 3; column++) {
        total += sqrtf(world->m[0][column] * world->m[0][column] + world->m[1][column] * world->m[1][column] +
                       world->m[2][column] * world->m[2][column]);
    }
    return total / 3.0f;
}

static void DrawSprite(const DrawPlacement* placement, const FigureSprite* sprite, Vec3f centre, float unitScale) {
    const float scale = unitScale / SPRITE_HALF_EXTENT;

    OPEN_DISPS(placement->play->state.gfxCtx);

    Gfx** displayList = sprite->isTranslucent ? &POLY_XLU_DISP : placement->displayList;

    Matrix_Push();
    Matrix_Translate(centre.x, centre.y, centre.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&placement->play->billboardMtxF);
    Matrix_Scale(scale * sprite->halfWidth, scale * sprite->halfHeight, 1.0f, MTXMODE_APPLY);
    gSPMatrix((*displayList)++, MATRIX_NEWMTX(placement->play->state.gfxCtx),
              G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    gSPDisplayList((*displayList)++, sprite->displayList);

    CLOSE_DISPS(placement->play->state.gfxCtx);
}

static Vec3f NormalizeOr(Vec3f vector, Vec3f fallback) {
    const float length = sqrtf(SQ(vector.x) + SQ(vector.y) + SQ(vector.z));

    if (length < 0.0001f) {
        return fallback;
    }
    return (Vec3f){ vector.x / length, vector.y / length, vector.z / length };
}

static Vec3f Cross(Vec3f a, Vec3f b) {
    return (Vec3f){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

static Vec3f GetMatrixColumn(const MtxF* matrix, int32_t column) {
    return (Vec3f){ matrix->mf[column][0], matrix->mf[column][1], matrix->mf[column][2] };
}

// The object's axes in the world when it faces the camera: X toward the viewer, Z up, Y = Z x X.
static void GetLookAtAxes(PlayState* play, LookAtMode mode, Vec3f position, Vec3f* axes) {
    const Vec3f up = { 0.0f, 1.0f, 0.0f };
    const Vec3f toEye = { play->view.eye.x - position.x, play->view.eye.y - position.y,
                          play->view.eye.z - position.z };

    switch (mode) {
        case LOOK_AT_CAMERA_YAW:
            axes[0] = NormalizeOr((Vec3f){ toEye.x, 0.0f, toEye.z }, GetMatrixColumn(&play->billboardMtxF, 2));
            axes[2] = up;
            axes[1] = Cross(axes[2], axes[0]);
            break;
        case LOOK_AT_CAMERA:
            axes[0] = NormalizeOr(toEye, GetMatrixColumn(&play->billboardMtxF, 2));
            axes[1] = NormalizeOr(Cross(up, axes[0]), GetMatrixColumn(&play->billboardMtxF, 0));
            axes[2] = Cross(axes[0], axes[1]);
            break;
        default:
            axes[0] = GetMatrixColumn(&play->billboardMtxF, 2);
            axes[1] = GetMatrixColumn(&play->billboardMtxF, 0);
            axes[2] = GetMatrixColumn(&play->billboardMtxF, 1);
            break;
    }
}

// Rayman 2 drops the channel's rotation of such an object and keeps only its place and scale.
static void FaceCamera(PlayState* play, LookAtMode mode, MtxF* matrix) {
    Vec3f axes[3];

    GetLookAtAxes(play, mode, GetMatrixColumn(matrix, 3), axes);
    for (int32_t column = 0; column < 3; column++) {
        const Vec3f current = GetMatrixColumn(matrix, column);
        const float length = sqrtf(SQ(current.x) + SQ(current.y) + SQ(current.z));

        matrix->mf[column][0] = axes[column].x * length;
        matrix->mf[column][1] = axes[column].y * length;
        matrix->mf[column][2] = axes[column].z * length;
    }
}

static void DrawObject(const DrawPlacement* placement, const BodyPart* part, const RaymanMatrix* world) {
    MtxF matrix;

    if (part->displayList != NULL) {
        const float meshScale[3] = { part->scale * part->objectScale[0], part->scale * part->objectScale[1],
                                     part->scale * part->objectScale[2] };

        MakeGameMatrix(world, meshScale, placement->position, placement->yaw, placement->size, &matrix);
        if (part->lookAtMode != LOOK_AT_NONE) {
            FaceCamera(placement->play, part->lookAtMode, &matrix);
        }
        Matrix_Push();
        Matrix_Put(&matrix);
        gSPMatrix((*placement->displayList)++, MATRIX_NEWMTX(placement->play->state.gfxCtx),
                  G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        Matrix_Pop();
        gSPDisplayList((*placement->displayList)++, (placement->isFading && part->fadingDisplayList != NULL)
                                                        ? part->fadingDisplayList
                                                        : part->displayList);
    }
    if (part->spriteCount == 0) {
        return;
    }

    const float unitScale = RAYMAN_GAME_UNITS_PER_METRE * placement->size * GetChannelScale(world);

    MakeGameMatrix(world, part->objectScale, placement->position, placement->yaw, placement->size, &matrix);
    for (uint32_t index = 0; index < part->spriteCount; index++) {
        const FigureSprite* sprite = &part->sprites[index];

        DrawSprite(placement, sprite, TransformPoint(&matrix, sprite->centre), unitScale);
    }
}

static void BeginFigure(Gfx** displayList, float alpha) {
    gDPPipeSync((*displayList)++);
    gDPSetCycleType((*displayList)++, G_CYC_1CYCLE);
    gDPSetTexturePersp((*displayList)++, G_TP_PERSP);
    gDPSetTextureFilter((*displayList)++, G_TF_BILERP);
    gDPSetPrimColor((*displayList)++, 0, 0, 255, 255, 255, (uint8_t)(CLAMP(alpha, 0.0f, 1.0f) * 255.0f));
}

static bool IsDrawablePart(const RaymanFigure* figure, int32_t object) {
    return object >= 0 && (uint32_t)object < figure->partCount &&
           (figure->parts[object].displayList != NULL || figure->parts[object].spriteCount > 0);
}

// `chest` holds the objects drawn instead of the figure's own; NULL for none.
static void DrawFigureParts(const DrawPlacement* placement, const RaymanFigure* figure, const RaymanFigure* chest,
                            const RaymanPose* pose) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];
        const RaymanFigure* worn = (chest != NULL && IsDrawablePart(chest, object)) ? chest : figure;

        if (IsDrawablePart(worn, object)) {
            DrawObject(placement, &worn->parts[object], &pose->world[channel]);
        }
    }
}

void RaymanModel_DrawFigure(PlayState* play, const RaymanFigure* figure, const RaymanPose* pose, Vec3f position,
                            int16_t yaw, float size, float alpha) {
    if (figure == NULL) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    const bool isFading = alpha < 1.0f;
    DrawPlacement placement = { play, position, yaw, size, isFading ? &POLY_XLU_DISP : &POLY_OPA_DISP, isFading };

    BeginFigure(placement.displayList, alpha);
    DrawFigureParts(&placement, figure, NULL, pose);

    CLOSE_DISPS(play->state.gfxCtx);
}

void RaymanModel_DrawPart(PlayState* play, const RaymanFigure* figure, uint32_t part, Vec3f position, int16_t yaw,
                          float size) {
    static const RaymanMatrix sIdentity = {
        { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f } }
    };

    if (figure == NULL || !IsDrawablePart(figure, (int32_t)part)) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    DrawPlacement placement = { play, position, yaw, size, &POLY_OPA_DISP, false };

    BeginFigure(placement.displayList, 1.0f);
    DrawObject(&placement, &figure->parts[part], &sIdentity);

    CLOSE_DISPS(play->state.gfxCtx);
}

void RaymanModel_DrawPose(PlayState* play, const RaymanPose* pose, Vec3f position, int16_t yaw,
                          const RaymanLook* look) {
    if (!sIsLoaded) {
        return;
    }

    const RaymanFigure* figure = ChooseRayman(look->hasGoldenGloves);
    const RaymanFigure* chest = (look->chestColor != NULL) ? DressChest(play, look->chestColor) : NULL;

    OPEN_DISPS(play->state.gfxCtx);

    const bool isFading = look->alpha < 1.0f;
    const DrawPlacement placement = { play, position, yaw, 1.0f, isFading ? &POLY_XLU_DISP : &POLY_OPA_DISP, isFading };

    BeginFigure(placement.displayList, look->alpha);
    DrawFigureParts(&placement, figure, chest, pose);

    CLOSE_DISPS(play->state.gfxCtx);
}

Vec3f RaymanModel_GetChannelPoint(const RaymanPose* pose, uint32_t channel, Vec3f local, Vec3f position, int16_t yaw) {
    MtxF matrix;

    if (channel >= pose->channelCount) {
        return position;
    }
    MakeGameMatrix(&pose->world[channel], kUnitScale, position, yaw, 1.0f, &matrix);
    return TransformPoint(&matrix, &local.x);
}

Vec3f RaymanModel_GetChannelPosition(const RaymanPose* pose, uint32_t channel, Vec3f position, int16_t yaw) {
    return RaymanModel_GetChannelPoint(pose, channel, (Vec3f){ 0.0f, 0.0f, 0.0f }, position, yaw);
}

const Gfx* RaymanModel_GetPartDisplayList(const RaymanFigure* figure, int32_t object, float* scale) {
    if (figure == NULL || object < 0 || (uint32_t)object >= figure->partCount) {
        return NULL;
    }
    *scale = figure->parts[object].scale;
    return figure->parts[object].displayList;
}
