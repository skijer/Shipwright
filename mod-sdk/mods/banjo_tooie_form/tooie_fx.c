#include "tooie_fx.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_item_icons.h"
#include "tooie_render.h"

#define GLOWBO_IDLE_ANIMATION 0x212
#define MAX_PARTICLES 384
#define PARTICLE_BATCH 64
#define SPRITE_CACHE_SIZE 256
#define EFFECT_MODEL_CACHE_SIZE 64
#define EFFECT_MODEL_MAX_TRIANGLES 1024
#define QUARTER_TURN (3.14159265f / 2.0f)
// Fast3D's TMEM holds 4 KiB: one RGBA32 frame of up to 32x32 texels.
#define MAX_RGBA32_TEXELS 1024u
#define RGBA32_BYTES 4u
#define TEXEL_FRACTION 32
#define MIN_PARTICLE_SIZE 1.0f
#define NO_SCENE (-1)
// Banjo-Tooie's purple star (the springy launch's) and gold sparkle (the Turbo Trainers' trail).
#define SPRITE_PURPLE_STAR 0x9DF
#define SPRITE_GOLD_SPARKLE 0x9DE
#define FOOTWEAR_BURST_COUNT 16
#define FOOTWEAR_BURST_RISE 20.0f
#define FOOTWEAR_BURST_SPREAD 180.0f
#define FOOTWEAR_BURST_LIFT 260.0f
#define FOOTWEAR_BURST_LIFT_STEP 60.0f
#define FOOTWEAR_BURST_GRAVITY (-700.0f)
#define FOOTWEAR_BURST_SECONDS 0.6f
#define FOOTWEAR_STAR_START_SCALE 0.35f
#define FOOTWEAR_STAR_END_SCALE 0.08f
#define FOOTWEAR_STAR_ALPHA 0.9f
#define FOOTWEAR_STAR_FADE_IN_END 0.05f
#define FOOTWEAR_STAR_FADE_OUT_START 0.4f
#define FULL_TURN (3.14159265f * 2.0f)
#define GET_ITEM_SPIN_PER_FRAME 3.0f

typedef struct SpriteFrame {
    int32_t spriteId;
    uint32_t frame;
    uint32_t width;
    uint32_t height;
    const uint8_t* rgba;
    uint8_t* shrunkRgba;
} SpriteFrame;

typedef struct EffectModel {
    int32_t modelId;
    BtMesh mesh;
} EffectModel;

static BtParticle sParticles[MAX_PARTICLES];
static uint32_t sParticleCount;
static uint32_t sModelParticleDraws;
static BtParticle sBatch[PARTICLE_BATCH];
static SpriteFrame sSprites[SPRITE_CACHE_SIZE];
static uint32_t sSpriteCount;
static EffectModel sEffectModels[EFFECT_MODEL_CACHE_SIZE];
static uint32_t sEffectModelCount;
static int16_t sSceneId = NO_SCENE;
static const BtBanjo* sFootwearBanjo;
static bool sWasFootwearWorn;
static BtPickup sWornFootwear;

static Vec3f ToGameUnits(const float vector[3]) {
    const Vec3f game = { vector[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, vector[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         vector[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static void AddParticle(const BtParticle* particle) {
    if (sParticleCount == MAX_PARTICLES || particle->lifetimeSeconds <= 0.0f) {
        return;
    }
    sParticles[sParticleCount++] = *particle;
}

static void TakeNewParticles(void) {
    uint32_t count;

    while ((count = bt_take_particles(sBatch, PARTICLE_BATCH)) > 0) {
        for (uint32_t index = 0; index < count; index++) {
            AddParticle(&sBatch[index]);
        }
    }
}

// libbt steps them against the collision around Link: bounces, drag and the ends at floor or ceiling.
static void UpdateParticles(void* actor) {
    const float deltaSeconds = Tooie_GetDeltaSeconds();
    uint32_t kept = 0;

    TakeNewParticles();
    for (uint32_t index = 0; index < sParticleCount; index++) {
        if (bt_advance_particle(&sParticles[index], deltaSeconds)) {
            sParticles[kept++] = sParticles[index];
        }
    }
    sParticleCount = kept;
}

// Frames over the TMEM budget keep every `step`-th texel so the whole frame still fits.
static uint8_t* ShrinkFrame(const BtTexture* texture, uint32_t* outWidth, uint32_t* outHeight) {
    uint32_t step = 1;

    while ((texture->width / step) * (texture->height / step) > MAX_RGBA32_TEXELS) {
        step *= 2;
    }

    const uint32_t width = MAX(texture->width / step, 1);
    const uint32_t height = MAX(texture->height / step, 1);
    uint8_t* pixels = malloc(width * height * RGBA32_BYTES);

    if (pixels == NULL) {
        return NULL;
    }
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            memcpy(&pixels[(y * width + x) * RGBA32_BYTES],
                   &texture->rgba[((y * step) * texture->width + x * step) * RGBA32_BYTES], RGBA32_BYTES);
        }
    }
    *outWidth = width;
    *outHeight = height;
    return pixels;
}

static const SpriteFrame* LoadSpriteFrame(int32_t spriteId, uint32_t frame) {
    BtTexture texture;

    if (sSpriteCount == SPRITE_CACHE_SIZE || !bt_get_sprite(spriteId, frame, &texture) || texture.width == 0 ||
        texture.height == 0) {
        return NULL;
    }

    // Frames stay cached for good: display lists already built this frame may still point at them.
    SpriteFrame* slot = &sSprites[sSpriteCount++];

    *slot = (SpriteFrame){ spriteId, frame, texture.width, texture.height, texture.rgba, NULL };
    if (texture.width * texture.height > MAX_RGBA32_TEXELS) {
        slot->shrunkRgba = ShrinkFrame(&texture, &slot->width, &slot->height);
        slot->rgba = slot->shrunkRgba;
    }
    return slot->rgba != NULL ? slot : NULL;
}

static const SpriteFrame* GetSpriteFrame(int32_t spriteId, uint32_t frame) {
    const uint32_t frameCount = bt_get_sprite_frame_count(spriteId);

    if (frameCount == 0) {
        return NULL;
    }
    frame %= frameCount;
    for (uint32_t index = 0; index < sSpriteCount; index++) {
        if (sSprites[index].spriteId == spriteId && sSprites[index].frame == frame) {
            return &sSprites[index];
        }
    }
    return LoadSpriteFrame(spriteId, frame);
}

// The Glowbo's rest pose leaves its parts scattered: the game only ever shows it in its idle animation.
bool TooieFx_ReadModel(int32_t modelId, BtMesh* outMesh) {
    const BtModelPortrait glowboIdle = { .modelId = TOOIE_GLOWBO_MODEL, .animationId = GLOWBO_IDLE_ANIMATION };

    return (modelId == TOOIE_GLOWBO_MODEL) ? bt_get_posed_model_mesh(&glowboIdle, outMesh)
                                           : bt_get_model_mesh(modelId, outMesh);
}

// Meshes stay cached for good, like the sprite frames, and a model that fails to load is not retried.
static const BtMesh* GetEffectModel(int32_t modelId) {
    for (uint32_t index = 0; index < sEffectModelCount; index++) {
        if (sEffectModels[index].modelId == modelId) {
            return sEffectModels[index].mesh.triangleCount > 0 ? &sEffectModels[index].mesh : NULL;
        }
    }
    if (sEffectModelCount == EFFECT_MODEL_CACHE_SIZE) {
        return NULL;
    }

    EffectModel* slot = &sEffectModels[sEffectModelCount++];

    slot->modelId = modelId;
    slot->mesh.triangles = malloc(EFFECT_MODEL_MAX_TRIANGLES * sizeof(BtMeshTriangle));
    slot->mesh.capacity = (slot->mesh.triangles != NULL) ? EFFECT_MODEL_MAX_TRIANGLES : 0;
    if (slot->mesh.triangles == NULL || !TooieFx_ReadModel(modelId, &slot->mesh)) {
        slot->mesh.triangleCount = 0;
    }
    return slot->mesh.triangleCount > 0 ? &slot->mesh : NULL;
}

static float GetFade(const BtParticle* look, float progress) {
    if (progress < look->fadeInEnd) {
        return progress / look->fadeInEnd;
    }
    if (progress <= look->fadeOutStart || look->fadeOutStart >= 1.0f) {
        return 1.0f;
    }
    return 1.0f - (progress - look->fadeOutStart) / (1.0f - look->fadeOutStart);
}

static float GetAlpha(const BtParticle* particle) {
    return particle->color[3] * GetFade(particle, particle->ageSeconds / particle->lifetimeSeconds);
}

static uint8_t ToColorByte(float value) {
    return (uint8_t)(CLAMP(value, 0.0f, 1.0f) * 255.0f);
}

static Vec3f GetDrawPosition(const BtParticle* particle) {
    const float placed[3] = { particle->position[0] + particle->drawOffset[0],
                              particle->position[1] + particle->drawOffset[1],
                              particle->position[2] + particle->drawOffset[2] };

    return ToGameUnits(placed);
}

static Vtx* MakeQuad(PlayState* play, const SpriteFrame* sprite, bool isMirrored) {
    Vtx* quad = Graph_Alloc(play->state.gfxCtx, 4 * sizeof(Vtx));
    const s16 halfWidth = (s16)(sprite->width / 2);
    const s16 halfHeight = (s16)(sprite->height / 2);
    const s16 right = (s16)(sprite->width * TEXEL_FRACTION);
    const s16 bottom = (s16)(sprite->height * TEXEL_FRACTION);
    const s16 left = isMirrored ? right : 0;
    const s16 farRight = isMirrored ? 0 : right;
    const s16 corners[4][4] = { { -halfWidth, halfHeight, left, 0 },
                                { halfWidth, halfHeight, farRight, 0 },
                                { halfWidth, -halfHeight, farRight, bottom },
                                { -halfWidth, -halfHeight, left, bottom } };

    for (int32_t corner = 0; corner < 4; corner++) {
        quad[corner].v.ob[0] = corners[corner][0];
        quad[corner].v.ob[1] = corners[corner][1];
        quad[corner].v.ob[2] = 0;
        quad[corner].v.flag = 0;
        quad[corner].v.tc[0] = corners[corner][2];
        quad[corner].v.tc[1] = corners[corner][3];
        memset(quad[corner].v.cn, 0xFF, sizeof(quad[corner].v.cn));
    }
    return quad;
}

// Ripples lie on the water; everything else faces the camera.
static void PlaceSprite(PlayState* play, const BtParticle* particle, const SpriteFrame* sprite) {
    const Vec3f position = GetDrawPosition(particle);
    const float units = BT_SPRITE_UNITS * TOOIE_GAME_UNITS_PER_BT_UNIT / sprite->width;
    float scale[3];

    bt_get_particle_scale(particle, scale);
    Matrix_Translate(position.x, position.y, position.z, MTXMODE_NEW);
    if (particle->flags & BT_PARTICLE_FLAT) {
        Matrix_RotateX(-QUARTER_TURN, MTXMODE_APPLY);
    } else {
        Matrix_ReplaceRotation(&play->billboardMtxF);
    }
    Matrix_RotateZ(particle->rotation * TOOIE_RADIANS_PER_DEGREE, MTXMODE_APPLY);
    Matrix_Scale(fmaxf(scale[0] * units, MIN_PARTICLE_SIZE / sprite->width),
                 fmaxf(scale[1] * units, MIN_PARTICLE_SIZE / sprite->height), 1.0f, MTXMODE_APPLY);
}

static void DrawSprite(PlayState* play, Gfx** gfx, const BtParticle* particle) {
    const uint32_t frame =
        (uint32_t)fmaxf(particle->startFrame + particle->framesPerSecond * particle->ageSeconds, 0.0f);
    const SpriteFrame* sprite = GetSpriteFrame(particle->spriteId, frame);

    if (sprite == NULL) {
        return;
    }
    PlaceSprite(play, particle, sprite);
    gSPMatrix((*gfx)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync((*gfx)++);
    gDPLoadTextureBlock((*gfx)++, sprite->rgba, G_IM_FMT_RGBA, G_IM_SIZ_32b, sprite->width, sprite->height, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gDPSetPrimColor((*gfx)++, 0, 0, ToColorByte(particle->color[0]), ToColorByte(particle->color[1]),
                    ToColorByte(particle->color[2]), ToColorByte(GetAlpha(particle)));
    gSPVertex((*gfx)++, (uintptr_t)MakeQuad(play, sprite, particle->isMirrored), 4, 0);
    gSP2Triangles((*gfx)++, 0, 2, 1, 0, 0, 3, 2, 0);
}

// Column-major Y * X * Z turn times the per-axis scale, the order the player's model turns in.
static void MakeEffectTransform(const BtParticle* particle, BtModelTransform* transform) {
    const float pitch = particle->modelRotation[0] * TOOIE_RADIANS_PER_DEGREE;
    const float yaw = particle->modelRotation[1] * TOOIE_RADIANS_PER_DEGREE;
    const float roll = particle->modelRotation[2] * TOOIE_RADIANS_PER_DEGREE;
    const float sx = sinf(pitch);
    const float cx = cosf(pitch);
    const float sy = sinf(yaw);
    const float cy = cosf(yaw);
    const float sz = sinf(roll);
    const float cz = cosf(roll);
    const float columns[3][3] = { { cy * cz + sy * sx * sz, cx * sz, -sy * cz + cy * sx * sz },
                                  { -cy * sz + sy * sx * cz, cx * cz, sy * sz + cy * sx * cz },
                                  { sy * cx, -sx, cy * cx } };
    float scale[3];

    bt_get_particle_scale(particle, scale);
    *transform = (BtModelTransform){ 0 };
    transform->scale = 1.0f;
    for (int32_t channel = 0; channel < 4; channel++) {
        transform->tintColor[channel] = 1.0f;
    }
    for (int32_t column = 0; column < 3; column++) {
        for (int32_t row = 0; row < 3; row++) {
            transform->matrix[column * 4 + row] = columns[column][row] * scale[column];
        }
    }
    transform->matrix[15] = 1.0f;
}

// The sonar ring turns its face to the viewer, as the game draws it with the camera's rotation.
static void FaceCamera(PlayState* play, BtParticle* particle) {
    const Camera* camera = GET_ACTIVE_CAM(play);
    const Vec3f position = ToGameUnits(particle->position);
    const float dx = camera->eye.x - position.x;
    const float dy = camera->eye.y - position.y;
    const float dz = camera->eye.z - position.z;

    particle->modelRotation[0] = -atan2f(dy, sqrtf(dx * dx + dz * dz)) / TOOIE_RADIANS_PER_DEGREE;
    particle->modelRotation[1] = atan2f(dx, dz) / TOOIE_RADIANS_PER_DEGREE;
    particle->modelRotation[2] = 0.0f;
}

static void DrawEffectModel(PlayState* play, const BtParticle* particle) {
    const BtMesh* mesh = GetEffectModel(particle->modelId);
    BtParticle look = *particle;
    BtModelTransform transform;

    if (mesh == NULL) {
        return;
    }
    if (particle->flags & BT_PARTICLE_MODEL_FACES_CAMERA) {
        FaceCamera(play, &look);
    }
    MakeEffectTransform(&look, &transform);
    TooieRender_DrawFadedMesh(play, mesh, GetDrawPosition(particle), &transform, GetAlpha(particle));
    sModelParticleDraws++;
}

static void SetupParticleDraw(Gfx** gfx) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetTextureLUT((*gfx)++, G_TT_NONE);
    gSPClearGeometryMode((*gfx)++, G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode((*gfx)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetRenderMode((*gfx)++, G_RM_ZB_CLD_SURF, G_RM_ZB_CLD_SURF2);
    gDPSetAlphaCompare((*gfx)++, G_AC_NONE);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetTexturePersp((*gfx)++, G_TP_PERSP);
    gDPSetTextureFilter((*gfx)++, G_TF_BILERP);
    gSPTexture((*gfx)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
}

// Particles from an earlier scene would hang where that scene left them.
static void ForgetOtherScenes(PlayState* play) {
    if (sSceneId == play->sceneNum) {
        return;
    }
    sSceneId = play->sceneNum;
    sParticleCount = 0;
}

static bool IsVisible(const BtParticle* particle) {
    return particle->ageSeconds > 0.0f;
}

// Effect models draw through the mesh path, which sets its own state, so they come after every sprite.
static void DrawParticles(Actor* actor, PlayState* play) {
    ForgetOtherScenes(play);
    if (sParticleCount == 0) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    SetupParticleDraw(&POLY_XLU_DISP);
    for (uint32_t index = 0; index < sParticleCount; index++) {
        if (IsVisible(&sParticles[index]) && sParticles[index].modelId == 0) {
            DrawSprite(play, &POLY_XLU_DISP, &sParticles[index]);
        }
    }
    gDPPipeSync(POLY_XLU_DISP++);

    CLOSE_DISPS(play->state.gfxCtx);

    for (uint32_t index = 0; index < sParticleCount; index++) {
        if (IsVisible(&sParticles[index]) && sParticles[index].modelId != 0) {
            DrawEffectModel(play, &sParticles[index]);
        }
    }
}

void TooieFx_DrawBillboard(PlayState* play, int32_t spriteId, uint32_t frame, const float position[3], float scale,
                           float alpha) {
    BtParticle look = { 0 };

    look.spriteId = spriteId;
    look.startFrame = (float)frame;
    look.lifetimeSeconds = 1.0f;
    look.ageSeconds = 0.0f;
    look.startScale = scale;
    look.endScale = scale;
    look.color[0] = 1.0f;
    look.color[1] = 1.0f;
    look.color[2] = 1.0f;
    look.color[3] = alpha;
    look.fadeOutStart = 1.0f;
    memcpy(look.position, position, sizeof(look.position));

    OPEN_DISPS(play->state.gfxCtx);
    SetupParticleDraw(&POLY_XLU_DISP);
    DrawSprite(play, &POLY_XLU_DISP, &look);
    gDPPipeSync(POLY_XLU_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);
}

void TooieFx_DrawModel(PlayState* play, int32_t modelId, const float position[3], const float rotation[3], float scale,
                       float alpha) {
    const BtMesh* mesh = GetEffectModel(modelId);
    BtParticle look = { 0 };
    BtModelTransform transform;

    if (mesh == NULL) {
        return;
    }
    look.startScale = scale;
    look.endScale = scale;
    memcpy(look.modelRotation, rotation, sizeof(look.modelRotation));
    MakeEffectTransform(&look, &transform);
    TooieRender_DrawFadedMesh(play, mesh, ToGameUnits(position), &transform, alpha);
}

void TooieFx_DrawGetItemModel(PlayState* play, int32_t modelId, float scale) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f world;
    float position[3];
    const float rotation[3] = { 0.0f, play->gameplayFrames * GET_ITEM_SPIN_PER_FRAME, 0.0f };

    Matrix_MultVec3f(&origin, &world);
    Tooie_ToTooieUnits(world, position);
    TooieFx_DrawModel(play, modelId, position, rotation, scale, 1.0f);
}

// A ring of stars thrown up and out from the feet, the way the game's footwear boxes sparkle when touched.
static void SpawnFootwearBurst(const float feet[3], int32_t spriteId) {
    for (int32_t index = 0; index < FOOTWEAR_BURST_COUNT; index++) {
        const float angle = FULL_TURN * index / FOOTWEAR_BURST_COUNT;
        BtParticle star = { 0 };

        star.kind = BT_EFFECT_SPARKLE;
        star.spriteId = spriteId;
        star.position[0] = feet[0];
        star.position[1] = feet[1] + FOOTWEAR_BURST_RISE;
        star.position[2] = feet[2];
        star.velocity[0] = sinf(angle) * FOOTWEAR_BURST_SPREAD;
        star.velocity[1] = FOOTWEAR_BURST_LIFT + (index % 3) * FOOTWEAR_BURST_LIFT_STEP;
        star.velocity[2] = cosf(angle) * FOOTWEAR_BURST_SPREAD;
        star.acceleration[1] = FOOTWEAR_BURST_GRAVITY;
        star.lifetimeSeconds = FOOTWEAR_BURST_SECONDS;
        star.startScale = FOOTWEAR_STAR_START_SCALE;
        star.endScale = FOOTWEAR_STAR_END_SCALE;
        star.color[0] = 1.0f;
        star.color[1] = 1.0f;
        star.color[2] = 1.0f;
        star.color[3] = FOOTWEAR_STAR_ALPHA;
        star.fadeInEnd = FOOTWEAR_STAR_FADE_IN_END;
        star.fadeOutStart = FOOTWEAR_STAR_FADE_OUT_START;
        star.rotation = angle / TOOIE_RADIANS_PER_DEGREE;
        AddParticle(&star);
    }
}

// The D-pad hands out the boots without Tooie's footwear box, whose touch sparkles; a new instance (a scene, a
// respawn) starts barefoot without a burst.
void TooieFx_FollowFootwear(const BtBanjo* banjo, const BtPlayerState* state) {
    BtPickup footwear = BT_PICKUP_WADING_BOOTS;
    const bool isWorn = bt_banjo_get_footwear(banjo, &footwear);
    const bool hasChanged = isWorn != sWasFootwearWorn || (isWorn && footwear != sWornFootwear);

    if (banjo == sFootwearBanjo && hasChanged) {
        SpawnFootwearBurst(state->position, isWorn ? SPRITE_PURPLE_STAR : SPRITE_GOLD_SPARKLE);
    }
    sFootwearBanjo = banjo;
    sWasFootwearWorn = isWorn;
    sWornFootwear = footwear;
}

uint32_t TooieFx_CountParticles(void) {
    return sParticleCount;
}

uint32_t TooieFx_CountModelParticleDraws(void) {
    return sModelParticleDraws;
}

void TooieFx_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_PLAYER, UpdateParticles);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDrawEnd, ACTOR_PLAYER, DrawParticles);
}
