#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "wolf_dome.h"

#define FLOOR_MATERIAL 0
#define BAND_MATERIAL 1
#define TEX_MATRIX_SLOTS 2
#define COLOR_C1 1
#define COLOR_C2 2
#define LIGHT_WORLD_COLOR_FRAME 0
#define BAND_ALPHA_CUTOFF (150.0f / 255.0f)
#define DOME_VERTS_PER_LOAD 30
// mat_yoko's layers repeat every 1 and 2 units of U around the ring, so two units bake the whole band.
#define BAND_BAKE_PERIOD 2.0f
#define BAND_BAKE_WIDTH 128
#define BAND_BAKE_HEIGHT 64
#define BAND_BAKE_WIDTH_BITS 7
#define BAND_BAKE_HEIGHT_BITS 6

typedef struct {
    f32 scale[2];
    f32 rotation;
    f32 translation[2];
} TexMatrixFrame;

typedef struct {
    f32 center[2];
    f32 frames;
} TexMatrixTrack;

typedef struct {
    u32 firstVertex;
    u32 vertexCount;
    u32 texture;
    u8 c1[4];
    u8 c2[4];
    TexMatrixTrack tracks[TEX_MATRIX_SLOTS];
    u32 trackCount;
    u32 frameOffset;
    Vtx* vertices;
} DomePart;

static SkinnedModel sDome;
static DomePart sFloor;
static DomePart sBand;
static u32 sTexMatrixFrameCount;
static f32 sBandUvMin[2];
static u32 sBandPixels[BAND_BAKE_WIDTH * BAND_BAKE_HEIGHT];
static bool sIsLoaded;
static bool sHasFailed;

static f32 ReadF32(const u8* p) {
    f32 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static s16 ReadS16(const u8* p) {
    s16 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static u8 ToColorByte(s16 component) {
    return (u8)CLAMP(component, 0, 255);
}

static void ReadTevColor(const u8* registers, s32 index, u8 out[4]) {
    const u8* color = registers + index * WOLF_BLOB_TEV_REGISTER_SIZE;
    for (s32 i = 0; i < 4; i++) {
        out[i] = ToColorByte(ReadS16(color + i * 2));
    }
}

// TP holds the BRK on frame 1 in twilight and on frame 0 elsewhere (setWolfLockDomeModel); OoT has no twilight.
static bool ReadPartAnimation(u32 material, DomePart* part) {
    const u8* blob = sDome.blob;
    u32 section = SkinnedModel_GetBlobField(&sDome, WOLF_BLOB_MATERIAL_ANIMATIONS);
    u32 entry = section + WOLF_BLOB_MATERIAL_ANIMATIONS_HEADER_SIZE + material * WOLF_BLOB_MATERIAL_ANIMATION_SIZE;
    if (section == 0 || !SkinnedModel_IsInBlob(&sDome, entry, WOLF_BLOB_MATERIAL_ANIMATION_SIZE)) {
        return false;
    }
    u32 slots = blob[entry + 1];
    u32 registers = SkinnedModel_ReadU32(blob + entry + 4) +
                    LIGHT_WORLD_COLOR_FRAME * WOLF_BLOB_TEV_REGISTER_COUNT * WOLF_BLOB_TEV_REGISTER_SIZE;
    u32 centers = SkinnedModel_ReadU32(blob + entry + 8);
    u32 frames = SkinnedModel_ReadU32(blob + entry + 12);
    u32 frameBytes = sTexMatrixFrameCount * slots * WOLF_BLOB_TEX_MATRIX_FRAME_SIZE;
    if (slots == 0 || slots > TEX_MATRIX_SLOTS ||
        !SkinnedModel_IsInBlob(&sDome, registers, WOLF_BLOB_TEV_REGISTER_COUNT * WOLF_BLOB_TEV_REGISTER_SIZE) ||
        !SkinnedModel_IsInBlob(&sDome, centers, slots * WOLF_BLOB_TEX_MATRIX_CENTER_SIZE) ||
        !SkinnedModel_IsInBlob(&sDome, frames, frameBytes)) {
        return false;
    }
    ReadTevColor(blob + registers, COLOR_C1, part->c1);
    ReadTevColor(blob + registers, COLOR_C2, part->c2);
    part->trackCount = slots;
    part->frameOffset = frames;
    for (u32 slot = 0; slot < slots; slot++) {
        part->tracks[slot].center[0] = ReadF32(blob + centers + slot * WOLF_BLOB_TEX_MATRIX_CENTER_SIZE);
        part->tracks[slot].center[1] = ReadF32(blob + centers + slot * WOLF_BLOB_TEX_MATRIX_CENTER_SIZE + 4);
    }
    return true;
}

static TexMatrixFrame ReadTexMatrixFrame(const DomePart* part, u32 frame, u32 slot) {
    const u8* entry =
        sDome.blob + part->frameOffset + (frame * part->trackCount + slot) * WOLF_BLOB_TEX_MATRIX_FRAME_SIZE;
    TexMatrixFrame out;
    out.scale[0] = ReadF32(entry);
    out.scale[1] = ReadF32(entry + 4);
    out.rotation = ReadF32(entry + 8);
    out.translation[0] = ReadF32(entry + 12);
    out.translation[1] = ReadF32(entry + 16);
    return out;
}

// J3D samples the BTK at fractional frames; it loops back to 0 when the frame reaches the last one.
static TexMatrixFrame SampleTexMatrix(const DomePart* part, f32 frame, u32 slot) {
    f32 period = (f32)(sTexMatrixFrameCount - 1);
    f32 wrapped = fmodf(frame, period);
    u32 first = (u32)wrapped;
    f32 t = wrapped - first;
    TexMatrixFrame a = ReadTexMatrixFrame(part, first, slot);
    TexMatrixFrame b = ReadTexMatrixFrame(part, MIN(first + 1, sTexMatrixFrameCount - 1), slot);
    TexMatrixFrame out;
    out.scale[0] = a.scale[0] + (b.scale[0] - a.scale[0]) * t;
    out.scale[1] = a.scale[1] + (b.scale[1] - a.scale[1]) * t;
    out.rotation = a.rotation + (b.rotation - a.rotation) * t;
    out.translation[0] = a.translation[0] + (b.translation[0] - a.translation[0]) * t;
    out.translation[1] = a.translation[1] + (b.translation[1] - a.translation[1]) * t;
    return out;
}

// s_ball_yami's matrices are plain ones: neither the BMD's info nor the BTK's calc type selects Maya, so
// J3DTexMtx::calcTexMtx's default case runs J3DGetTextureMtxOld about the track's center.
static void ApplyTexMatrix(const TexMatrixFrame* matrix, const f32 center[2], const f32 uv[2], f32 out[2]) {
    f32 radians = matrix->rotation * (M_PI / 180.0f);
    f32 cr = cosf(radians);
    f32 sr = sinf(radians);
    f32 cx = matrix->scale[0] * cr;
    f32 sx = matrix->scale[0] * sr;
    f32 sy = matrix->scale[1] * sr;
    f32 cy = matrix->scale[1] * cr;
    out[0] = cx * uv[0] - sx * uv[1] + (-cx * center[0] + sx * center[1]) + center[0] + matrix->translation[0];
    out[1] = sy * uv[0] + cy * uv[1] + (-sy * center[0] - cy * center[1]) + center[1] + matrix->translation[1];
}

static f32 WrapCoordinate(f32 value, u8 wrap) {
    if (wrap == WOLF_WRAP_CLAMP) {
        return CLAMP(value, 0.0f, 1.0f);
    }
    return value - floorf(value);
}

static u32 WrapTexel(s32 texel, u32 size, u8 wrap) {
    if (wrap == WOLF_WRAP_CLAMP) {
        return (u32)CLAMP(texel, 0, (s32)size - 1);
    }
    return (u32)(((texel % (s32)size) + (s32)size) % (s32)size);
}

static f32 ReadIntensity(const WolfTexture* texture, u32 x, u32 y) {
    return texture->pixels[(y * texture->drawWidth + x) * 4] / 255.0f;
}

// The dome's textures are intensity formats, so TEXC and TEXA are both the red channel; GX filters them linearly.
static f32 SampleIntensity(const WolfTexture* texture, const f32 uv[2]) {
    f32 x = WrapCoordinate(uv[0], texture->wrapS) * texture->drawWidth - 0.5f;
    f32 y = WrapCoordinate(uv[1], texture->wrapT) * texture->drawHeight - 0.5f;
    s32 x0 = (s32)floorf(x);
    s32 y0 = (s32)floorf(y);
    f32 tx = x - x0;
    f32 ty = y - y0;
    u32 left = WrapTexel(x0, texture->drawWidth, texture->wrapS);
    u32 right = WrapTexel(x0 + 1, texture->drawWidth, texture->wrapS);
    u32 top = WrapTexel(y0, texture->drawHeight, texture->wrapT);
    u32 bottom = WrapTexel(y0 + 1, texture->drawHeight, texture->wrapT);
    f32 upper = ReadIntensity(texture, left, top) * (1.0f - tx) + ReadIntensity(texture, right, top) * tx;
    f32 lower = ReadIntensity(texture, left, bottom) * (1.0f - tx) + ReadIntensity(texture, right, bottom) * tx;
    return upper * (1.0f - ty) + lower * ty;
}

static u32 PackPixel(f32 r, f32 g, f32 b, f32 a) {
    u8 bytes[4] = { (u8)(CLAMP(r, 0.0f, 1.0f) * 255.0f), (u8)(CLAMP(g, 0.0f, 1.0f) * 255.0f),
                    (u8)(CLAMP(b, 0.0f, 1.0f) * 255.0f), (u8)(CLAMP(a, 0.0f, 1.0f) * 255.0f) };
    u32 pixel;
    memcpy(&pixel, bytes, sizeof(pixel));
    return pixel;
}

static u32 Log2(u32 value) {
    u32 bits = 0;
    while ((1u << bits) < value) {
        bits++;
    }
    return bits;
}

static f32 MixChannel(u8 from, u8 to, f32 t) {
    return (from + (to - from) * t) / 255.0f;
}

// mat_yoko: stage 0 keeps layer 0; stage 1 colours by layer 1 and adds the alphas; stage 2 multiplies the colour by
// that alpha; the alpha test keeps 150 and up; the blend then uses the alpha a second time.
static void BakeBand(f32 frame) {
    const WolfTexture* texture = &sDome.textures[sBand.texture];
    TexMatrixFrame first = SampleTexMatrix(&sBand, frame, 0);
    TexMatrixFrame second = SampleTexMatrix(&sBand, frame, 1);
    for (s32 y = 0; y < BAND_BAKE_HEIGHT; y++) {
        for (s32 x = 0; x < BAND_BAKE_WIDTH; x++) {
            f32 uv[2] = { sBandUvMin[0] + (x + 0.5f) / BAND_BAKE_WIDTH * BAND_BAKE_PERIOD,
                          sBandUvMin[1] + (y + 0.5f) / BAND_BAKE_HEIGHT };
            f32 firstUv[2];
            f32 secondUv[2];
            ApplyTexMatrix(&first, sBand.tracks[0].center, uv, firstUv);
            ApplyTexMatrix(&second, sBand.tracks[1].center, uv, secondUv);
            f32 layer = SampleIntensity(texture, secondUv);
            f32 alpha = MIN(SampleIntensity(texture, firstUv) + layer, 1.0f);
            bool isCutOut = alpha < BAND_ALPHA_CUTOFF;
            sBandPixels[y * BAND_BAKE_WIDTH + x] =
                PackPixel(MixChannel(sBand.c2[0], sBand.c1[0], layer) * alpha,
                          MixChannel(sBand.c2[1], sBand.c1[1], layer) * alpha,
                          MixChannel(sBand.c2[2], sBand.c1[2], layer) * alpha, isCutOut ? 0.0f : alpha);
        }
    }
}

static s16 ToTexel(f32 uv, f32 size) {
    return (s16)CLAMP(uv * size * 32.0f, -32768.0f, 32767.0f);
}

static bool AllocatePartVertices(DomePart* part) {
    part->vertices = calloc(part->vertexCount, sizeof(Vtx));
    if (part->vertices == NULL) {
        return false;
    }
    for (u32 v = 0; v < part->vertexCount; v++) {
        const WolfVertex* vertex = &sDome.vertices[part->firstVertex + v];
        Vtx* out = &part->vertices[v];
        out->v.ob[0] = (s16)vertex->x;
        out->v.ob[1] = (s16)vertex->y;
        out->v.ob[2] = (s16)vertex->z;
        memset(out->v.cn, 0xFF, sizeof(out->v.cn));
    }
    return true;
}

// mat_soko's matrix never animates, so its texture coordinates are transformed once and the texture drawn as is.
static void PlaceFloorUvs(void) {
    const WolfTexture* texture = &sDome.textures[sFloor.texture];
    TexMatrixFrame matrix = ReadTexMatrixFrame(&sFloor, 0, 0);
    for (u32 v = 0; v < sFloor.vertexCount; v++) {
        const WolfVertex* vertex = &sDome.vertices[sFloor.firstVertex + v];
        f32 uv[2] = { vertex->u, vertex->v };
        f32 texUv[2];
        ApplyTexMatrix(&matrix, sFloor.tracks[0].center, uv, texUv);
        sFloor.vertices[v].v.tc[0] = ToTexel(texUv[0], texture->drawWidth);
        sFloor.vertices[v].v.tc[1] = ToTexel(texUv[1], texture->drawHeight);
    }
}

static void PlaceBandUvs(void) {
    sBandUvMin[0] = 1e9f;
    sBandUvMin[1] = 1e9f;
    for (u32 v = 0; v < sBand.vertexCount; v++) {
        const WolfVertex* vertex = &sDome.vertices[sBand.firstVertex + v];
        sBandUvMin[0] = MIN(sBandUvMin[0], vertex->u);
        sBandUvMin[1] = MIN(sBandUvMin[1], vertex->v);
    }
    for (u32 v = 0; v < sBand.vertexCount; v++) {
        const WolfVertex* vertex = &sDome.vertices[sBand.firstVertex + v];
        f32 u = (vertex->u - sBandUvMin[0]) / BAND_BAKE_PERIOD;
        sBand.vertices[v].v.tc[0] = ToTexel(u, BAND_BAKE_WIDTH);
        sBand.vertices[v].v.tc[1] = ToTexel(vertex->v - sBandUvMin[1], BAND_BAKE_HEIGHT);
    }
}

static bool BuildPart(u32 material, DomePart* part) {
    const WolfMaterial* source = &sDome.materials[material];
    if (material >= sDome.materialCount || source->texture < 0 || !ReadPartAnimation(material, part)) {
        return false;
    }
    part->firstVertex = source->firstVertex;
    part->vertexCount = source->vertexCount;
    part->texture = (u32)source->texture;
    return AllocatePartVertices(part);
}

bool WolfDome_Load(const SOHModApi* api) {
    if (sIsLoaded || sHasFailed) {
        return sIsLoaded;
    }
    sHasFailed = true;
    if (!SkinnedModel_Load(&sDome, WOLF_DOME_BLOB_PATH, api)) {
        api->Log("wolf_link: missing or invalid " WOLF_DOME_BLOB_PATH);
        return false;
    }
    u32 section = SkinnedModel_GetBlobField(&sDome, WOLF_BLOB_MATERIAL_ANIMATIONS);
    if (section == 0 || !SkinnedModel_IsInBlob(&sDome, section, WOLF_BLOB_MATERIAL_ANIMATIONS_HEADER_SIZE)) {
        return false;
    }
    sTexMatrixFrameCount = (u16)(sDome.blob[section + 2] | (sDome.blob[section + 3] << 8));
    bool isBuilt = sTexMatrixFrameCount >= 2 && BuildPart(FLOOR_MATERIAL, &sFloor) &&
                   BuildPart(BAND_MATERIAL, &sBand) && sBand.trackCount == TEX_MATRIX_SLOTS;
    if (!isBuilt) {
        api->Log("wolf_link: the dome blob does not parse");
        return false;
    }
    PlaceFloorUvs();
    PlaceBandUvs();
    sHasFailed = false;
    sIsLoaded = true;
    return true;
}

static Gfx* DrawTriangles(Gfx* gfx, const DomePart* part) {
    for (u32 start = 0; start < part->vertexCount; start += DOME_VERTS_PER_LOAD) {
        u32 count = MIN(DOME_VERTS_PER_LOAD, part->vertexCount - start);
        gSPVertex(gfx++, (uintptr_t)&part->vertices[start], count, 0);
        for (u32 a = 0; a + 2 < count; a += 3) {
            gSP1Triangle(gfx++, a, a + 1, a + 2, 0);
        }
    }
    return gfx;
}

// Both materials: blend SRCALPHA / INVSRCALPHA, Z compare and update off, fog on.
static Gfx* SetDomeModes(Gfx* gfx, u32 cullMode) {
    gDPPipeSync(gfx++);
    gSPLoadGeometryMode(gfx++, G_SHADE | G_SHADING_SMOOTH | G_FOG | cullMode);
    gDPSetCycleType(gfx++, G_CYC_2CYCLE);
    gDPSetRenderMode(gfx++, G_RM_FOG_SHADE_A, G_RM_XLU_SURF2);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gSPTexture(gfx++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    return gfx;
}

// mat_soko: colour = lerp(C2, C1, TEXC); alpha = 1 - A1 * TEXA (its stage subtracts); C1 is black at half alpha.
static Gfx* DrawFloor(Gfx* gfx) {
    const WolfTexture* texture = &sDome.textures[sFloor.texture];
    gfx = SetDomeModes(gfx, G_CULL_BACK);
    gDPSetCombineLERP(gfx++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, PRIMITIVE, TEXEL0, 1, 0, 0, 0, COMBINED, 0,
                      0, 0, COMBINED);
    gDPSetPrimColor(gfx++, 0, 0, sFloor.c1[0], sFloor.c1[1], sFloor.c1[2], sFloor.c1[3]);
    gDPSetEnvColor(gfx++, sFloor.c2[0], sFloor.c2[1], sFloor.c2[2], 255);
    gDPLoadTextureTile(gfx++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, texture->drawWidth, texture->drawHeight, 0,
                       0, texture->drawWidth - 1, texture->drawHeight - 1, 0,
                       texture->wrapS == WOLF_WRAP_CLAMP ? G_TX_CLAMP : G_TX_WRAP,
                       texture->wrapT == WOLF_WRAP_CLAMP ? G_TX_CLAMP : G_TX_WRAP, Log2(texture->drawWidth),
                       Log2(texture->drawHeight), G_TX_NOLOD, G_TX_NOLOD);
    return DrawTriangles(gfx, &sFloor);
}

static Gfx* DrawBand(Gfx* gfx) {
    gfx = SetDomeModes(gfx, 0);
    gDPSetCombineLERP(gfx++, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    __gSPInvalidateTexCache(gfx++, (uintptr_t)sBandPixels);
    gDPLoadTextureTile(gfx++, sBandPixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, BAND_BAKE_WIDTH, BAND_BAKE_HEIGHT, 0, 0,
                       BAND_BAKE_WIDTH - 1, BAND_BAKE_HEIGHT - 1, 0, G_TX_WRAP, G_TX_CLAMP, BAND_BAKE_WIDTH_BITS,
                       BAND_BAKE_HEIGHT_BITS, G_TX_NOLOD, G_TX_NOLOD);
    return DrawTriangles(gfx, &sBand);
}

// TP draws the dome in the middle list (setListMiddle): after the BG, before every actor and every translucent pass.
// Player draws before NPCs and enemies in OoT's opaque list, so the dome goes there, ahead of the wolf.
void WolfDome_Draw(PlayState* play, const Vec3f* center, f32 scale, f32 frame) {
    if (!sIsLoaded) {
        return;
    }
    BakeBand(frame);
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(center->x, center->y, center->z, MTXMODE_NEW);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    POLY_OPA_DISP = DrawFloor(POLY_OPA_DISP);
    POLY_OPA_DISP = DrawBand(POLY_OPA_DISP);
    CLOSE_DISPS(play->state.gfxCtx);
}

// The particle textures close the blob: the bind ones, then the sense ones.
static const WolfTexture* GetParticleTexture(u32 index) {
    u32 particleCount = WOLF_DOME_BIND_TEXTURE_COUNT + WOLF_DOME_SENSE_TEXTURE_COUNT;
    if (!sIsLoaded || index >= particleCount || sDome.textureCount < particleCount) {
        return NULL;
    }
    return &sDome.textures[sDome.textureCount - particleCount + index];
}

const WolfTexture* WolfDome_GetBindTexture(u32 bindTexture) {
    if (bindTexture >= WOLF_DOME_BIND_TEXTURE_COUNT) {
        return NULL;
    }
    return GetParticleTexture(bindTexture);
}

const WolfTexture* WolfDome_GetSenseTexture(u32 senseTexture) {
    if (senseTexture >= WOLF_DOME_SENSE_TEXTURE_COUNT) {
        return NULL;
    }
    return GetParticleTexture(WOLF_DOME_BIND_TEXTURE_COUNT + senseTexture);
}
