#include "mario_models.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "libsm64/decomp/tools/libmio0.h"
#include "mario_render.h"
#include "mario_rom.h"

// SM64 (US) packs these banks with MIO0; the display lists sit at the decomp's segment offsets.
#define COMMON0_ROM_OFFSET 0x1F2200
#define COMMON1_ROM_OFFSET 0x201410
#define SM64_SEGMENT_OFFSET(address) ((address)&0x00FFFFFF)
#define F3D_COMMAND_SIZE 8
#define F3D_VERTEX_SIZE 16
#define F3D_TRIANGLE_INDEX_STEP 10
#define F3D_BRANCH 1
#define F3D_DEPTH_MAX 4
#define F3D_GEOMETRY_LIGHTING 0x20000
#define F3D_DIFFUSE_LIGHT 0x86
#define F3D_AMBIENT_LIGHT 0x88
#define MODEL_DRAW_MAX 16
#define MODEL_VERTEX_MAX 16
#define MODEL_TRIANGLE_MAX 32
#define GET_ITEM_SIZE 40.0f
// SM64's fixed light points along (0x28, 0x28, 0x28).
#define LIGHT_AXIS 0.57735f
#define NORMAL_LENGTH 127.0f
#define TEXEL_FRACTION 32.0f

enum F3dOpcode {
    F3D_MOVEMEM = 0x03,
    F3D_VTX = 0x04,
    F3D_DL = 0x06,
    F3D_CLEARGEOMETRYMODE = 0xB6,
    F3D_SETGEOMETRYMODE = 0xB7,
    F3D_ENDDL = 0xB8,
    F3D_TEXTURE = 0xBB,
    F3D_TRI1 = 0xBF,
    F3D_SETTILESIZE = 0xF2,
    F3D_SETTIMG = 0xFD,
};

typedef enum ModelBank { BANK_COMMON0, BANK_COMMON1, BANK_COUNT } ModelBank;

typedef struct Bank {
    uint32_t romOffset;
    uint8_t* data;
    uint32_t size;
} Bank;

typedef struct ModelDraw {
    const uint8_t* texture;
    uint16_t width;
    uint16_t height;
    Vtx vertices[MODEL_VERTEX_MAX];
    uint8_t vertexCount;
    uint8_t triangles[MODEL_TRIANGLE_MAX][3];
    uint8_t triangleCount;
} ModelDraw;

typedef struct Model {
    ModelBank bank;
    uint32_t displayList;
    // Its texture is laid over the shaded material by its alpha, not cut out: the cap's M.
    bool isDecal;
    bool isRead;
    ModelDraw draws[MODEL_DRAW_MAX];
    uint8_t drawCount;
    float center[3];
    float size;
} Model;

typedef struct ModelReader {
    const Bank* bank;
    Model* model;
    const uint8_t* texture;
    uint16_t width;
    uint16_t height;
    bool isTextured;
    bool isLit;
    uint8_t diffuse[3];
    uint8_t ambient[3];
} ModelReader;

static Bank sBanks[BANK_COUNT] = { { COMMON0_ROM_OFFSET }, { COMMON1_ROM_OFFSET } };
static Model sModels[MARIO_MODEL_COUNT] = {
    [MARIO_MODEL_WING_CAP_BOX] = { BANK_COMMON0, 0x19318 },
    [MARIO_MODEL_METAL_CAP_BOX] = { BANK_COMMON0, 0x19378 },
    [MARIO_MODEL_VANISH_CAP_BOX] = { BANK_COMMON0, 0x193D8 },
    [MARIO_MODEL_CAP] = { BANK_COMMON1, 0x22F48, .isDecal = true },
    [MARIO_MODEL_SHELL] = { BANK_COMMON0, 0x28B78 },
};

static uint32_t ReadWord(const uint8_t* at) {
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

static int16_t ReadHalf(const uint8_t* at) {
    return (int16_t)((at[0] << 8) | at[1]);
}

// The banks stay decoded: the textures are read from them at every draw.
static bool LoadBank(Bank* bank) {
    const uint8_t* rom = MarioRom_Get();
    mio0_header_t header;

    if (bank->data != NULL) {
        return true;
    }
    if (rom == NULL || memcmp(rom + bank->romOffset, "MIO0", 4) != 0 ||
        !mio0_decode_header(rom + bank->romOffset, &header)) {
        return false;
    }
    bank->data = malloc(header.dest_size);
    if (bank->data == NULL) {
        return false;
    }
    mio0_decode(rom + bank->romOffset, bank->data, NULL);
    bank->size = header.dest_size;
    return true;
}

// The shade is baked: one model mixes lit and unlit parts, each with lights of its own.
static void BakeShade(const ModelReader* reader, const uint8_t* normal, uint8_t* outColor) {
    const float facing = ((int8_t)normal[0] + (int8_t)normal[1] + (int8_t)normal[2]) * (LIGHT_AXIS / NORMAL_LENGTH);

    for (int32_t channel = 0; channel < 3; channel++) {
        const float lit = reader->ambient[channel] + reader->diffuse[channel] * fmaxf(facing, 0.0f);

        outColor[channel] = reader->isLit ? (uint8_t)fminf(lit, 255.0f) : 255;
    }
    outColor[3] = 255;
}

static bool ReadVertices(ModelReader* reader, uint32_t command, uint32_t address) {
    const uint32_t count = ((command >> 20) & 0xF) + 1;
    const uint32_t offset = SM64_SEGMENT_OFFSET(address);

    if (reader->model->drawCount == MODEL_DRAW_MAX || count > MODEL_VERTEX_MAX ||
        offset + count * F3D_VERTEX_SIZE > reader->bank->size) {
        return false;
    }

    ModelDraw* draw = &reader->model->draws[reader->model->drawCount++];

    draw->texture = reader->isTextured ? reader->texture : NULL;
    draw->width = reader->width;
    draw->height = reader->height;
    draw->vertexCount = (uint8_t)count;
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t* source = reader->bank->data + offset + index * F3D_VERTEX_SIZE;
        Vtx_t* vertex = &draw->vertices[index].v;

        for (int32_t axis = 0; axis < 3; axis++) {
            vertex->ob[axis] = ReadHalf(source + axis * 2);
        }
        vertex->flag = 0;
        vertex->tc[0] = ReadHalf(source + 8);
        vertex->tc[1] = ReadHalf(source + 10);
        BakeShade(reader, source + 12, vertex->cn);
    }
    return true;
}

static bool ReadTriangle(ModelReader* reader, uint32_t indices) {
    ModelDraw* draw = reader->model->drawCount > 0 ? &reader->model->draws[reader->model->drawCount - 1] : NULL;

    if (draw == NULL || draw->triangleCount == MODEL_TRIANGLE_MAX) {
        return false;
    }
    for (int32_t corner = 0; corner < 3; corner++) {
        const uint32_t index = ((indices >> (16 - corner * 8)) & 0xFF) / F3D_TRIANGLE_INDEX_STEP;

        if (index >= draw->vertexCount) {
            return false;
        }
        draw->triangles[draw->triangleCount][corner] = (uint8_t)index;
    }
    draw->triangleCount++;
    return true;
}

static void ReadLight(ModelReader* reader, uint32_t command, uint32_t address) {
    const uint32_t slot = (command >> 16) & 0xFF;
    const uint32_t offset = SM64_SEGMENT_OFFSET(address);

    if (offset + 3 > reader->bank->size) {
        return;
    }
    if (slot == F3D_DIFFUSE_LIGHT) {
        memcpy(reader->diffuse, reader->bank->data + offset, 3);
    } else if (slot == F3D_AMBIENT_LIGHT) {
        memcpy(reader->ambient, reader->bank->data + offset, 3);
    }
}

// Follows an F3D list, keeping only what the model needs: textures, lights, vertices and triangles.
static bool ReadList(ModelReader* reader, uint32_t offset, int32_t depth) {
    if (depth > F3D_DEPTH_MAX) {
        return false;
    }
    for (; offset + F3D_COMMAND_SIZE <= reader->bank->size; offset += F3D_COMMAND_SIZE) {
        const uint32_t command = ReadWord(reader->bank->data + offset);
        const uint32_t argument = ReadWord(reader->bank->data + offset + 4);

        switch (command >> 24) {
            case F3D_SETTIMG:
                if (SM64_SEGMENT_OFFSET(argument) >= reader->bank->size) {
                    return false;
                }
                reader->texture = reader->bank->data + SM64_SEGMENT_OFFSET(argument);
                break;
            case F3D_SETTILESIZE:
                reader->width = (uint16_t)(((argument >> 12) & 0xFFF) / 4 + 1);
                reader->height = (uint16_t)((argument & 0xFFF) / 4 + 1);
                break;
            case F3D_TEXTURE:
                reader->isTextured = (command & 0xFF) != 0;
                break;
            case F3D_SETGEOMETRYMODE:
                reader->isLit = reader->isLit || (argument & F3D_GEOMETRY_LIGHTING) != 0;
                break;
            case F3D_CLEARGEOMETRYMODE:
                reader->isLit = reader->isLit && (argument & F3D_GEOMETRY_LIGHTING) == 0;
                break;
            case F3D_MOVEMEM:
                ReadLight(reader, command, argument);
                break;
            case F3D_VTX:
                if (!ReadVertices(reader, command, argument)) {
                    return false;
                }
                break;
            case F3D_TRI1:
                if (!ReadTriangle(reader, argument)) {
                    return false;
                }
                break;
            case F3D_DL:
                if (!ReadList(reader, SM64_SEGMENT_OFFSET(argument), depth + 1)) {
                    return false;
                }
                if (((command >> 16) & 0xFF) == F3D_BRANCH) {
                    return true;
                }
                break;
            case F3D_ENDDL:
                return true;
            default:
                break;
        }
    }
    return false;
}

static void Measure(Model* model) {
    float low[3] = { INFINITY, INFINITY, INFINITY };
    float high[3] = { -INFINITY, -INFINITY, -INFINITY };

    for (uint8_t drawIndex = 0; drawIndex < model->drawCount; drawIndex++) {
        const ModelDraw* draw = &model->draws[drawIndex];

        for (uint8_t index = 0; index < draw->vertexCount; index++) {
            for (int32_t axis = 0; axis < 3; axis++) {
                low[axis] = fminf(low[axis], draw->vertices[index].v.ob[axis]);
                high[axis] = fmaxf(high[axis], draw->vertices[index].v.ob[axis]);
            }
        }
    }
    model->size = 0.0f;
    for (int32_t axis = 0; axis < 3; axis++) {
        model->center[axis] = (low[axis] + high[axis]) * 0.5f;
        model->size = fmaxf(model->size, high[axis] - low[axis]);
    }
}

static const Model* GetModel(MarioModel id) {
    Model* model = &sModels[id];
    Bank* bank = &sBanks[model->bank];

    if (!model->isRead && LoadBank(bank)) {
        ModelReader reader = { bank, model };

        reader.isTextured = true;
        reader.isLit = true;
        memset(reader.diffuse, 0xFF, sizeof(reader.diffuse));
        memset(reader.ambient, 0x7F, sizeof(reader.ambient));
        model->isRead = true;
        if (!ReadList(&reader, model->displayList, 0)) {
            model->drawCount = 0;
        }
        Measure(model);
    }
    return model->drawCount > 0 ? model : NULL;
}

static uint32_t TextureMask(uint16_t length) {
    uint32_t mask = 0;

    while ((1u << mask) < length) {
        mask++;
    }
    return mask;
}

static void SetTextureBlend(Gfx** displayList, bool isDecal) {
    if (isDecal) {
        gDPSetCombineLERP((*displayList)++, TEXEL0, SHADE, TEXEL0_ALPHA, SHADE, 0, 0, 0, SHADE, COMBINED, 0,
                          ENVIRONMENT, 0, 0, 0, 0, COMBINED);
        gDPSetRenderMode((*displayList)++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
        return;
    }
    gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, 0, 0, 0, TEXEL0, COMBINED, 0, ENVIRONMENT, 0, 0, 0, 0,
                      COMBINED);
    gDPSetRenderMode((*displayList)++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_TEX_EDGE2);
}

static void SetupMaterial(Gfx** displayList, const ModelDraw* draw, bool isDecal) {
    Gfx* gfx = *displayList;

    gDPPipeSync(gfx++);
    if (draw->texture == NULL) {
        gSPTexture(gfx++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineLERP(gfx++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, COMBINED, 0, ENVIRONMENT, 0, 0, 0, 0, COMBINED);
        gDPSetRenderMode(gfx++, G_RM_FOG_SHADE_A, G_RM_AA_ZB_OPA_SURF2);
    } else {
        gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
        gDPSetTextureLUT(gfx++, G_TT_NONE);
        SetTextureBlend(&gfx, isDecal);
        gDPLoadTextureBlock(gfx++, draw->texture, G_IM_FMT_RGBA, G_IM_SIZ_16b, draw->width, draw->height, 0,
                            G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, TextureMask(draw->width),
                            TextureMask(draw->height), G_TX_NOLOD, G_TX_NOLOD);
    }
    *displayList = gfx;
}

static bool DrawTinted(PlayState* play, MarioModel id, const uint8_t* tint) {
    const Model* model = GetModel(id);

    if (model == NULL) {
        return false;
    }
    OPEN_DISPS(play->state.gfxCtx);
    MARIO_SETUP_OPA(play->state.gfxCtx);

    Gfx* displayList = POLY_OPA_DISP;

    gSPMatrix(displayList++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPClearGeometryMode(displayList++, G_LIGHTING | G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gDPSetEnvColor(displayList++, tint[0], tint[1], tint[2], 255);
    for (uint8_t drawIndex = 0; drawIndex < model->drawCount; drawIndex++) {
        const ModelDraw* draw = &model->draws[drawIndex];

        SetupMaterial(&displayList, draw, model->isDecal);
        gSPVertex(displayList++, (uintptr_t)draw->vertices, draw->vertexCount, 0);
        for (uint8_t index = 0; index < draw->triangleCount; index++) {
            gSP1Triangle(displayList++, draw->triangles[index][0], draw->triangles[index][1], draw->triangles[index][2],
                         0);
        }
    }
    gSPSetGeometryMode(displayList++, G_LIGHTING | G_CULL_BACK);
    POLY_OPA_DISP = displayList;
    CLOSE_DISPS(play->state.gfxCtx);
    return true;
}

bool MarioModels_Draw(PlayState* play, MarioModel id) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    uint8_t tint[3];

    Matrix_MultVec3f(&origin, &position);
    MarioRender_GetPropTint(play, position, tint);
    return DrawTinted(play, id, tint);
}

// Like the game's get-item models, it ignores the room's light.
bool MarioModels_DrawGetItem(PlayState* play, MarioModel id) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };
    const Model* model = GetModel(id);

    if (model == NULL || model->size <= 0.0f) {
        return false;
    }

    const float scale = GET_ITEM_SIZE / model->size;

    Matrix_Push();
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_Translate(-model->center[0], -model->center[1], -model->center[2], MTXMODE_APPLY);
    DrawTinted(play, id, kWhite);
    Matrix_Pop();
    return true;
}

static void CollectTriangle(const Model* model, const ModelDraw* draw, uint8_t triangle, MarioPaintTriangle* out) {
    *out = (MarioPaintTriangle){
        .texture = draw->texture, .isDecal = model->isDecal, .width = draw->width, .height = draw->height
    };
    for (int32_t corner = 0; corner < 3; corner++) {
        const Vtx_t* vertex = &draw->vertices[draw->triangles[triangle][corner]].v;

        for (int32_t axis = 0; axis < 3; axis++) {
            out->positions[corner][axis] = (float)vertex->ob[axis];
            out->shades[corner][axis] = vertex->cn[axis];
        }
        out->uvs[corner][0] = vertex->tc[0] / TEXEL_FRACTION;
        out->uvs[corner][1] = vertex->tc[1] / TEXEL_FRACTION;
    }
}

int32_t MarioModels_Collect(MarioModel id, MarioPaintTriangle* out, int32_t capacity) {
    const Model* model = GetModel(id);
    int32_t count = 0;

    if (model == NULL) {
        return 0;
    }
    for (uint8_t drawIndex = 0; drawIndex < model->drawCount; drawIndex++) {
        const ModelDraw* draw = &model->draws[drawIndex];

        for (uint8_t triangle = 0; triangle < draw->triangleCount && count < capacity; triangle++) {
            CollectTriangle(model, draw, triangle, &out[count++]);
        }
    }
    return count;
}
