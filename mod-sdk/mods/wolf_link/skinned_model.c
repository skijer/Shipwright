#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "skinned_model.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>
#include "soh/ResourceManagerHelpers.h"

#define VERTS_PER_LOAD 30
#define MESH_SEGMENT 0x08
// Segmented vertex offsets count the N64's 16-byte Vtx, whatever size the port's Vtx has.
#define SEGMENTED_VTX_SIZE 16
#define MAX_REPLACEMENT_SCALE_BITS 5

static u16 ReadU16(const u8* p) {
    u16 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static s16 ReadS16(const u8* p) {
    s16 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

u32 SkinnedModel_ReadU32(const u8* p) {
    u32 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

static f32 ReadF32(const u8* p) {
    f32 value;
    memcpy(&value, p, sizeof(value));
    return value;
}

u32 SkinnedModel_GetBlobField(const SkinnedModel* model, WolfBlobField field) {
    return SkinnedModel_ReadU32(model->blob + WOLF_BLOB_FIELDS_OFFSET + field * 4);
}

bool SkinnedModel_IsInBlob(const SkinnedModel* model, u32 offset, u32 size) {
    return offset <= model->blobSize && size <= model->blobSize - offset;
}

static bool IsTableInBlob(SkinnedModel* model, WolfBlobField offsetField, u32 count, u32 entrySize) {
    u64 size = (u64)count * entrySize;
    return size <= UINT32_MAX && SkinnedModel_IsInBlob(model, SkinnedModel_GetBlobField(model, offsetField), (u32)size);
}

static bool IsPowerOfTwoTexture(u32 size) {
    return size >= 1 && size <= 1024 && (size & (size - 1)) == 0;
}

static u32 Log2(u32 value) {
    u32 bits = 0;
    while ((1u << bits) < value) {
        bits++;
    }
    return bits;
}

static const char* GetBlobName(SkinnedModel* model, u32 nameOffset) {
    u32 names = SkinnedModel_GetBlobField(model, WOLF_BLOB_NAMES);
    u32 namesSize = SkinnedModel_GetBlobField(model, WOLF_BLOB_NAMES_SIZE);
    if (nameOffset >= namesSize || memchr(model->blob + names + nameOffset, '\0', namesSize - nameOffset) == NULL) {
        return NULL;
    }
    return (const char*)model->blob + names + nameOffset;
}

static bool IsBlobHeaderValid(SkinnedModel* model) {
    if (model->blobSize < WOLF_BLOB_HEADER_SIZE || memcmp(model->blob, WOLF_BLOB_MAGIC, 8) != 0 ||
        SkinnedModel_ReadU32(model->blob + 8) != WOLF_BLOB_VERSION) {
        return false;
    }
    u32 vertexCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_VERTEX_COUNT);
    u32 boneCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_BONE_COUNT);

    // Ship pads every Blob resource with zeros, so the resource can be longer than the blob it holds.
    return SkinnedModel_GetBlobField(model, WOLF_BLOB_TOTAL_SIZE) <= model->blobSize && vertexCount > 0 &&
           vertexCount % 3 == 0 && boneCount > 0 && boneCount <= MAX_BONES &&
           SkinnedModel_GetBlobField(model, WOLF_BLOB_CLIP_COUNT) > 0 &&
           IsTableInBlob(model, WOLF_BLOB_VERTICES, vertexCount, WOLF_BLOB_VERTEX_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_WEIGHTS, vertexCount, WOLF_BLOB_WEIGHT_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_JOINTS, boneCount, WOLF_BLOB_JOINT_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_INVERSE_BINDS, boneCount, WOLF_BLOB_INVERSE_BIND_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_MATERIALS, SkinnedModel_GetBlobField(model, WOLF_BLOB_MATERIAL_COUNT),
                         WOLF_BLOB_MATERIAL_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_TEXTURES, SkinnedModel_GetBlobField(model, WOLF_BLOB_TEXTURE_COUNT),
                         WOLF_BLOB_TEXTURE_SIZE) &&
           IsTableInBlob(model, WOLF_BLOB_CLIPS, SkinnedModel_GetBlobField(model, WOLF_BLOB_CLIP_COUNT),
                         WOLF_BLOB_CLIP_SIZE) &&
           SkinnedModel_IsInBlob(model, SkinnedModel_GetBlobField(model, WOLF_BLOB_NAMES),
                                 SkinnedModel_GetBlobField(model, WOLF_BLOB_NAMES_SIZE));
}

// WolfVertex is padded, so the packed 24-byte records are unpacked field by field.
static bool UnpackVertices(SkinnedModel* model) {
    u32 offset = SkinnedModel_GetBlobField(model, WOLF_BLOB_VERTICES);
    model->vertices = calloc(model->vertexCount, sizeof(WolfVertex));
    if (model->vertices == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->vertexCount; i++) {
        const u8* v = model->blob + offset + i * WOLF_BLOB_VERTEX_SIZE;
        WolfVertex* out = &model->vertices[i];
        out->x = ReadF32(v + 0);
        out->y = ReadF32(v + 4);
        out->z = ReadF32(v + 8);
        out->normalX = (s8)v[12];
        out->normalY = (s8)v[13];
        out->normalZ = (s8)v[14];
        out->alpha = v[15];
        out->u = ReadF32(v + 16);
        out->v = ReadF32(v + 20);
    }
    return true;
}

static bool BuildBoneOrder(SkinnedModel* model) {
    u32 offset = SkinnedModel_GetBlobField(model, WOLF_BLOB_JOINTS);
    bool placed[MAX_BONES] = { false };
    u32 count = 0;

    for (u32 bone = 0; bone < model->boneCount; bone++) {
        const u8* joint = model->blob + offset + bone * WOLF_BLOB_JOINT_SIZE;
        model->boneParent[bone] = ReadS16(joint);
        model->boneCompensatesScale[bone] = ReadU16(joint + 2) & WOLF_JOINT_SCALE_COMPENSATION;
        if (model->boneParent[bone] >= (s16)model->boneCount) {
            return false;
        }
    }
    while (count < model->boneCount) {
        u32 before = count;
        for (u32 bone = 0; bone < model->boneCount; bone++) {
            s16 parent = model->boneParent[bone];
            if (placed[bone] || (parent >= 0 && !placed[parent])) {
                continue;
            }
            model->boneOrder[count] = (u8)bone;
            count++;
            placed[bone] = true;
        }
        if (count == before) {
            return false;
        }
    }
    return true;
}

static bool ParseTextures(SkinnedModel* model) {
    u32 entries = SkinnedModel_GetBlobField(model, WOLF_BLOB_TEXTURES);
    model->textureCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_TEXTURE_COUNT);
    model->textures = calloc(MAX(model->textureCount, 1), sizeof(WolfTexture));
    if (model->textures == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->textureCount; i++) {
        const u8* entry = model->blob + entries + i * WOLF_BLOB_TEXTURE_SIZE;
        WolfTexture* texture = &model->textures[i];
        texture->key = GetBlobName(model, SkinnedModel_ReadU32(entry));
        texture->width = ReadU16(entry + 4);
        texture->height = ReadU16(entry + 6);
        texture->wrapS = entry[8];
        texture->wrapT = entry[9];
        u32 pixels = SkinnedModel_ReadU32(entry + 12);
        if (texture->key == NULL || !IsPowerOfTwoTexture(texture->width) || !IsPowerOfTwoTexture(texture->height) ||
            !SkinnedModel_IsInBlob(model, pixels, texture->width * texture->height * 4)) {
            return false;
        }
        texture->pixels = model->blob + pixels;
        texture->drawWidth = texture->width;
        texture->drawHeight = texture->height;
    }
    return true;
}

static bool ParseMaterials(SkinnedModel* model) {
    u32 entries = SkinnedModel_GetBlobField(model, WOLF_BLOB_MATERIALS);
    model->materialCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_MATERIAL_COUNT);
    model->materials = calloc(MAX(model->materialCount, 1), sizeof(WolfMaterial));
    if (model->materials == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->materialCount; i++) {
        const u8* entry = model->blob + entries + i * WOLF_BLOB_MATERIAL_SIZE;
        WolfMaterial* material = &model->materials[i];
        material->firstVertex = SkinnedModel_ReadU32(entry);
        material->vertexCount = SkinnedModel_ReadU32(entry + 4);
        material->texture = (s32)SkinnedModel_ReadU32(entry + 8);
        memcpy(material->color, entry + 12, sizeof(material->color));
        material->flags = SkinnedModel_ReadU32(entry + 16);
        material->name = GetBlobName(model, SkinnedModel_ReadU32(entry + 20));
        material->isVisible = !(material->flags & WOLF_MATERIAL_HIDDEN);
        material->shownTexture = material->texture;
        if (material->name == NULL || material->firstVertex > model->vertexCount ||
            material->vertexCount > model->vertexCount - material->firstVertex || material->vertexCount % 3 != 0 ||
            material->texture >= (s32)model->textureCount) {
            return false;
        }
    }
    return true;
}

static bool IsEnvLerpTextureValid(const SkinnedModel* model, s32 texture) {
    return texture >= 0 && (u32)texture < model->textureCount;
}

// The glow texel is read with the material's own UVs, so both textures must have the same size.
static bool ParseMaterialTevs(SkinnedModel* model) {
    u32 entries = SkinnedModel_GetBlobField(model, WOLF_BLOB_MATERIAL_TEVS);
    if (!IsTableInBlob(model, WOLF_BLOB_MATERIAL_TEVS, model->materialCount, WOLF_BLOB_MATERIAL_TEV_SIZE)) {
        return false;
    }
    for (u32 i = 0; i < model->materialCount; i++) {
        const u8* entry = model->blob + entries + i * WOLF_BLOB_MATERIAL_TEV_SIZE;
        WolfMaterial* material = &model->materials[i];
        WolfEnvLerp* tev = &material->envLerp;
        if (entry[0] != WOLF_TEV_ENV_LERP || material->texture < 0) {
            continue;
        }
        tev->envTexture = ReadS16(entry + 2);
        tev->glowTexture = ReadS16(entry + 4);
        tev->envScale = ReadF32(entry + 8);
        memcpy(&tev->colors.low, entry + 12, sizeof(Color_RGB8));
        memcpy(&tev->colors.high, entry + 16, sizeof(Color_RGB8));
        memcpy(&tev->colors.glow, entry + 20, sizeof(Color_RGB8));
        const WolfTexture* texel = &model->textures[material->texture];
        bool isGlowValid = tev->glowTexture < 0 || (IsEnvLerpTextureValid(model, tev->glowTexture) &&
                                                    model->textures[tev->glowTexture].width == texel->width &&
                                                    model->textures[tev->glowTexture].height == texel->height);
        tev->isUsed = IsEnvLerpTextureValid(model, tev->envTexture) && isGlowValid;
    }
    return true;
}

static bool ParseClips(SkinnedModel* model) {
    u32 entries = SkinnedModel_GetBlobField(model, WOLF_BLOB_CLIPS);

    model->clips = calloc(model->clipCount, sizeof(WolfClip));
    if (model->clips == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->clipCount; i++) {
        const u8* entry = model->blob + entries + i * WOLF_BLOB_CLIP_SIZE;
        u16 frameCount = ReadU16(entry + 4);
        u32 frameOffset = SkinnedModel_ReadU32(entry + 8);
        u64 bytes = (u64)frameCount * model->boneCount * WOLF_BLOB_BONE_FRAME_SIZE;
        model->clips[i].name = GetBlobName(model, SkinnedModel_ReadU32(entry));
        if (model->clips[i].name == NULL || frameCount == 0 || bytes > UINT32_MAX || frameOffset % 4 != 0 ||
            !SkinnedModel_IsInBlob(model, frameOffset, (u32)bytes)) {
            return false;
        }
        model->clips[i].frameCount = frameCount;
        model->clips[i].frames = (const WolfBoneFrame*)(model->blob + frameOffset);
    }
    return true;
}

static bool ParseTextureAnimations(SkinnedModel* model) {
    u32 section = SkinnedModel_GetBlobField(model, WOLF_BLOB_TEXTURE_ANIMATIONS);
    if (!SkinnedModel_IsInBlob(model, section, 4)) {
        return false;
    }
    model->textureAnimationCount = SkinnedModel_ReadU32(model->blob + section);
    if (!SkinnedModel_IsInBlob(model, section + 4, model->textureAnimationCount * WOLF_BLOB_TEXTURE_ANIMATION_SIZE)) {
        return false;
    }
    model->textureAnimations = calloc(MAX(model->textureAnimationCount, 1), sizeof(WolfTextureAnimation));
    if (model->textureAnimations == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->textureAnimationCount; i++) {
        const u8* entry = model->blob + section + 4 + i * WOLF_BLOB_TEXTURE_ANIMATION_SIZE;
        WolfTextureAnimation* animation = &model->textureAnimations[i];
        animation->name = GetBlobName(model, SkinnedModel_ReadU32(entry));
        animation->frameCount = ReadU16(entry + 4);
        animation->trackCount = ReadU16(entry + 6);
        u32 tracks = SkinnedModel_ReadU32(entry + 8);
        if (animation->name == NULL || animation->frameCount == 0 ||
            !SkinnedModel_IsInBlob(model, tracks, animation->trackCount * WOLF_BLOB_TEXTURE_TRACK_SIZE)) {
            return false;
        }
        animation->tracks = model->blob + tracks;
        for (u32 t = 0; t < animation->trackCount; t++) {
            const u8* track = animation->tracks + t * WOLF_BLOB_TEXTURE_TRACK_SIZE;
            u32 valueSize = track[2] == WOLF_TEXTURE_TRACK_PATTERN ? 2 : 8;
            if (ReadU16(track) >= model->materialCount ||
                !SkinnedModel_IsInBlob(model, SkinnedModel_ReadU32(track + 4), animation->frameCount * valueSize)) {
                return false;
            }
        }
    }
    return true;
}

static bool ParseClipSounds(SkinnedModel* model) {
    u32 section = SkinnedModel_GetBlobField(model, WOLF_BLOB_CLIP_SOUNDS);
    if (!SkinnedModel_IsInBlob(model, section, 4)) {
        return false;
    }
    model->clipSoundCount = SkinnedModel_ReadU32(model->blob + section);
    if (!SkinnedModel_IsInBlob(model, section + 4, model->clipSoundCount * WOLF_BLOB_CLIP_SOUND_SIZE)) {
        return false;
    }
    model->clipSounds = calloc(MAX(model->clipSoundCount, 1), sizeof(WolfClipSound));
    if (model->clipSounds == NULL) {
        return false;
    }
    for (u32 i = 0; i < model->clipSoundCount; i++) {
        const u8* entry = model->blob + section + 4 + i * WOLF_BLOB_CLIP_SOUND_SIZE;
        WolfClipSound* sound = &model->clipSounds[i];
        sound->clip = ReadU16(entry);
        sound->volume = entry[2];
        sound->frame = ReadF32(entry + 4);
        sound->pitch = ReadF32(entry + 8);
        sound->name = GetBlobName(model, SkinnedModel_ReadU32(entry + 12));
        if (sound->name == NULL || sound->clip >= model->clipCount) {
            return false;
        }
    }
    return true;
}

static bool GetReplacementShift(u32 original, u32 replacement, u8* shift) {
    if (replacement < original || replacement % original != 0 || !IsPowerOfTwoTexture(replacement / original)) {
        return false;
    }
    u32 scaleBits = Log2(replacement / original);
    *shift = scaleBits == 0 ? 0 : (u8)(16 - scaleBits);
    return scaleBits <= MAX_REPLACEMENT_SCALE_BITS;
}

// Kept for the whole session like the blob: the display lists point at the replacement pixels.
static void ApplyTextureReplacements(SkinnedModel* model, const SOHModApi* api) {
    if (model->textureCount == 0 || !SOH_MOD_API_HAS(api, ReadModsFolderFiles)) {
        return;
    }
    const char** keys = calloc(model->textureCount, sizeof(const char*));
    model->replacements = calloc(model->textureCount, sizeof(WolfTextureReplacement));
    if (keys == NULL || model->replacements == NULL) {
        free(keys);
        return;
    }
    for (u32 i = 0; i < model->textureCount; i++) {
        keys[i] = model->textures[i].key;
    }
    TexturePacks_Find(api, keys, model->textureCount, model->replacements);
    free(keys);
    for (u32 i = 0; i < model->textureCount; i++) {
        const WolfTextureReplacement* replacement = &model->replacements[i];
        WolfTexture* texture = &model->textures[i];
        if (replacement->rgba8 == NULL) {
            continue;
        }
        u8 shiftS;
        u8 shiftT;
        if (!GetReplacementShift(texture->width, replacement->width, &shiftS) ||
            !GetReplacementShift(texture->height, replacement->height, &shiftT)) {
            api->Log("wolf_link: a texture pack replacement is not a power-of-two scale of the original; skipped");
            continue;
        }
        texture->pixels = replacement->rgba8;
        texture->drawWidth = replacement->width;
        texture->drawHeight = replacement->height;
        texture->shiftS = shiftS;
        texture->shiftT = shiftT;
    }
}

static u32 ToTileWrap(u8 wrap) {
    switch (wrap) {
        case WOLF_WRAP_CLAMP:
            return G_TX_CLAMP | G_TX_NOMIRROR;
        case WOLF_WRAP_MIRROR:
            return G_TX_WRAP | G_TX_MIRROR;
        case WOLF_WRAP_REPEAT:
        default:
            return G_TX_WRAP | G_TX_NOMIRROR;
    }
}

static Gfx* LoadTexture(Gfx* gfx, const WolfTexture* texture, u32 tile, u32 tmem) {
    gDPLoadMultiTile(gfx++, texture->pixels, tmem, tile, G_IM_FMT_RGBA, G_IM_SIZ_32b, texture->drawWidth,
                     texture->drawHeight, 0, 0, texture->drawWidth - 1, texture->drawHeight - 1, 0,
                     ToTileWrap(texture->wrapS), ToTileWrap(texture->wrapT), Log2(texture->drawWidth),
                     Log2(texture->drawHeight), texture->shiftS, texture->shiftT);
    return gfx;
}

static Gfx* EmitMaterial(SkinnedModel* model, Gfx* gfx, const WolfMaterial* material) {
    bool isTextured = material->shownTexture >= 0;
    bool isTranslucent = material->flags & WOLF_MATERIAL_TRANSLUCENT;
    bool isAlphaTested = material->flags & WOLF_MATERIAL_ALPHA_TEST;
    u32 geometryMode = G_SHADING_SMOOTH | G_LIGHTING | G_SHADE | G_FOG | G_ZBUFFER;
    if (!(material->flags & WOLF_MATERIAL_DOUBLE_SIDED) && CVarGetInteger("gMods.WolfLink.CullBack", 1)) {
        geometryMode |= G_CULL_BACK;
    }

    gDPPipeSync(gfx++);
    gSPLoadGeometryMode(gfx++, geometryMode);
    // TP's textures are authored for a TEV that scales texel x light by 4 under dimmer lights than OoT's:
    // the second cycle adds the lit colour times PRIMITIVE back onto itself, up to twice as bright.
    if (!isTextured) {
        gDPSetCombineLERP(gfx++, ENVIRONMENT, 0, SHADE, 0, 0, 0, 0, ENVIRONMENT, COMBINED, 0, PRIMITIVE, COMBINED, 0, 0,
                          0, COMBINED);
    } else if (isTranslucent || isAlphaTested) {
        gDPSetCombineLERP(gfx++, TEXEL0, 0, SHADE, 0, 0, 0, 0, TEXEL0, COMBINED, 0, PRIMITIVE, COMBINED, 0, 0, 0,
                          COMBINED);
    } else {
        gDPSetCombineLERP(gfx++, TEXEL0, 0, SHADE, 0, 0, 0, 0, 1, COMBINED, 0, PRIMITIVE, COMBINED, 0, 0, 0, COMBINED);
    }
    gSPSetOtherMode(gfx++, G_SETOTHERMODE_H, 4, 20,
                    G_TF_BILERP | G_TC_FILT | G_TP_PERSP | G_TT_NONE | G_AD_NOISE | G_PM_NPRIMITIVE | G_CK_NONE |
                        G_TD_CLAMP | G_CYC_2CYCLE | G_CD_MAGICSQ | G_TL_TILE);
    if (isTranslucent) {
        gSPSetOtherMode(gfx++, G_SETOTHERMODE_L, 0, 32, G_RM_FOG_SHADE_A | G_AC_NONE | G_RM_AA_ZB_XLU_SURF2);
    } else if (isAlphaTested) {
        gSPSetOtherMode(gfx++, G_SETOTHERMODE_L, 0, 32,
                        G_RM_FOG_SHADE_A | G_AC_NONE | G_RM_AA_ZB_TEX_EDGE2 | G_ZS_PIXEL);
    } else {
        gSPSetOtherMode(gfx++, G_SETOTHERMODE_L, 0, 32,
                        G_RM_FOG_SHADE_A | G_AC_NONE | G_RM_AA_ZB_OPA_SURF2 | G_ZS_PIXEL);
    }
    gSPTexture(gfx++, 65535, 65535, 0, G_TX_RENDERTILE, isTextured ? G_ON : G_OFF);
    gDPSetPrimColor(gfx++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gfx++, material->color[0], material->color[1], material->color[2], material->color[3]);
    if (!isTextured) {
        return gfx;
    }
    return LoadTexture(gfx, &model->textures[material->shownTexture], G_TX_RENDERTILE, 0);
}

static Gfx* SetEnvLerpPassModes(SkinnedModel* model, Gfx* gfx, const WolfMaterial* material, bool isFirstPass) {
    u32 geometryMode = G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER | (isFirstPass ? G_FOG : 0);
    if (CVarGetInteger("gMods.WolfLink.CullBack", 1)) {
        geometryMode |= G_CULL_BACK;
    }
    gDPPipeSync(gfx++);
    gSPLoadGeometryMode(gfx++, geometryMode);
    gSPSetOtherMode(gfx++, G_SETOTHERMODE_H, 4, 20,
                    G_TF_BILERP | G_TC_FILT | G_TP_PERSP | G_TT_NONE | G_AD_NOISE | G_PM_NPRIMITIVE | G_CK_NONE |
                        G_TD_CLAMP | G_CYC_2CYCLE | G_CD_MAGICSQ | G_TL_TILE);
    gSPSetOtherMode(gfx++, G_SETOTHERMODE_L, 0, 32,
                    isFirstPass ? G_RM_FOG_SHADE_A | G_AC_NONE | G_RM_AA_ZB_OPA_SURF2 | G_ZS_PIXEL
                                : G_RM_PASS | G_AC_NONE | G_RM_AA_ZB_XLU_DECAL2 | G_ZS_PIXEL);
    gSPTexture(gfx++, 65535, 65535, 0, G_TX_RENDERTILE, G_ON);
    gfx = LoadTexture(gfx, &model->textures[material->shownTexture], G_TX_RENDERTILE, 0);
    if (material->envLerp.glowTexture >= 0) {
        gfx = LoadTexture(gfx, &model->textures[material->envLerp.glowTexture], G_TX_RENDERTILE + 1, 256);
    }
    return gfx;
}

// The TEV clamps 4 * texel * sphere map before its lerp, which a combiner cannot: a first pass draws the low
// colour, a second blends the high one over it by that clamped product, which the vertex alpha carries.
static Gfx* EmitEnvLerpPasses(SkinnedModel* model, Gfx* gfx, const WolfMaterial* material) {
    const WolfEnvLerpColors* colors = &material->envLerp.colors;
    bool hasGlow = material->envLerp.glowTexture >= 0;

    gfx = SetEnvLerpPassModes(model, gfx, material, true);
    if (hasGlow) {
        gDPSetCombineLERP(gfx++, PRIMITIVE, 0, TEXEL1, ENVIRONMENT, 0, 0, 0, 1, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetCombineLERP(gfx++, 0, 0, 0, ENVIRONMENT, 0, 0, 0, 1, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
    }
    gDPSetPrimColor(gfx++, 0, 0, colors->glow.r, colors->glow.g, colors->glow.b, 255);
    gDPSetEnvColor(gfx++, colors->low.r, colors->low.g, colors->low.b, 255);
    gSPDisplayList(gfx++, material->triangles);

    gfx = SetEnvLerpPassModes(model, gfx, material, false);
    if (hasGlow) {
        gDPSetCombineLERP(gfx++, PRIMITIVE, 0, TEXEL1, ENVIRONMENT, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, COMBINED, 0,
                          PRIMITIVE, COMBINED);
    } else {
        gDPSetCombineLERP(gfx++, 0, 0, 0, ENVIRONMENT, TEXEL0, 0, SHADE, 0, 0, 0, 0, COMBINED, COMBINED, 0, PRIMITIVE,
                          COMBINED);
    }
    gDPSetPrimColor(gfx++, 0, 0, colors->glow.r, colors->glow.g, colors->glow.b, 255);
    gDPSetEnvColor(gfx++, colors->high.r, colors->high.g, colors->high.b, 255);
    gSPDisplayList(gfx++, material->triangles);
    return gfx;
}

static Gfx* EmitTriangles(Gfx* gfx, u32 firstVertex, u32 vertexCount) {
    for (u32 start = firstVertex; start < firstVertex + vertexCount; start += VERTS_PER_LOAD) {
        u32 count = MIN(VERTS_PER_LOAD, firstVertex + vertexCount - start);
        u32 triangles = count / 3;
        u32 tri = 0;
        // Raw command: gSPVertex would probe the segmented token for an OTR path; bit 0 marks it segmented.
        __gSPVertex(gfx++, (uintptr_t)((MESH_SEGMENT << 24) + 1 + start * SEGMENTED_VTX_SIZE), count, 0);
        for (; tri + 1 < triangles; tri += 2) {
            u32 a = tri * 3;
            u32 b = a + 3;
            gSP2Triangles(gfx++, a, a + 1, a + 2, 0, b, b + 1, b + 2, 0);
        }
        if (tri < triangles) {
            u32 a = tri * 3;
            gSP1Triangle(gfx++, a, a + 1, a + 2, 0);
        }
    }
    return gfx;
}

static u32 CountTriangleCommands(const WolfMaterial* material) {
    u32 commands = 1;
    for (u32 start = 0; start < material->vertexCount; start += VERTS_PER_LOAD) {
        u32 count = MIN(VERTS_PER_LOAD, material->vertexCount - start);
        commands += 1 + ((count / 3) + 1) / 2;
    }
    return commands;
}

// The triangles never change, so each material keeps a display list; its setup is emitted per draw.
static bool BuildMaterialTriangles(SkinnedModel* model) {
    for (u32 i = 0; i < model->materialCount; i++) {
        WolfMaterial* material = &model->materials[i];
        material->triangles = calloc(CountTriangleCommands(material), sizeof(Gfx));
        if (material->triangles == NULL) {
            return false;
        }
        Gfx* gfx = EmitTriangles(material->triangles, material->firstVertex, material->vertexCount);
        gSPEndDisplayList(gfx++);
    }
    return true;
}

static s16 ToTexelCoordinate(f32 uv, u16 size) {
    f32 texels = uv * size * 32.0f;
    return (s16)CLAMP(texels, -32768.0f, 32767.0f);
}

// Texture coordinates are written once into both buffers; only materials whose UVs move rewrite theirs per draw.
static bool AllocateVertexBuffers(SkinnedModel* model) {
    for (s32 i = 0; i < 2; i++) {
        model->vertexBuffer[i] = calloc(model->vertexCount, sizeof(Vtx));
        if (model->vertexBuffer[i] == NULL) {
            return false;
        }
        for (u32 m = 0; m < model->materialCount; m++) {
            const WolfMaterial* material = &model->materials[m];
            const WolfTexture* texture = material->texture >= 0 ? &model->textures[material->texture] : NULL;
            for (u32 v = material->firstVertex; v < material->firstVertex + material->vertexCount; v++) {
                Vtx* out = &model->vertexBuffer[i][v];
                out->n.tc[0] = texture != NULL ? ToTexelCoordinate(model->vertices[v].u, texture->width) : 0;
                out->n.tc[1] = texture != NULL ? ToTexelCoordinate(model->vertices[v].v, texture->height) : 0;
                out->n.a = model->vertices[v].alpha;
            }
        }
    }
    return true;
}

static bool CopyBlobResource(SkinnedModel* model, const char* resourcePath) {
    const u8* data = ResourceGetDataByName(resourcePath);
    size_t size = ResourceGetSizeByName(resourcePath);
    if (data == NULL || size == 0 || size > UINT32_MAX) {
        return false;
    }
    model->blob = malloc(size);
    if (model->blob == NULL) {
        return false;
    }
    memcpy(model->blob, data, size);
    model->blobSize = (u32)size;
    return true;
}

void SkinnedModel_BuildFrameMatrix(const WolfBoneFrame* frame, MtxF* out) {
    f32 degToRad = 3.14159265358979f / 180.0f;
    f32 cx = cosf(frame->rx * degToRad);
    f32 sx = sinf(frame->rx * degToRad);
    f32 cy = cosf(frame->ry * degToRad);
    f32 sy = sinf(frame->ry * degToRad);
    f32 cz = cosf(frame->rz * degToRad);
    f32 sz = sinf(frame->rz * degToRad);

    memset(out, 0, sizeof(MtxF));
    out->mf[0][0] = cy * cz * frame->sx;
    out->mf[0][1] = cy * sz * frame->sx;
    out->mf[0][2] = -sy * frame->sx;
    out->mf[1][0] = (sx * sy * cz - cx * sz) * frame->sy;
    out->mf[1][1] = (sx * sy * sz + cx * cz) * frame->sy;
    out->mf[1][2] = sx * cy * frame->sy;
    out->mf[2][0] = (cx * sy * cz + sx * sz) * frame->sz;
    out->mf[2][1] = (cx * sy * sz - sx * cz) * frame->sz;
    out->mf[2][2] = cx * cy * frame->sz;
    out->mf[3][0] = frame->tx;
    out->mf[3][1] = frame->ty;
    out->mf[3][2] = frame->tz;
    out->mf[3][3] = 1.0f;
}

static void QuatFromMatrix(const MtxF* m, f32 q[4]) {
    f32 trace = m->mf[0][0] + m->mf[1][1] + m->mf[2][2];
    if (trace > 0.0f) {
        f32 s = sqrtf(trace + 1.0f) * 2.0f;
        q[3] = 0.25f * s;
        q[0] = (m->mf[2][1] - m->mf[1][2]) / s;
        q[1] = (m->mf[0][2] - m->mf[2][0]) / s;
        q[2] = (m->mf[1][0] - m->mf[0][1]) / s;
    } else if (m->mf[0][0] > m->mf[1][1] && m->mf[0][0] > m->mf[2][2]) {
        f32 s = sqrtf(1.0f + m->mf[0][0] - m->mf[1][1] - m->mf[2][2]) * 2.0f;
        q[3] = (m->mf[2][1] - m->mf[1][2]) / s;
        q[0] = 0.25f * s;
        q[1] = (m->mf[0][1] + m->mf[1][0]) / s;
        q[2] = (m->mf[0][2] + m->mf[2][0]) / s;
    } else if (m->mf[1][1] > m->mf[2][2]) {
        f32 s = sqrtf(1.0f + m->mf[1][1] - m->mf[0][0] - m->mf[2][2]) * 2.0f;
        q[3] = (m->mf[0][2] - m->mf[2][0]) / s;
        q[0] = (m->mf[0][1] + m->mf[1][0]) / s;
        q[1] = 0.25f * s;
        q[2] = (m->mf[1][2] + m->mf[2][1]) / s;
    } else {
        f32 s = sqrtf(1.0f + m->mf[2][2] - m->mf[0][0] - m->mf[1][1]) * 2.0f;
        q[3] = (m->mf[1][0] - m->mf[0][1]) / s;
        q[0] = (m->mf[0][2] + m->mf[2][0]) / s;
        q[1] = (m->mf[1][2] + m->mf[2][1]) / s;
        q[2] = 0.25f * s;
    }
}

static void WriteRotation(const f32 q[4], MtxF* m) {
    f32 x = q[0];
    f32 y = q[1];
    f32 z = q[2];
    f32 w = q[3];
    m->mf[0][0] = 1.0f - 2.0f * (y * y + z * z);
    m->mf[0][1] = 2.0f * (x * y - z * w);
    m->mf[0][2] = 2.0f * (x * z + y * w);
    m->mf[1][0] = 2.0f * (x * y + z * w);
    m->mf[1][1] = 1.0f - 2.0f * (x * x + z * z);
    m->mf[1][2] = 2.0f * (y * z - x * w);
    m->mf[2][0] = 2.0f * (x * z - y * w);
    m->mf[2][1] = 2.0f * (y * z + x * w);
    m->mf[2][2] = 1.0f - 2.0f * (x * x + y * y);
}

static void BuildPoseMatrix(const WolfJointPose* pose, MtxF* out) {
    memset(out, 0, sizeof(MtxF));
    WriteRotation(pose->rotation, out);
    for (s32 axis = 0; axis < 3; axis++) {
        for (s32 i = 0; i < 3; i++) {
            out->mf[axis][i] *= pose->scale[axis];
        }
        out->mf[3][axis] = pose->translation[axis];
    }
    out->mf[3][3] = 1.0f;
}

void SkinnedModel_GetPoseMatrix(const WolfJointPose* pose, MtxF* out) {
    BuildPoseMatrix(pose, out);
}

static void PoseFromFrame(const WolfBoneFrame* frame, WolfJointPose* pose) {
    WolfBoneFrame unscaled = *frame;
    unscaled.sx = 1.0f;
    unscaled.sy = 1.0f;
    unscaled.sz = 1.0f;
    MtxF rotation;
    SkinnedModel_BuildFrameMatrix(&unscaled, &rotation);
    QuatFromMatrix(&rotation, pose->rotation);
    pose->translation[0] = frame->tx;
    pose->translation[1] = frame->ty;
    pose->translation[2] = frame->tz;
    pose->scale[0] = frame->sx;
    pose->scale[1] = frame->sy;
    pose->scale[2] = frame->sz;
}

// Quaternions blend the way J3D's blend tables do, without the flips Euler angles take near gimbal lock.
void SkinnedModel_BlendJointPose(const WolfJointPose* a, const WolfJointPose* b, f32 t, WolfJointPose* out) {
    WolfJointPose blended;
    f32 dot = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        dot += a->rotation[i] * b->rotation[i];
    }
    f32 sign = dot < 0.0f ? -1.0f : 1.0f;
    f32 lengthSquared = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        blended.rotation[i] = a->rotation[i] * (1.0f - t) + b->rotation[i] * sign * t;
        lengthSquared += blended.rotation[i] * blended.rotation[i];
    }
    f32 length = sqrtf(lengthSquared);
    for (s32 i = 0; i < 4 && length > 0.0f; i++) {
        blended.rotation[i] /= length;
    }
    for (s32 i = 0; i < 3; i++) {
        blended.translation[i] = a->translation[i] + (b->translation[i] - a->translation[i]) * t;
        blended.scale[i] = a->scale[i] + (b->scale[i] - a->scale[i]) * t;
    }
    *out = blended;
}

f32 SkinnedModel_LoopLength(const WolfClip* clip) {
    return MAX(clip->frameCount - 1.0f, 1.0f);
}

void SkinnedModel_SampleJoint(const SkinnedModel* model, const WolfClip* clip, f32 frame, u32 bone,
                              WolfJointPose* out) {
    f32 clamped = CLAMP(frame, 0.0f, clip->frameCount - 1.0f);
    u16 index = (u16)clamped;
    u16 next = (u16)MIN(index + 1, clip->frameCount - 1);
    PoseFromFrame(&clip->frames[index * model->boneCount + bone], out);
    if (next == index) {
        return;
    }
    WolfJointPose nextPose;
    PoseFromFrame(&clip->frames[next * model->boneCount + bone], &nextPose);
    SkinnedModel_BlendJointPose(out, &nextPose, clamped - index, out);
}

static void CompensateParentScale(const WolfJointPose* parent, MtxF* local) {
    for (s32 column = 0; column < 3; column++) {
        for (s32 row = 0; row < 3; row++) {
            if (parent->scale[row] != 0.0f) {
                local->mf[column][row] /= parent->scale[row];
            }
        }
    }
}

void SkinnedModel_Pose(SkinnedModel* model, SkinnedModelJointSampler sampleJoint, void* context) {
    for (u32 i = 0; i < model->boneCount; i++) {
        u8 bone = model->boneOrder[i];
        s16 parent = model->boneParent[bone];
        MtxF local;
        sampleJoint(context, bone, &model->bonePose[bone]);
        BuildPoseMatrix(&model->bonePose[bone], &local);
        if (parent < 0) {
            model->boneWorld[bone] = local;
        } else {
            if (model->boneCompensatesScale[bone]) {
                CompensateParentScale(&model->bonePose[parent], &local);
            }
            SkinMatrix_MtxFMtxFMult(&model->boneWorld[parent], &local, &model->boneWorld[bone]);
        }
        SkinMatrix_MtxFMtxFMult(&model->boneWorld[bone], (MtxF*)&model->inverseBinds[bone], &model->skinMatrix[bone]);
    }
    model->hasPose = true;
}

// TP's setOldRootQuaternion: turns the pose a morph starts from, so a turned shape angle keeps the body still.
void SkinnedModel_RotateRoot(SkinnedModel* model, s16 yaw) {
    if (!model->hasPose) {
        return;
    }
    WolfBoneFrame turnFrame = { 0 };
    turnFrame.ry = yaw * (360.0f / 65536.0f);
    turnFrame.sx = 1.0f;
    turnFrame.sy = 1.0f;
    turnFrame.sz = 1.0f;
    MtxF turn;
    SkinnedModel_BuildFrameMatrix(&turnFrame, &turn);

    WolfJointPose* root = &model->bonePose[model->boneOrder[0]];
    WolfJointPose unscaled = *root;
    for (s32 i = 0; i < 3; i++) {
        unscaled.scale[i] = 1.0f;
    }
    MtxF local;
    BuildPoseMatrix(&unscaled, &local);
    MtxF turned;
    SkinMatrix_MtxFMtxFMult(&turn, &local, &turned);
    QuatFromMatrix(&turned, root->rotation);
    for (s32 i = 0; i < 3; i++) {
        root->translation[i] = turned.mf[3][i];
    }
}

static void TransformDirection(const MtxF* m, const Vec3f* in, Vec3f* out) {
    out->x = in->x * m->xx + in->y * m->xy + in->z * m->xz;
    out->y = in->x * m->yx + in->y * m->yy + in->z * m->yz;
    out->z = in->x * m->zx + in->y * m->zy + in->z * m->zz;
}

static void SkinVertices(SkinnedModel* model, Vtx* out) {
    for (u32 v = 0; v < model->vertexCount; v++) {
        const WolfVertex* rest = &model->vertices[v];
        const WolfWeight* weights = &model->weights[v];
        Vec3f restPos = { rest->x, rest->y, rest->z };
        Vec3f restNormal = { rest->normalX, rest->normalY, rest->normalZ };
        Vec3f pos = { 0.0f, 0.0f, 0.0f };
        Vec3f normal = { 0.0f, 0.0f, 0.0f };

        for (s32 j = 0; j < MAX_INFLUENCES && weights->weight[j] != 0; j++) {
            MtxF* skin = &model->skinMatrix[weights->bone[j]];
            f32 w = weights->weight[j] * (1.0f / 255.0f);
            Vec3f moved;
            Vec3f turned;
            SkinMatrix_Vec3fMtxFMultXYZ(skin, &restPos, &moved);
            TransformDirection(skin, &restNormal, &turned);
            pos.x += moved.x * w;
            pos.y += moved.y * w;
            pos.z += moved.z * w;
            normal.x += turned.x * w;
            normal.y += turned.y * w;
            normal.z += turned.z * w;
        }
        out[v].n.ob[0] = (s16)pos.x;
        out[v].n.ob[1] = (s16)pos.y;
        out[v].n.ob[2] = (s16)pos.z;
        f32 length = sqrtf(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
        if (length > 0.001f) {
            out[v].n.n[0] = (s8)(normal.x / length * 127.0f);
            out[v].n.n[1] = (s8)(normal.y / length * 127.0f);
            out[v].n.n[2] = (s8)(normal.z / length * 127.0f);
        }
    }
}

typedef struct {
    Vec3f right;
    Vec3f up;
} ViewAxes;

static void NormalizeVec(Vec3f* v) {
    f32 length = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (length > 0.0001f) {
        v->x /= length;
        v->y /= length;
        v->z /= length;
    }
}

static void CrossVec(const Vec3f* a, const Vec3f* b, Vec3f* out) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

static void GetViewAxes(PlayState* play, ViewAxes* out) {
    Vec3f forward = { play->view.lookAt.x - play->view.eye.x, play->view.lookAt.y - play->view.eye.y,
                      play->view.lookAt.z - play->view.eye.z };
    NormalizeVec(&forward);
    CrossVec(&forward, &play->view.up, &out->right);
    NormalizeVec(&out->right);
    CrossVec(&out->right, &forward, &out->up);
}

static f32 ReadRed(const WolfTexture* texture, s32 x, s32 y) {
    x = CLAMP(x, 0, texture->width - 1);
    y = CLAMP(y, 0, texture->height - 1);
    return texture->pixels[(y * texture->width + x) * 4] / 255.0f;
}

static f32 SampleClamped(const WolfTexture* texture, f32 s, f32 t) {
    f32 x = CLAMP(s, 0.0f, 1.0f) * texture->width - 0.5f;
    f32 y = CLAMP(t, 0.0f, 1.0f) * texture->height - 0.5f;
    s32 x0 = (s32)floorf(x);
    s32 y0 = (s32)floorf(y);
    f32 tx = x - x0;
    f32 ty = y - y0;
    f32 upper = ReadRed(texture, x0, y0) * (1.0f - tx) + ReadRed(texture, x0 + 1, y0) * tx;
    f32 lower = ReadRed(texture, x0, y0 + 1) * (1.0f - tx) + ReadRed(texture, x0 + 1, y0 + 1) * tx;
    return upper * (1.0f - ty) + lower * ty;
}

// EnvmapOld through the material's SRT: s = 0.5 + scale * nx / 2, t = 0.5 - scale * ny / 2 in view space. The
// vertex alpha carries half of 4 * sphere map; the second pass doubles it back after the texel multiply.
static void ShadeEnvLerpVertices(SkinnedModel* model, Vtx* out, const MtxF* world, const ViewAxes* view) {
    for (u32 m = 0; m < model->materialCount; m++) {
        const WolfMaterial* material = &model->materials[m];
        if (!material->envLerp.isUsed) {
            continue;
        }
        const WolfTexture* sphere = &model->textures[material->envLerp.envTexture];
        f32 half = material->envLerp.envScale * 0.5f;
        for (u32 v = material->firstVertex; v < material->firstVertex + material->vertexCount; v++) {
            Vec3f normal = { out[v].n.n[0], out[v].n.n[1], out[v].n.n[2] };
            Vec3f turned;
            TransformDirection(world, &normal, &turned);
            NormalizeVec(&turned);
            f32 viewX = turned.x * view->right.x + turned.y * view->right.y + turned.z * view->right.z;
            f32 viewY = turned.x * view->up.x + turned.y * view->up.y + turned.z * view->up.z;
            f32 sphereValue = SampleClamped(sphere, 0.5f + half * viewX, 0.5f - half * viewY);
            out[v].n.a = (u8)(CLAMP(2.0f * sphereValue, 0.0f, 1.0f) * 255.0f);
        }
    }
}

static void WriteMovingUvs(SkinnedModel* model, Vtx* out) {
    for (u32 m = 0; m < model->materialCount; m++) {
        const WolfMaterial* material = &model->materials[m];
        if (!material->hasMovingUv || material->shownTexture < 0) {
            continue;
        }
        const WolfTexture* texture = &model->textures[material->shownTexture];
        for (u32 v = material->firstVertex; v < material->firstVertex + material->vertexCount; v++) {
            out[v].n.tc[0] = ToTexelCoordinate(model->vertices[v].u + material->uvOffset[0], texture->width);
            out[v].n.tc[1] = ToTexelCoordinate(model->vertices[v].v + material->uvOffset[1], texture->height);
        }
    }
}

static bool ParseModel(SkinnedModel* model) {
    model->vertexCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_VERTEX_COUNT);
    model->boneCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_BONE_COUNT);
    model->clipCount = SkinnedModel_GetBlobField(model, WOLF_BLOB_CLIP_COUNT);
    model->weights = (const WolfWeight*)(model->blob + SkinnedModel_GetBlobField(model, WOLF_BLOB_WEIGHTS));
    model->inverseBinds = (const MtxF*)(model->blob + SkinnedModel_GetBlobField(model, WOLF_BLOB_INVERSE_BINDS));
    return UnpackVertices(model) && BuildBoneOrder(model) && ParseTextures(model) && ParseMaterials(model) &&
           ParseClips(model) && ParseTextureAnimations(model) && ParseClipSounds(model) && ParseMaterialTevs(model);
}

bool SkinnedModel_Load(SkinnedModel* model, const char* resourcePath, const SOHModApi* api) {
    if (!CopyBlobResource(model, resourcePath) || !IsBlobHeaderValid(model) || !ParseModel(model)) {
        return false;
    }
    ApplyTextureReplacements(model, api);
    return BuildMaterialTriangles(model) && AllocateVertexBuffers(model);
}

s32 SkinnedModel_FindClip(const SkinnedModel* model, const char* name) {
    for (u32 clip = 0; clip < model->clipCount; clip++) {
        if (strcmp(model->clips[clip].name, name) == 0) {
            return (s32)clip;
        }
    }
    return -1;
}

static Gfx* EmitPass(SkinnedModel* model, Gfx* gfx, bool isTranslucentPass) {
    for (u32 i = 0; i < model->materialCount; i++) {
        const WolfMaterial* material = &model->materials[i];
        bool isTranslucent = material->flags & WOLF_MATERIAL_TRANSLUCENT;
        if (isTranslucent != isTranslucentPass || !material->isVisible || material->vertexCount == 0) {
            continue;
        }
        if (material->envLerp.isUsed && material->shownTexture >= 0) {
            gfx = EmitEnvLerpPasses(model, gfx, material);
            continue;
        }
        gfx = EmitMaterial(model, gfx, material);
        gSPDisplayList(gfx++, material->triangles);
    }
    return gfx;
}

void SkinnedModel_Draw(SkinnedModel* model, PlayState* play, Mtx* matrix) {
    Vtx* vertices = model->vertexBuffer[model->vertexBufferIndex];
    SkinVertices(model, vertices);
    WriteMovingUvs(model, vertices);
    MtxF world;
    ViewAxes view;
    Matrix_MtxToMtxF(matrix, &world);
    GetViewAxes(play, &view);
    ShadeEnvLerpVertices(model, vertices, &world, &view);
    model->vertexBufferIndex ^= 1;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPSegment(POLY_OPA_DISP++, 0x0C, (uintptr_t)gCullBackDList);
    gSPMatrix(POLY_OPA_DISP++, matrix, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(POLY_OPA_DISP++, MESH_SEGMENT, (uintptr_t)vertices);
    POLY_OPA_DISP = EmitPass(model, POLY_OPA_DISP, false);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPMatrix(POLY_XLU_DISP++, matrix, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPSegment(POLY_XLU_DISP++, MESH_SEGMENT, (uintptr_t)vertices);
    POLY_XLU_DISP = EmitPass(model, POLY_XLU_DISP, true);
    CLOSE_DISPS(play->state.gfxCtx);
}

s32 SkinnedModel_FindMaterial(const SkinnedModel* model, const char* name) {
    for (u32 i = 0; i < model->materialCount; i++) {
        if (strcmp(model->materials[i].name, name) == 0) {
            return (s32)i;
        }
    }
    return -1;
}

void SkinnedModel_ShowMaterial(SkinnedModel* model, s32 material, bool isVisible) {
    if (material >= 0 && (u32)material < model->materialCount) {
        model->materials[material].isVisible = isVisible;
    }
}

void SkinnedModel_SetUvOffset(SkinnedModel* model, s32 material, f32 u, f32 v) {
    if (material < 0 || (u32)material >= model->materialCount) {
        return;
    }
    WolfMaterial* target = &model->materials[material];
    target->uvOffset[0] = u;
    target->uvOffset[1] = v;
    target->hasMovingUv = true;
}

void SkinnedModel_SetEnvLerpColors(SkinnedModel* model, s32 material, const WolfEnvLerpColors* colors) {
    if (material >= 0 && (u32)material < model->materialCount) {
        model->materials[material].envLerp.colors = *colors;
    }
}

s32 SkinnedModel_FindTextureAnimation(const SkinnedModel* model, const char* name) {
    for (u32 i = 0; i < model->textureAnimationCount; i++) {
        if (strcmp(model->textureAnimations[i].name, name) == 0) {
            return (s32)i;
        }
    }
    return -1;
}

void SkinnedModel_ApplyTextureAnimation(SkinnedModel* model, s32 animation, f32 frame) {
    if (animation < 0 || (u32)animation >= model->textureAnimationCount) {
        return;
    }
    const WolfTextureAnimation* source = &model->textureAnimations[animation];
    u32 index = (u32)CLAMP(frame, 0.0f, source->frameCount - 1.0f);
    for (u32 t = 0; t < source->trackCount; t++) {
        const u8* track = source->tracks + t * WOLF_BLOB_TEXTURE_TRACK_SIZE;
        WolfMaterial* material = &model->materials[ReadU16(track)];
        const u8* values = model->blob + SkinnedModel_ReadU32(track + 4);
        material->hasMovingUv = true;
        if (track[2] != WOLF_TEXTURE_TRACK_PATTERN) {
            material->uvOffset[0] = ReadF32(values + index * 8);
            material->uvOffset[1] = ReadF32(values + index * 8 + 4);
            continue;
        }
        s16 texture = ReadS16(values + index * 2);
        if (texture >= 0 && (u32)texture < model->textureCount) {
            material->shownTexture = texture;
        }
    }
}

u32 SkinnedModel_GetClipSounds(const SkinnedModel* model, const WolfClip* clip, const WolfClipSound** first) {
    u16 clipIndex = (u16)(clip - model->clips);
    u32 count = 0;
    *first = NULL;
    for (u32 i = 0; i < model->clipSoundCount; i++) {
        if (model->clipSounds[i].clip != clipIndex) {
            continue;
        }
        if (*first == NULL) {
            *first = &model->clipSounds[i];
        }
        count++;
    }
    return count;
}

void SkinnedModel_RotatePoseLocal(WolfJointPose* pose, const WolfBoneFrame* rotation) {
    WolfJointPose unscaled = *pose;
    for (s32 i = 0; i < 3; i++) {
        unscaled.scale[i] = 1.0f;
    }
    MtxF local;
    BuildPoseMatrix(&unscaled, &local);
    MtxF turn;
    SkinnedModel_BuildFrameMatrix(rotation, &turn);
    MtxF turned;
    SkinMatrix_MtxFMtxFMult(&local, &turn, &turned);
    QuatFromMatrix(&turned, pose->rotation);
}

static void GetUnitRotation(const MtxF* m, MtxF* out) {
    memset(out, 0, sizeof(MtxF));
    for (s32 column = 0; column < 3; column++) {
        f32 length = sqrtf(m->mf[column][0] * m->mf[column][0] + m->mf[column][1] * m->mf[column][1] +
                           m->mf[column][2] * m->mf[column][2]);
        for (s32 row = 0; row < 3 && length > 0.0f; row++) {
            out->mf[column][row] = m->mf[column][row] / length;
        }
    }
    out->mf[3][3] = 1.0f;
}

static void Transpose(const MtxF* m, MtxF* out) {
    for (s32 column = 0; column < 4; column++) {
        for (s32 row = 0; row < 4; row++) {
            out->mf[column][row] = m->mf[row][column];
        }
    }
}

// The joint's own rotation in model space is turned: local' = P^-1 * Q * P * local, P the parent's rotation.
void SkinnedModel_RotatePoseInModel(const SkinnedModel* model, u32 bone, WolfJointPose* pose, const MtxF* rotation) {
    MtxF parent;
    s16 parentBone = model->boneParent[bone];
    if (parentBone < 0) {
        SkinMatrix_Clear(&parent);
    } else {
        GetUnitRotation(&model->boneWorld[parentBone], &parent);
    }
    MtxF parentInverse;
    Transpose(&parent, &parentInverse);
    WolfJointPose unscaled = *pose;
    for (s32 i = 0; i < 3; i++) {
        unscaled.scale[i] = 1.0f;
        unscaled.translation[i] = 0.0f;
    }
    MtxF local;
    BuildPoseMatrix(&unscaled, &local);
    MtxF step;
    MtxF turned;
    SkinMatrix_MtxFMtxFMult((MtxF*)rotation, &parent, &step);
    SkinMatrix_MtxFMtxFMult(&parentInverse, &step, &turned);
    SkinMatrix_MtxFMtxFMult(&turned, &local, &step);
    QuatFromMatrix(&step, pose->rotation);
}
