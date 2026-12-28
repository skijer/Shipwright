#include "tooie_mumbo_pads.h"

#include <math.h>
#include <stdlib.h>

#include "tooie_fx.h"
#include "tooie_lava.h"
#include "tooie_render.h"

#define PAD_KEY "banjo_tooie_form.mumbo_pad"
#define MAX_LIVE_PADS 4
#define TRANSFORM_MUMBO 0xD
#define TRANSFORM_GOLDEN_GOLIATH 0xE
#define MAYAHEM_TEMPLE_PAD_MODEL 0x7D8
#define MAYAHEM_TEMPLE_SPARKLE 0x9D5
// The pad model is 220 Banjo-Tooie units across: 88 game units, standing room for Mumbo with a margin.
#define PAD_RADIUS 44.0f
#define PAD_STAND_HEIGHT 20.0f
// DoorWarp1_PlayerInRange takes the player within 60 units of its centre; the heart container's reach is smaller.
#define WARP_CLEARANCE 62.0f
#define PICKUP_CLEARANCE 45.0f
#define FLOOR_PROBE_HEIGHT 50.0f
#define FLOOR_TOLERANCE 6.0f
#define STEP_TOLERANCE 30.0f
#define FLAT_FLOOR_NORMAL_Y 0.9f
#define LINE_TEST_HEIGHT 30.0f
#define SEARCH_ANGLES 16
#define RIM_SAMPLES 8
#define FULL_TURN_DEGREES 360.0f
#define SEARCH_INTERVAL_FRAMES 20
// Type 9 voids Link out. King Dodongo's whole arena is type 3: only the floor's sound tells its lava apart.
#define FLOOR_TYPE_VOID 9
#define DRAW_LIFT 0.5f
// The pad's face and glow lie on its top as translucent decals; lifted this far (Banjo-Tooie units) they clear it.
#define DECAL_LIFT 0.4f
#define PAD_MODEL_TRIANGLES 256
#define PAD_MODEL_CACHE_SIZE 4
#define GLOW_STARS 4
#define SWIRL_STARS 12
#define GLOW_RADIUS 30.0f
#define GLOW_TURNS_PER_SECOND 1.5f
#define GLOW_BOB_HEIGHT 10.0f
#define GLOW_BOB_RANGE 8.0f
#define GLOW_BOB_SPEED 3.0f
#define GLOW_ALPHA 0.8f
#define SWIRL_RISES_PER_SECOND 0.6f
#define SWIRL_TURNS_PER_RISE 2.0f
#define SWIRL_RADIUS 26.0f
#define SWIRL_HEIGHT 110.0f
#define STAR_SCALE 0.15f
#define FRAMES_PER_SECOND 20.0f

typedef struct PadModel {
    int32_t modelId;
    BtMesh mesh;
} PadModel;

typedef struct MumboPad {
    Actor actor;
    bool isPlaced;
    int32_t searchDelay;
} MumboPad;

// Roomy floors take the first ring; Twinrova's pillar tops only fit the pad close to the warp.
static const float kSearchRadii[] = { 130.0f, 165.0f, 200.0f, 240.0f, 115.0f, 107.0f, 300.0f, 360.0f, 420.0f, 480.0f };

// Mumbo's first pad in Banjo-Tooie wakes the Golden Goliath; here every boss's arena has one from the start, clear of
// the boss's own spot.
static const MumboPadPlacement kPlacements[] = {
    { SCENE_DEKU_TREE_BOSS, { 0.0f, -640.0f, 0.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_DODONGOS_CAVERN_BOSS, { -890.0f, -1523.76f, -3304.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_JABU_JABU_BOSS, { 0.0f, 0.0f, 170.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_FOREST_TEMPLE_BOSS, { 14.0f, -33.0f, -3315.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_FIRE_TEMPLE_BOSS, { 0.0f, 100.0f, 0.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_WATER_TEMPLE_BOSS, { 658.0f, 0.0f, 0.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_SHADOW_TEMPLE_BOSS, { -50.0f, 0.0f, 400.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
    { SCENE_SPIRIT_TEMPLE_BOSS, { 0.0f, 240.0f, 0.0f }, 0.0f, TRANSFORM_MUMBO, TOOIE_UNLOCK_FORM_MUMBO,
      TRANSFORM_GOLDEN_GOLIATH, MAYAHEM_TEMPLE_PAD_MODEL, MAYAHEM_TEMPLE_SPARKLE },
};

static const SOHModApi* sApi;
static int16_t sPadActorId = -1;
static MumboPad* sLivePads[MAX_LIVE_PADS];
static PadModel sPadModels[PAD_MODEL_CACHE_SIZE];
static uint32_t sPadModelCount;

static const MumboPadPlacement* GetPlacement(const MumboPad* pad) {
    return &kPlacements[pad->actor.params];
}

static bool IsNearActorOfId(PlayState* play, int32_t category, int16_t actorId, Vec3f spot, float clearance) {
    for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
        if (actor->id == actorId && Math_Vec3f_DistXZ(&actor->world.pos, &spot) < clearance) {
            return true;
        }
    }
    return false;
}

static bool IsSafeFloorType(PlayState* play, CollisionPoly* poly, s32 bgId) {
    return SurfaceType_GetFloorType(&play->colCtx, poly, bgId) != FLOOR_TYPE_VOID &&
           !TooieLava_IsLava(play, poly, bgId);
}

// The floor under (x, z) near height y, flat and safe to stand on; BGCHECK_Y_MIN without one.
static float FindSafeFloor(PlayState* play, float x, float y, float z) {
    Vec3f probe = { x, y + FLOOR_PROBE_HEIGHT, z };
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &poly, &bgId, &probe);

    if (poly == NULL || floorY <= BGCHECK_Y_MIN || COLPOLY_GET_NORMAL(poly->normal.y) < FLAT_FLOOR_NORMAL_Y ||
        !IsSafeFloorType(play, poly, bgId)) {
        return BGCHECK_Y_MIN;
    }
    return floorY;
}

static bool IsUnderWater(PlayState* play, Vec3f spot) {
    WaterBox* waterBox = NULL;
    float surface = 0.0f;

    return WaterBox_GetSurface1(play, &play->colCtx, spot.x, spot.z, &surface, &waterBox) && surface > spot.y;
}

// The whole pad must rest on one level floor: its rim samples find the centre's height.
static bool HasLevelRim(PlayState* play, Vec3f center) {
    for (int32_t index = 0; index < RIM_SAMPLES; index++) {
        const float angle = 2.0f * M_PI * index / RIM_SAMPLES;
        const float rimY =
            FindSafeFloor(play, center.x + sinf(angle) * PAD_RADIUS, center.y, center.z + cosf(angle) * PAD_RADIUS);

        if (fabsf(rimY - center.y) > FLOOR_TOLERANCE) {
            return false;
        }
    }
    return true;
}

static bool IsInSightOfAnchor(PlayState* play, Vec3f anchor, Vec3f spot) {
    Vec3f from = { anchor.x, anchor.y + LINE_TEST_HEIGHT, anchor.z };
    Vec3f to = { spot.x, spot.y + LINE_TEST_HEIGHT, spot.z };
    Vec3f hit;
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;

    return !BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, false, false, true, &bgId);
}

static bool TryPlace(PlayState* play, Vec3f anchor, float radius, float yawDegrees, Vec3f* outCenter) {
    const float yaw = yawDegrees * TOOIE_RADIANS_PER_DEGREE;
    Vec3f spot = { anchor.x + sinf(yaw) * radius, anchor.y, anchor.z + cosf(yaw) * radius };

    spot.y = FindSafeFloor(play, spot.x, anchor.y, spot.z);
    if (fabsf(spot.y - anchor.y) > STEP_TOLERANCE || IsUnderWater(play, spot) || !HasLevelRim(play, spot) ||
        !IsInSightOfAnchor(play, anchor, spot) ||
        IsNearActorOfId(play, ACTORCAT_ITEMACTION, ACTOR_DOOR_WARP1, spot, WARP_CLEARANCE + PAD_RADIUS) ||
        IsNearActorOfId(play, ACTORCAT_MISC, ACTOR_ITEM_B_HEART, spot, PICKUP_CLEARANCE + PAD_RADIUS) ||
        IsNearActorOfId(play, ACTORCAT_MISC, ACTOR_EN_ITEM00, spot, PICKUP_CLEARANCE + PAD_RADIUS)) {
        return false;
    }
    *outCenter = spot;
    return true;
}

// The nearest ring spot around the anchor that passes, the placement's own direction first.
static bool FindPadSpot(PlayState* play, const MumboPadPlacement* placement, Vec3f anchor, Vec3f* outCenter) {
    for (size_t ring = 0; ring < ARRAY_COUNT(kSearchRadii); ring++) {
        for (int32_t step = 0; step < SEARCH_ANGLES; step++) {
            const int32_t side = (step % 2 == 0) ? 1 : -1;
            const float yaw = placement->preferredYaw + side * ((step + 1) / 2) * FULL_TURN_DEGREES / SEARCH_ANGLES;

            if (TryPlace(play, anchor, kSearchRadii[ring], yaw, outCenter)) {
                return true;
            }
        }
    }
    return false;
}

static void ForgetPad(const MumboPad* pad) {
    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        if (sLivePads[index] == pad) {
            sLivePads[index] = NULL;
        }
    }
}

static void RememberPad(MumboPad* pad) {
    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        if (sLivePads[index] == NULL) {
            sLivePads[index] = pad;
            return;
        }
    }
}

// Room -1 keeps the pad through the room changes of the boss's entry (King Dodongo's room loads after the warp).
static void InitPad(Actor* actor, PlayState* play) {
    actor->room = -1;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    RememberPad((MumboPad*)actor);
}

static void DestroyPad(Actor* actor, PlayState* play) {
    ForgetPad((MumboPad*)actor);
}

// An arena's floor may still be loading, or hold no room yet: the pad keeps looking for its spot.
static void UpdatePad(Actor* actor, PlayState* play) {
    MumboPad* pad = (MumboPad*)actor;
    const MumboPadPlacement* placement = GetPlacement(pad);
    Vec3f center;

    if (pad->isPlaced || pad->searchDelay-- > 0) {
        return;
    }
    if (!FindPadSpot(play, placement, actor->home.pos, &center)) {
        pad->searchDelay = SEARCH_INTERVAL_FRAMES;
        return;
    }
    actor->world.pos = center;
    actor->shape.rot.y = Math_Vec3f_Yaw(&center, &actor->home.pos);
    pad->isPlaced = true;
}

static void LiftDecals(BtMesh* mesh) {
    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        BtMeshTriangle* triangle = &mesh->triangles[index];

        if ((triangle->flags & BT_MESH_TRANSLUCENT) == 0) {
            continue;
        }
        for (int32_t corner = 0; corner < 3; corner++) {
            triangle->vertices[corner].position[1] += DECAL_LIFT;
        }
    }
}

// The pad model once per asset, its decals lifted off the top they share with the stone.
static const BtMesh* GetPadModel(int32_t modelId) {
    for (uint32_t index = 0; index < sPadModelCount; index++) {
        if (sPadModels[index].modelId == modelId) {
            return sPadModels[index].mesh.triangleCount > 0 ? &sPadModels[index].mesh : NULL;
        }
    }
    if (sPadModelCount == PAD_MODEL_CACHE_SIZE) {
        return NULL;
    }

    PadModel* slot = &sPadModels[sPadModelCount++];

    slot->modelId = modelId;
    slot->mesh.triangles = malloc(PAD_MODEL_TRIANGLES * sizeof(BtMeshTriangle));
    slot->mesh.capacity = (slot->mesh.triangles != NULL) ? PAD_MODEL_TRIANGLES : 0;
    if (slot->mesh.triangles == NULL || !bt_get_model_mesh(modelId, &slot->mesh)) {
        slot->mesh.triangleCount = 0;
        return NULL;
    }
    LiftDecals(&slot->mesh);
    return &slot->mesh;
}

static void DrawStar(PlayState* play, int32_t sprite, Vec3f position, float alpha) {
    float tooie[3];

    Tooie_ToTooieUnits(position, tooie);
    TooieFx_DrawBillboard(play, sprite, 0, tooie, STAR_SCALE, alpha);
}

static void DrawGlow(PlayState* play, const MumboPad* pad, int32_t starCount, float seconds) {
    const Vec3f center = pad->actor.world.pos;

    for (int32_t index = 0; index < starCount; index++) {
        const float angle = seconds * GLOW_TURNS_PER_SECOND + 2.0f * M_PI * index / starCount;
        const float bob = GLOW_BOB_HEIGHT + GLOW_BOB_RANGE * sinf(seconds * GLOW_BOB_SPEED + index);
        const Vec3f star = { center.x + sinf(angle) * GLOW_RADIUS, center.y + bob,
                             center.z + cosf(angle) * GLOW_RADIUS };

        DrawStar(play, GetPlacement(pad)->sparkleSprite, star, GLOW_ALPHA);
    }
}

// Stars wind up around the caster while the spell lasts, as the pad's magic rises.
static void DrawSwirl(PlayState* play, const MumboPad* pad, float seconds) {
    const Vec3f center = pad->actor.world.pos;

    for (int32_t index = 0; index < SWIRL_STARS; index++) {
        const float share = fmodf(seconds * SWIRL_RISES_PER_SECOND + (float)index / SWIRL_STARS, 1.0f);
        const float angle = share * SWIRL_TURNS_PER_RISE * 2.0f * M_PI + index;
        const Vec3f star = { center.x + sinf(angle) * SWIRL_RADIUS, center.y + share * SWIRL_HEIGHT,
                             center.z + cosf(angle) * SWIRL_RADIUS };

        DrawStar(play, GetPlacement(pad)->sparkleSprite, star, 1.0f - share * 0.5f);
    }
}

static void DrawPad(Actor* actor, PlayState* play) {
    const MumboPad* pad = (const MumboPad*)actor;
    const float seconds = play->gameplayFrames / FRAMES_PER_SECOND;
    const Vec3f lifted = { actor->world.pos.x, actor->world.pos.y + DRAW_LIFT, actor->world.pos.z };
    BtModelTransform transform;

    if (!pad->isPlaced || !bt_is_rom_loaded() || !sApi->IsFormActive(TOOIE_FORM_KEY)) {
        return;
    }

    const BtMesh* mesh = GetPadModel(GetPlacement(pad)->padModel);

    if (mesh == NULL) {
        return;
    }
    TooieRender_MakeFacingTransform(actor->shape.rot.y / TOOIE_BINANG_PER_DEGREE, &transform);
    TooieRender_DrawFadedMesh(play, mesh, lifted, &transform, 1.0f);
    if (TooieMumboPads_IsDancing()) {
        DrawSwirl(play, pad, TooieMumboPads_GetPhaseSeconds());
        return;
    }
    DrawGlow(play, pad, GLOW_STARS, seconds);
}

bool TooieMumboPads_FindPadUnder(PlayState* play, Vec3f feet, MumboPadSpot* outSpot) {
    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        MumboPad* pad = sLivePads[index];

        if (pad == NULL || !pad->isPlaced || Math_Vec3f_DistXZ(&pad->actor.world.pos, &feet) > PAD_RADIUS ||
            fabsf(feet.y - pad->actor.world.pos.y) > PAD_STAND_HEIGHT) {
            continue;
        }
        outSpot->placement = GetPlacement(pad);
        outSpot->center = pad->actor.world.pos;
        return true;
    }
    return false;
}

static bool HasPad(void) {
    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        if (sLivePads[index] != NULL) {
            return true;
        }
    }
    return false;
}

static void SpawnArenaPad(void) {
    PlayState* play = gPlayState;

    if (play == NULL || sPadActorId < 0 || HasPad()) {
        return;
    }
    for (size_t index = 0; index < ARRAY_COUNT(kPlacements); index++) {
        const Vec3f* center = &kPlacements[index].center;

        if (kPlacements[index].sceneId == play->sceneNum) {
            Actor_Spawn(&play->actorCtx, play, sPadActorId, center->x, center->y, center->z, 0, 0, 0, (int16_t)index);
        }
    }
}

// The beaten boss's blue warp may open on the pad, which then finds itself a spot beside it.
static void MakeRoomForWarp(void* warpPointer) {
    const Actor* warp = (const Actor*)warpPointer;

    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        MumboPad* pad = sLivePads[index];

        if (pad != NULL && Math_Vec3f_DistXZ(&pad->actor.world.pos, &warp->world.pos) < WARP_CLEARANCE + PAD_RADIUS) {
            pad->actor.home.pos = warp->world.pos;
            pad->isPlaced = false;
        }
    }
}

static void ForgetSpellOnSceneInit(int16_t sceneNum) {
    TooieMumboPads_ForgetSpell();
}

static bool ReadPad(Vec3f* outCenter) {
    for (int32_t index = 0; index < MAX_LIVE_PADS; index++) {
        if (sLivePads[index] != NULL && sLivePads[index]->isPlaced) {
            *outCenter = sLivePads[index]->actor.world.pos;
            return true;
        }
    }
    return false;
}

static const TooieMumboPadsDebugService kDebugService = {
    .ReadPad = ReadPad,
    .GetSpellPhase = TooieMumboPads_GetSpellPhase,
};

void TooieMumboPads_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = PAD_KEY;
    definition.description = "Mumbo's pad from Banjo-Tooie";
    definition.category = ACTORCAT_MISC;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(MumboPad);
    definition.init = InitPad;
    definition.destroy = DestroyPad;
    definition.update = UpdatePad;
    definition.draw = DrawPad;
    sPadActorId = api->RegisterActor(&definition);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorInit, ACTOR_DOOR_WARP1, MakeRoomForWarp);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, SpawnArenaPad);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetSpellOnSceneInit);
    if (SOH_MOD_API_HAS(api, PublishService)) {
        api->PublishService(TOOIE_MUMBO_PADS_DEBUG_SERVICE, (void*)&kDebugService);
    }
}
