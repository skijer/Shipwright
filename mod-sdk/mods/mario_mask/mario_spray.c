#include "mario_spray.h"

#include <math.h>

#include "objects/gameplay_keep/gameplay_keep.h"

#define DROP_MAX 56
#define DROP_LIFE 24
#define DROP_GRAVITY 0.9f
#define HARM_RADIUS 9
#define HARM_HEIGHT 14
#define WIDTH_START 2.2f
#define WIDTH_GROWTH 0.22f
#define SPLASH_SCALE 150
#define SPLASH_PERIOD 2
#define STEPS_PER_UNIT 16.0f
#define WATER_TEXTURE_SIZE 64
#define TEXEL_FRACTION 32.0f
#define TEXELS_PER_DROP 24.0f
#define FLOW_PER_FRAME 9.0f

typedef struct Drop {
    bool isActive;
    bool isHarmful;
    int16_t age;
    int16_t jet;
    uint32_t born;
    Vec3f position;
    Vec3f velocity;
    ColliderCylinder collider;
} Drop;

// The two looks of a stream: a wide soft body and a bright textured core.
typedef struct StreamLook {
    float widthShare;
    Color_RGBA8 color;
    bool isTextured;
} StreamLook;

static ColliderCylinderInit sColliderInit =
    MARIO_ATTACK_CYLINDER_INIT(MARIO_DMG_WATER, 0x01, HARM_RADIUS, HARM_HEIGHT, -HARM_HEIGHT / 2);

static Drop sDrops[DROP_MAX];
static int32_t sNext;
static uint32_t sFrame;

void MarioSpray_Emit(PlayState* play, Player* player, int32_t jet, Vec3f position, Vec3f velocity, bool isHarmful) {
    Drop* drop = &sDrops[sNext];

    sNext = (sNext + 1) % DROP_MAX;
    *drop = (Drop){ .isActive = true, .isHarmful = isHarmful, .jet = (int16_t)jet, .born = sFrame };
    drop->position = position;
    drop->velocity = velocity;
    if (isHarmful) {
        Collider_InitCylinder(play, &drop->collider);
        Collider_SetCylinder(play, &drop->collider, &player->actor, &sColliderInit);
    }
}

static void Splash(PlayState* play, Drop* drop, Vec3f* position) {
    drop->isActive = false;
    if (drop->born % SPLASH_PERIOD == 0) {
        EffectSsGSplash_Spawn(play, position, NULL, NULL, 1, SPLASH_SCALE);
    }
}

static void UpdateDrop(PlayState* play, Drop* drop) {
    Vec3f previous = drop->position;
    CollisionPoly* poly = NULL;
    Vec3f hit;
    s32 bgId;

    if (drop->isHarmful && (drop->collider.base.atFlags & AT_HIT)) {
        Splash(play, drop, &previous);
        return;
    }
    drop->velocity.y -= DROP_GRAVITY;
    drop->position.x += drop->velocity.x;
    drop->position.y += drop->velocity.y;
    drop->position.z += drop->velocity.z;
    if (BgCheck_EntityLineTest1(&play->colCtx, &previous, &drop->position, &hit, &poly, true, true, true, true,
                                &bgId)) {
        Splash(play, drop, &hit);
        return;
    }
    if (++drop->age >= DROP_LIFE) {
        drop->isActive = false;
        return;
    }
    if (drop->isHarmful) {
        drop->collider.dim.pos.x = (s16)drop->position.x;
        drop->collider.dim.pos.y = (s16)drop->position.y;
        drop->collider.dim.pos.z = (s16)drop->position.z;
        CollisionCheck_SetAT(play, &play->colChkCtx, &drop->collider.base);
    }
}

void MarioSpray_Update(PlayState* play) {
    sFrame++;
    for (int32_t index = 0; index < DROP_MAX; index++) {
        // A new drop waits a frame at the nozzle, so the stream is seen to start there.
        if (sDrops[index].isActive && sDrops[index].born + 1 != sFrame) {
            UpdateDrop(play, &sDrops[index]);
        }
    }
}

static const Drop* FindFollower(const Drop* drop) {
    for (int32_t index = 0; index < DROP_MAX; index++) {
        const Drop* other = &sDrops[index];

        if (other->isActive && other->jet == drop->jet && other->born == drop->born + 1) {
            return other;
        }
    }
    return NULL;
}

// Across the stream as the camera sees it, so the flat strip always shows its width.
static Vec3f GetAcross(PlayState* play, const Vec3f* from, const Vec3f* to) {
    const Vec3f* eye = &GET_ACTIVE_CAM(play)->eye;
    const Vec3f along = { to->x - from->x, to->y - from->y, to->z - from->z };
    const Vec3f view = { eye->x - from->x, eye->y - from->y, eye->z - from->z };
    const Vec3f across = { along.y * view.z - along.z * view.y, along.z * view.x - along.x * view.z,
                           along.x * view.y - along.y * view.x };
    const float length = fmaxf(sqrtf(SQ(across.x) + SQ(across.y) + SQ(across.z)), 0.001f);

    return (Vec3f){ across.x / length, across.y / length, across.z / length };
}

static void WriteEnd(Vtx* pair, const Drop* drop, Vec3f across, const StreamLook* look) {
    const float width = (WIDTH_START + drop->age * WIDTH_GROWTH) * look->widthShare;
    const float fade = 1.0f - (float)drop->age / DROP_LIFE;

    for (int32_t side = 0; side < 2; side++) {
        const float reach = (side == 0) ? width : -width;
        Vtx_t* vertex = &pair[side].v;

        *vertex = (Vtx_t){ 0 };
        vertex->ob[0] = (int32_t)((drop->position.x + across.x * reach) * STEPS_PER_UNIT);
        vertex->ob[1] = (int32_t)((drop->position.y + across.y * reach) * STEPS_PER_UNIT);
        vertex->ob[2] = (int32_t)((drop->position.z + across.z * reach) * STEPS_PER_UNIT);
        vertex->tc[0] = (s16)(side * (WATER_TEXTURE_SIZE - 1) * TEXEL_FRACTION);
        vertex->tc[1] = (s16)(fmodf(drop->born * TEXELS_PER_DROP - sFrame * FLOW_PER_FRAME, WATER_TEXTURE_SIZE * 4) *
                              TEXEL_FRACTION);
        vertex->cn[0] = vertex->cn[1] = vertex->cn[2] = 255;
        vertex->cn[3] = (uint8_t)(255 * fade);
    }
}

static void SetupLook(Gfx** gfx, const StreamLook* look) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_2CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_PASS, G_RM_AA_ZB_XLU_SURF2);
    gSPClearGeometryMode((*gfx)++, G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN);
    gSPSetGeometryMode((*gfx)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetPrimColor((*gfx)++, 0, 0, look->color.r, look->color.g, look->color.b, look->color.a);
    if (!look->isTextured) {
        gSPTexture((*gfx)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineLERP((*gfx)++, 0, 0, 0, PRIMITIVE, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
        return;
    }
    gSPTexture((*gfx)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTextureLUT((*gfx)++, G_TT_NONE);
    gDPLoadTextureBlock((*gfx)++, gEffWaterRippleTex, G_IM_FMT_I, G_IM_SIZ_8b, WATER_TEXTURE_SIZE, WATER_TEXTURE_SIZE,
                        0, G_TX_MIRROR | G_TX_WRAP, G_TX_MIRROR | G_TX_WRAP, 6, 6, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetCombineLERP((*gfx)++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, COMBINED, 0, SHADE, 0);
}

static void DrawStreams(PlayState* play, Gfx** gfx, const StreamLook* look) {
    SetupLook(gfx, look);
    for (int32_t index = 0; index < DROP_MAX; index++) {
        const Drop* drop = &sDrops[index];
        const Drop* follower = drop->isActive ? FindFollower(drop) : NULL;

        if (follower == NULL) {
            continue;
        }

        Vtx* vertices = MARIO_ALLOC_GFX(play->state.gfxCtx, 4 * sizeof(Vtx));
        const Vec3f across = GetAcross(play, &follower->position, &drop->position);

        WriteEnd(&vertices[0], drop, across, look);
        WriteEnd(&vertices[2], follower, across, look);
        gSPVertex((*gfx)++, (uintptr_t)vertices, 4, 0);
        gSP2Triangles((*gfx)++, 0, 1, 2, 0, 2, 1, 3, 0);
    }
}

void MarioSpray_Draw(PlayState* play) {
    static const StreamLook kBody = { 1.0f, { 70, 165, 255, 170 }, false };
    static const StreamLook kCore = { 0.75f, { 235, 250, 255, 255 }, true };

    OPEN_DISPS(play->state.gfxCtx);

    Gfx* gfx = POLY_XLU_DISP;

    Matrix_Push();
    Matrix_Translate(0.0f, 0.0f, 0.0f, MTXMODE_NEW);
    Matrix_Scale(1.0f / STEPS_PER_UNIT, 1.0f / STEPS_PER_UNIT, 1.0f / STEPS_PER_UNIT, MTXMODE_APPLY);
    gSPMatrix(gfx++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    DrawStreams(play, &gfx, &kBody);
    DrawStreams(play, &gfx, &kCore);
    POLY_XLU_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
}

void MarioSpray_Reset(void) {
    for (int32_t index = 0; index < DROP_MAX; index++) {
        sDrops[index].isActive = false;
    }
}
