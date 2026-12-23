#include "wolf_senses_internal.h"

#define WORLD_VERTEX_UNITS 4.0f
#define SCREEN_VERTEX_UNITS 1024.0f
#define QUADS_PER_LOAD 8
#define BAKE_SIZE 32
#define MIRRORED_WORLD_CVAR "gEnhancements.MirroredWorld"
#define BAKE_NONE 0xFF
#define CHANNEL_INTENSITY 0
#define CHANNEL_ALPHA 3

typedef struct {
    u32 texture;
    u32 channel;
} BakeSource;

typedef struct {
    BakeSource first;
    BakeSource second;
} BakeRecipe;

static const BakeRecipe kBakes[SENSE_BAKE_COUNT] = {
    { { WOLF_DOME_SENSE_FLASH, CHANNEL_INTENSITY }, { BAKE_NONE, 0 } },
    { { WOLF_DOME_SENSE_SMUDGE, CHANNEL_INTENSITY }, { WOLF_DOME_SENSE_SMUDGE_MASK, CHANNEL_ALPHA } },
};

f32 StepAddCalc(f32* value, f32 target, f32 scale, f32 maxStep, f32 minStep) {
    f32 step = scale * (target - *value);
    if (fabsf(step) >= minStep) {
        *value += CLAMP(step, -maxStep, maxStep);
    } else if (step > 0.0f) {
        *value = MIN(*value + minStep, target);
    } else if (step < 0.0f) {
        *value = MAX(*value - minStep, target);
    }
    return fabsf(target - *value);
}

Color_RGBA8 ToAdditiveBlend(f32 r, f32 g, f32 b) {
    f32 peak = MAX(MAX(r, g), b);
    if (peak <= 0.0f) {
        Color_RGBA8 none = { 0, 0, 0, 0 };
        return none;
    }
    Color_RGBA8 out = { (u8)(255.0f * r / peak), (u8)(255.0f * g / peak), (u8)(255.0f * b / peak),
                        (u8)CLAMP(peak, 0.0f, 255.0f) };
    return out;
}

// Each source is sampled at the bake's own resolution, nearest texel.
static u8 SampleChannel(const WolfTexture* texture, u32 x, u32 y, u32 channel) {
    u32 sourceX = x * texture->drawWidth / BAKE_SIZE;
    u32 sourceY = y * texture->drawHeight / BAKE_SIZE;
    return texture->pixels[(sourceY * texture->drawWidth + sourceX) * 4 + channel];
}

// White texels whose alpha is the product of the sources' channels: TP multiplies by them, Fast3D blends by alpha.
static const WolfTexture* Bake(SenseBake bake) {
    static u8 sPixels[SENSE_BAKE_COUNT][BAKE_SIZE * BAKE_SIZE * 4];
    static WolfTexture sBaked[SENSE_BAKE_COUNT];
    static bool sIsBaked[SENSE_BAKE_COUNT];
    if (sIsBaked[bake]) {
        return &sBaked[bake];
    }
    const WolfTexture* first = WolfDome_GetSenseTexture(kBakes[bake].first.texture);
    const WolfTexture* second = WolfDome_GetSenseTexture(kBakes[bake].second.texture);
    bool hasSecond = kBakes[bake].second.texture != BAKE_NONE;
    if (first == NULL || (hasSecond && second == NULL)) {
        return NULL;
    }
    u8* pixels = sPixels[bake];
    for (u32 y = 0; y < BAKE_SIZE; y++) {
        for (u32 x = 0; x < BAKE_SIZE; x++) {
            u32 alpha = SampleChannel(first, x, y, kBakes[bake].first.channel);
            if (hasSecond) {
                alpha = alpha * SampleChannel(second, x, y, kBakes[bake].second.channel) / 255;
            }
            u8* texel = &pixels[(y * BAKE_SIZE + x) * 4];
            memset(texel, 0xFF, 3);
            texel[3] = (u8)alpha;
        }
    }
    WolfTexture* baked = &sBaked[bake];
    *baked = *first;
    baked->key = NULL;
    baked->pixels = pixels;
    baked->width = BAKE_SIZE;
    baked->height = BAKE_SIZE;
    baked->drawWidth = BAKE_SIZE;
    baked->drawHeight = BAKE_SIZE;
    sIsBaked[bake] = true;
    return baked;
}

const WolfTexture* GetBakedSenseTexture(SenseBake bake) {
    if (bake >= SENSE_BAKE_COUNT) {
        return NULL;
    }
    return Bake(bake);
}

static u32 Log2(u32 value) {
    u32 bits = 0;
    while ((1u << bits) < value) {
        bits++;
    }
    return bits;
}

static u32 ToTileWrap(u8 wrap) {
    switch (wrap) {
        case WOLF_WRAP_CLAMP:
            return G_TX_CLAMP;
        case WOLF_WRAP_MIRROR:
            return G_TX_MIRROR | G_TX_WRAP;
        case WOLF_WRAP_REPEAT:
            return G_TX_WRAP;
        default:
            return G_TX_CLAMP;
    }
}

bool BeginSenseQuads(PlayState* play, SenseQuads* quads, const WolfTexture* texture, u32 capacity) {
    quads->texture = texture;
    quads->vertices = Graph_Alloc(play->state.gfxCtx, capacity * 4 * sizeof(Vtx));
    quads->count = 0;
    quads->capacity = capacity;
    quads->isOnScreen = false;
    quads->anchor = play->view.eye;
    quads->units = WORLD_VERTEX_UNITS;
    return quads->vertices != NULL;
}

bool BeginScreenQuads(PlayState* play, SenseQuads* quads, const WolfTexture* texture, u32 capacity) {
    bool isReady = BeginSenseQuads(play, quads, texture, capacity);
    quads->isOnScreen = true;
    quads->anchor = (Vec3f){ 0.0f, 0.0f, 0.0f };
    quads->units = SCREEN_VERTEX_UNITS;
    return isReady;
}

static s16 ToVertexUnit(f32 value) {
    return (s16)CLAMP(value, -32768.0f, 32767.0f);
}

void AddSenseQuad(SenseQuads* quads, const SenseQuad* quad) {
    if (quads->count >= quads->capacity) {
        return;
    }
    Vtx* out = &quads->vertices[quads->count * 4];
    u32 width = quads->texture != NULL ? quads->texture->drawWidth : 1;
    u32 height = quads->texture != NULL ? quads->texture->drawHeight : 1;
    for (s32 i = 0; i < 4; i++) {
        memset(&out[i], 0, sizeof(Vtx));
        const Vec3f* corner = &quad->corners[i];
        out[i].v.ob[0] = ToVertexUnit((corner->x - quads->anchor.x) * quads->units);
        out[i].v.ob[1] = ToVertexUnit((corner->y - quads->anchor.y) * quads->units);
        out[i].v.ob[2] = ToVertexUnit((corner->z - quads->anchor.z) * quads->units);
        out[i].v.tc[0] = ToVertexUnit(quad->uvs[i][0] * width * 32.0f);
        out[i].v.tc[1] = ToVertexUnit(quad->uvs[i][1] * height * 32.0f);
        out[i].v.cn[0] = quad->color.r;
        out[i].v.cn[1] = quad->color.g;
        out[i].v.cn[2] = quad->color.b;
        out[i].v.cn[3] = quad->color.a;
    }
    quads->count++;
}

static Gfx* SetCombine(Gfx* gfx, SenseCombine combine) {
    switch (combine) {
        case SENSE_COMBINE_DARKEN:
            gDPSetCombineLERP(gfx++, 0, 0, 0, 0, 1, TEXEL0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
            break;
        case SENSE_COMBINE_GRAIN:
            gDPSetCombineLERP(gfx++, 0, 0, 0, SHADE, TEXEL0, 0, TEXEL0, 0, 0, 0, 0, COMBINED, COMBINED, 0, SHADE, 0);
            break;
        case SENSE_COMBINE_PRIM_ENV:
            gDPSetCombineLERP(gfx++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, SHADE, 0, 0, 0, 0,
                              COMBINED, 0, 0, 0, COMBINED);
            break;
        case SENSE_COMBINE_FLAT:
            gDPSetCombineLERP(gfx++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
            break;
        case SENSE_COMBINE_SHADE:
        default:
            gDPSetCombineLERP(gfx++, 0, 0, 0, SHADE, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
            break;
    }
    return gfx;
}

static Gfx* LoadTexture(Gfx* gfx, const WolfTexture* texture) {
    if (texture == NULL) {
        gSPTexture(gfx++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        return gfx;
    }
    gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureTile(gfx++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, texture->drawWidth, texture->drawHeight, 0,
                       0, texture->drawWidth - 1, texture->drawHeight - 1, 0, ToTileWrap(texture->wrapS),
                       ToTileWrap(texture->wrapT), Log2(texture->drawWidth), Log2(texture->drawHeight), G_TX_NOLOD,
                       G_TX_NOLOD);
    return gfx;
}

static Gfx* LoadModelMatrix(PlayState* play, Gfx* gfx, const SenseQuads* quads) {
    if (quads->isOnScreen) {
        gSPMatrix(gfx++, &WOLF_IDENTITY_MTX, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    }
    Matrix_Translate(quads->anchor.x, quads->anchor.y, quads->anchor.z, MTXMODE_NEW);
    Matrix_Scale(1.0f / quads->units, 1.0f / quads->units, 1.0f / quads->units, MTXMODE_APPLY);
    gSPMatrix(gfx++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    return gfx;
}

// The screen pass loads an identity projection; the world's goes back for whatever draws after it.
static Gfx* RestoreProjection(PlayState* play, Gfx* gfx) {
    bool isMirrored = CVarGetInteger(WOLF_MIRRORED_WORLD_CVAR, 0) != 0;
    gSPMatrix(gfx++, isMirrored ? WOLF_MIRROR_PROJECTION(&play->view) : play->view.projectionPtr,
              G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(gfx++, play->view.viewingPtr, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_PROJECTION);
    return gfx;
}

void DrawSenseQuads(PlayState* play, const SenseQuads* quads, const SenseLook* look) {
    if (quads->count == 0) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx* gfx = POLY_XLU_DISP;
    gDPPipeSync(gfx++);
    Matrix_Push();
    gfx = LoadModelMatrix(play, gfx, quads);
    Matrix_Pop();
    gSPLoadGeometryMode(gfx++, G_SHADE | G_SHADING_SMOOTH | (look->isZTested ? G_ZBUFFER : 0));
    gDPSetCycleType(gfx++, G_CYC_2CYCLE);
    gDPSetRenderMode(gfx++, G_RM_PASS, look->isZTested ? G_RM_ZB_XLU_SURF2 : G_RM_XLU_SURF2);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gfx = SetCombine(gfx, look->combine);
    gDPSetPrimColor(gfx++, 0, 0, look->prim.r, look->prim.g, look->prim.b, look->prim.a);
    gDPSetEnvColor(gfx++, look->env.r, look->env.g, look->env.b, look->env.a);
    gfx = LoadTexture(gfx, quads->texture);
    for (u32 first = 0; first < quads->count; first += QUADS_PER_LOAD) {
        u32 count = MIN(QUADS_PER_LOAD, quads->count - first);
        gSPVertex(gfx++, (uintptr_t)&quads->vertices[first * 4], count * 4, 0);
        for (u32 q = 0; q < count; q++) {
            gSP2Triangles(gfx++, q * 4, q * 4 + 1, q * 4 + 2, 0, q * 4, q * 4 + 2, q * 4 + 3, 0);
        }
    }
    if (quads->isOnScreen) {
        gfx = RestoreProjection(play, gfx);
    }
    POLY_XLU_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
}
