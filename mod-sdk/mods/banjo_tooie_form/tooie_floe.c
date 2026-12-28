#include "tooie_floe.h"

#define FLOE_KEY "banjo_tooie_form.floe"
#define ICE_HALF_SIDE 40
#define FOOTHOLD_HALF_SIDE 14
#define ICE_THICKNESS 8
#define ICE_GROW_SECONDS 0.3f
#define ICE_FLOAT_SECONDS 8.0f
#define ICE_MELT_SECONDS 1.0f
#define ICE_MIN_SCALE 0.2f
#define ICE_ALPHA 190
#define MAX_ICE_FLOES 6
// The shard's model is as big as Link's whole body at a scale of 1.
#define CHIP_SCALE 0.12f
#define CHIP_SPEED 2.5f
#define CHIP_RISE 3.0f
#define CHIP_FALL -0.4f
#define CHIP_LIFE_FRAMES 14

typedef enum FloePhase {
    FLOE_PHASE_GROW,
    FLOE_PHASE_FLOAT,
    FLOE_PHASE_MELT,
} FloePhase;

typedef struct TooieFloe {
    DynaPolyActor dyna;
    float seconds;
    FloePhase phase;
} TooieFloe;

typedef struct FloeShape {
    Vec3i vertices[4];
    CollisionPoly polys[2];
    SurfaceType surfaceTypes[1];
    CollisionHeader header;
} FloeShape;

static FloeShape sShapes[2];
static int16_t sFloeActorId = -1;
static TooieFloe* sIceFloes[MAX_ICE_FLOES];

static Vtx sIceVertices[] = {
    VTX(-ICE_HALF_SIDE, 0, -ICE_HALF_SIDE, 0, 0, 215, 240, 255, 255),
    VTX(ICE_HALF_SIDE, 0, -ICE_HALF_SIDE, 0, 0, 235, 250, 255, 255),
    VTX(ICE_HALF_SIDE, 0, ICE_HALF_SIDE, 0, 0, 200, 230, 255, 255),
    VTX(-ICE_HALF_SIDE, 0, ICE_HALF_SIDE, 0, 0, 225, 245, 255, 255),
    VTX(-ICE_HALF_SIDE, -ICE_THICKNESS, -ICE_HALF_SIDE, 0, 0, 120, 180, 230, 255),
    VTX(ICE_HALF_SIDE, -ICE_THICKNESS, -ICE_HALF_SIDE, 0, 0, 120, 180, 230, 255),
    VTX(ICE_HALF_SIDE, -ICE_THICKNESS, ICE_HALF_SIDE, 0, 0, 120, 180, 230, 255),
    VTX(-ICE_HALF_SIDE, -ICE_THICKNESS, ICE_HALF_SIDE, 0, 0, 120, 180, 230, 255),
};

static Gfx sIceDisplayList[] = {
    gsSPVertex(sIceVertices, 8, 0),
    gsSP2Triangles(0, 2, 1, 0, 0, 3, 2, 0),
    gsSP2Triangles(0, 1, 5, 0, 0, 5, 4, 0),
    gsSP2Triangles(1, 2, 6, 0, 1, 6, 5, 0),
    gsSP2Triangles(2, 3, 7, 0, 2, 7, 6, 0),
    gsSP2Triangles(3, 0, 4, 0, 3, 4, 7, 0),
    gsSPEndDisplayList(),
};

// Wound counter-clockwise seen from above, so the game reads the quad as floor.
static void BuildShape(FloeShape* shape, int32_t halfSide) {
    shape->vertices[0] = (Vec3i){ -halfSide, 0, -halfSide };
    shape->vertices[1] = (Vec3i){ halfSide, 0, -halfSide };
    shape->vertices[2] = (Vec3i){ -halfSide, 0, halfSide };
    shape->vertices[3] = (Vec3i){ halfSide, 0, halfSide };
    shape->polys[0] = (CollisionPoly){ .type = 0, .flags_vIA = 0, .flags_vIB = 2, .vIC = 1 };
    shape->polys[1] = (CollisionPoly){ .type = 0, .flags_vIA = 1, .flags_vIB = 2, .vIC = 3 };
    shape->header = (CollisionHeader){
        .minBounds = { -halfSide, 0, -halfSide },
        .maxBounds = { halfSide, 0, halfSide },
        .numVertices = ARRAY_COUNT(shape->vertices),
        .vtxList = shape->vertices,
        .numPolygons = ARRAY_COUNT(shape->polys),
        .polyList = shape->polys,
        .surfaceTypeList = shape->surfaceTypes,
    };
}

float TooieFloe_GetHalfSide(TooieFloeKind kind) {
    return (kind == TOOIE_FLOE_ICE) ? ICE_HALF_SIDE : FOOTHOLD_HALF_SIDE;
}

static TooieFloeKind GetKind(const Actor* actor) {
    return (actor->params == TOOIE_FLOE_ICE) ? TOOIE_FLOE_ICE : TOOIE_FLOE_FOOTHOLD;
}

static void StartMelt(TooieFloe* floe) {
    floe->phase = FLOE_PHASE_MELT;
    floe->seconds = 0.0f;
    Audio_PlayActorSound2(&floe->dyna.actor, NA_SE_EV_ICE_MELT);
}

// The oldest floe melts away once too many float at once, as MM's ice arrow platforms do.
static void TrackIceFloe(TooieFloe* floe) {
    if (sIceFloes[0] != NULL && sIceFloes[MAX_ICE_FLOES - 1] != NULL && sIceFloes[0]->phase != FLOE_PHASE_MELT) {
        StartMelt(sIceFloes[0]);
    }
    for (int32_t index = 0; index < MAX_ICE_FLOES; index++) {
        if (sIceFloes[index] == NULL) {
            sIceFloes[index] = floe;
            return;
        }
    }
    for (int32_t index = 0; index < MAX_ICE_FLOES - 1; index++) {
        sIceFloes[index] = sIceFloes[index + 1];
    }
    sIceFloes[MAX_ICE_FLOES - 1] = floe;
}

static void ForgetIceFloe(const TooieFloe* floe) {
    for (int32_t index = 0; index < MAX_ICE_FLOES; index++) {
        if (sIceFloes[index] == floe) {
            sIceFloes[index] = NULL;
        }
    }
}

// One chip hops off each corner as the water freezes.
static void SpawnChips(PlayState* play, const Vec3f* center) {
    Vec3f fall = { 0.0f, CHIP_FALL, 0.0f };

    for (int32_t corner = 0; corner < 4; corner++) {
        const float sideX = (corner & 1) ? 1.0f : -1.0f;
        const float sideZ = (corner & 2) ? 1.0f : -1.0f;
        Vec3f position = { center->x + sideX * ICE_HALF_SIDE, center->y, center->z + sideZ * ICE_HALF_SIDE };
        Vec3f velocity = { sideX * CHIP_SPEED, CHIP_RISE + Rand_ZeroFloat(CHIP_RISE), sideZ * CHIP_SPEED };

        EffectSsIcePiece_Spawn(play, &position, CHIP_SCALE * (0.6f + Rand_ZeroOne()), &velocity, &fall,
                               CHIP_LIFE_FRAMES);
    }
}

static void InitFloe(Actor* actor, PlayState* play) {
    TooieFloe* floe = (TooieFloe*)actor;
    const TooieFloeKind kind = GetKind(actor);

    actor->shape.rot = (Vec3s){ 0, 0, 0 };
    actor->world.rot = actor->shape.rot;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Actor_SetScale(actor, (kind == TOOIE_FLOE_ICE) ? ICE_MIN_SCALE : 1.0f);
    DynaPolyActor_Init(&floe->dyna, DPM_PLAYER);
    floe->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, actor, &sShapes[kind].header);
    floe->phase = (kind == TOOIE_FLOE_ICE) ? FLOE_PHASE_GROW : FLOE_PHASE_FLOAT;
    floe->seconds = 0.0f;
    if (kind != TOOIE_FLOE_ICE) {
        return;
    }
    TrackIceFloe(floe);
    Audio_PlayActorSound2(actor, NA_SE_EV_ICE_FREEZE);
    SpawnChips(play, &actor->world.pos);
}

static void DestroyFloe(Actor* actor, PlayState* play) {
    TooieFloe* floe = (TooieFloe*)actor;

    DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, floe->dyna.bgId);
    ForgetIceFloe(floe);
}

static void SetFlatScale(Actor* actor, float scale) {
    actor->scale.x = scale;
    actor->scale.y = 1.0f;
    actor->scale.z = scale;
}

static void UpdateIce(TooieFloe* floe, PlayState* play) {
    Actor* actor = &floe->dyna.actor;

    floe->seconds += Tooie_GetDeltaSeconds();
    switch (floe->phase) {
        case FLOE_PHASE_GROW:
            SetFlatScale(actor, MIN(1.0f, ICE_MIN_SCALE + (1.0f - ICE_MIN_SCALE) * floe->seconds / ICE_GROW_SECONDS));
            if (floe->seconds >= ICE_GROW_SECONDS) {
                floe->phase = FLOE_PHASE_FLOAT;
                floe->seconds = 0.0f;
            }
            break;
        case FLOE_PHASE_FLOAT:
            if (floe->seconds >= ICE_FLOAT_SECONDS) {
                StartMelt(floe);
            }
            break;
        case FLOE_PHASE_MELT:
            SetFlatScale(actor, 1.0f - floe->seconds / ICE_MELT_SECONDS);
            if (floe->seconds >= ICE_MELT_SECONDS) {
                Actor_Kill(actor);
            }
            break;
        default:
            Actor_Kill(actor);
            break;
    }
}

static void UpdateFloe(Actor* actor, PlayState* play) {
    if (GetKind(actor) == TOOIE_FLOE_ICE) {
        UpdateIce((TooieFloe*)actor, play);
    }
}

static void DrawFloe(Actor* actor, PlayState* play) {
    if (GetKind(actor) != TOOIE_FLOE_ICE) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPClearGeometryMode(POLY_XLU_DISP++, G_LIGHTING | G_CULL_BACK);
    gDPSetCombineLERP(POLY_XLU_DISP++, 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE, 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, ICE_ALPHA);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_XLU_DISP++, sIceDisplayList);
    CLOSE_DISPS(play->state.gfxCtx);
}

Actor* TooieFloe_Spawn(PlayState* play, Vec3f top, TooieFloeKind kind) {
    if (sFloeActorId < 0) {
        return NULL;
    }
    return Actor_Spawn(&play->actorCtx, play, sFloeActorId, top.x, top.y, top.z, 0, 0, 0, (int16_t)kind);
}

static void ForgetIceFloes(int16_t sceneNum) {
    for (int32_t index = 0; index < MAX_ICE_FLOES; index++) {
        sIceFloes[index] = NULL;
    }
}

void TooieFloe_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    BuildShape(&sShapes[TOOIE_FLOE_ICE], ICE_HALF_SIDE);
    BuildShape(&sShapes[TOOIE_FLOE_FOOTHOLD], FOOTHOLD_HALF_SIDE);
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = FLOE_KEY;
    definition.description = "Banjo-Tooie form's own floor: snowball ice, termite foothold";
    definition.category = ACTORCAT_BG;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(TooieFloe);
    definition.init = InitFloe;
    definition.destroy = DestroyFloe;
    definition.update = UpdateFloe;
    definition.draw = DrawFloe;
    sFloeActorId = api->RegisterActor(&definition);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetIceFloes);
}
