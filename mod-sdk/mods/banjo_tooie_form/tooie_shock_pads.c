#include "tooie_shock_pads.h"

#include <math.h>

#include "tooie_fx.h"
#include "tooie_unlocks.h"

#define PAD_KEY "banjo_tooie_form.shock_spring_pad"
#define PAD_MODEL 0x635
#define MAX_PADS 4
#define PAD_RADIUS 32.0f
#define PAD_REACH_Y 15.0f
#define SOIL_DISTANCE 90.0f
#define SOIL_SWITCH_MASK 0x3F
#define PLACE_HEADINGS 16
#define PROBE_RISE 40.0f
#define MAX_FLOOR_STEP 30.0f
#define TILT_PENALTY 400.0f
#define ROOF_PENALTY 1000.0f
#define SIDE_PENALTY 100.0f
#define PAD_SIDES 8
#define SIDE_REACH 48.0f
#define SPRING_HEIGHT 320.0f
#define BODY_PROBE_HEIGHT 20.0f
// The game fades a pad whose jump the character cannot do to 90 of 255 (func_80800148_chshockjump).
#define UNUSABLE_ALPHA (90.0f / 255.0f)
#define TRANSFORM_PAIR 0x1
#define TRANSFORM_KAZOOIE 0xB

typedef struct Pad {
    Vec3f soil;
    int32_t plantedSwitch;
    Vec3f position;
    bool isPlaced;
    bool isBeside;
    Actor* actor;
} Pad;

static const SOHModApi* sApi;
static int16_t sPadActorId = -1;
static Pad sPads[MAX_PADS];
static uint32_t sPadCount;
static int32_t sTransformation;

static bool AreShown(void) {
    return sApi->IsFormActive(TOOIE_FORM_KEY) && bt_is_rom_loaded();
}

static bool CanSpring(void) {
    return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP) &&
           (sTransformation == TRANSFORM_PAIR || sTransformation == TRANSFORM_KAZOOIE);
}

static bool HasClearSky(PlayState* play, Vec3f spot) {
    Vec3f from = { spot.x, spot.y + BODY_PROBE_HEIGHT, spot.z };
    Vec3f to = { spot.x, spot.y + SPRING_HEIGHT, spot.z };
    Vec3f hit;
    CollisionPoly* ceiling = NULL;
    int32_t bgId;

    return !BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &ceiling, false, false, true, true, &bgId);
}

static bool IsWalled(PlayState* play, Vec3f from, Vec3f to) {
    Vec3f hit;
    CollisionPoly* wall = NULL;
    int32_t bgId;

    from.y += BODY_PROBE_HEIGHT;
    to.y = from.y;
    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &wall, true, false, false, true, &bgId);
}

// How many of the pad's sides hang over an edge or push into a wall.
static int32_t CountBlockedSides(PlayState* play, Vec3f spot) {
    int32_t blocked = 0;

    for (int32_t side = 0; side < PAD_SIDES; side++) {
        const float yaw = side * (360.0f / PAD_SIDES) * TOOIE_RADIANS_PER_DEGREE;
        Vec3f rim = { spot.x + sinf(yaw) * SIDE_REACH, spot.y + PROBE_RISE, spot.z + cosf(yaw) * SIDE_REACH };
        CollisionPoly* floor = NULL;
        int32_t bgId;
        const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &rim);

        if (floor == NULL || fabsf(floorY - spot.y) > PAD_REACH_Y || IsWalled(play, spot, rim)) {
            blocked++;
        }
    }
    return blocked;
}

// Lower is better: how far from level with the soil, tilted, cramped or roofed over the ground is. Negative where no
// pad fits.
static float RateSpot(PlayState* play, Vec3f soil, float yaw, Vec3f* outSpot) {
    Vec3f above = { soil.x + sinf(yaw) * SOIL_DISTANCE, soil.y + PROBE_RISE, soil.z + cosf(yaw) * SOIL_DISTANCE };
    CollisionPoly* floor = NULL;
    int32_t bgId;
    const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &above);
    const float step = fabsf(floorY - soil.y);

    if (floor == NULL || step > MAX_FLOOR_STEP || IsWalled(play, soil, above)) {
        return -1.0f;
    }
    *outSpot = (Vec3f){ above.x, floorY, above.z };
    return step + (1.0f - COLPOLY_GET_NORMAL(floor->normal.y)) * TILT_PENALTY +
           CountBlockedSides(play, *outSpot) * SIDE_PENALTY + (HasClearSky(play, *outSpot) ? 0.0f : ROOF_PENALTY);
}

// The best open ground a step away, clear of the sprout and of the platform it grows into.
static bool PlaceBeside(PlayState* play, Pad* pad) {
    float best = INFINITY;

    for (int32_t heading = 0; heading < PLACE_HEADINGS; heading++) {
        const float yaw = heading * (360.0f / PLACE_HEADINGS) * TOOIE_RADIANS_PER_DEGREE;
        Vec3f spot;
        const float rating = RateSpot(play, pad->soil, yaw, &spot);

        if (rating < 0.0f || rating >= best) {
            continue;
        }
        best = rating;
        pad->position = spot;
        pad->isPlaced = true;
    }
    return pad->isPlaced;
}

static bool PlaceOnSoil(PlayState* play, Pad* pad) {
    Vec3f above = { pad->soil.x, pad->soil.y + PROBE_RISE, pad->soil.z };
    CollisionPoly* floor = NULL;
    int32_t bgId;
    const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &above);

    pad->position = (Vec3f){ pad->soil.x, (floor != NULL) ? floorY : pad->soil.y, pad->soil.z };
    pad->isPlaced = true;
    return true;
}

static bool PlacePad(PlayState* play, Pad* pad) {
    pad->isBeside = Flags_GetSwitch(play, pad->plantedSwitch);
    return pad->isBeside ? PlaceBeside(play, pad) : PlaceOnSoil(play, pad);
}

static void InitPad(Actor* actor, PlayState* play) {
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    actor->room = -1;
}

static void DestroyPad(Actor* actor, PlayState* play) {
    for (uint32_t index = 0; index < sPadCount; index++) {
        if (sPads[index].actor == actor) {
            sPads[index].actor = NULL;
        }
    }
}

static bool IsMisplaced(PlayState* play, const Pad* pad) {
    return pad->isBeside != (Flags_GetSwitch(play, pad->plantedSwitch) != 0);
}

// A bean planted here takes the soil back: the pad comes back beside it.
static void UpdatePad(Actor* actor, PlayState* play) {
    if (!AreShown()) {
        Actor_Kill(actor);
        return;
    }
    for (uint32_t index = 0; index < sPadCount; index++) {
        if (sPads[index].actor == actor && IsMisplaced(play, &sPads[index])) {
            sPads[index].isPlaced = false;
            Actor_Kill(actor);
        }
    }
}

static void DrawPad(Actor* actor, PlayState* play) {
    const float rotation[3] = { 0.0f, 0.0f, 0.0f };
    float position[3];

    Tooie_ToTooieUnits(actor->world.pos, position);
    TooieFx_DrawModel(play, PAD_MODEL, position, rotation, 1.0f, CanSpring() ? 1.0f : UNUSABLE_ALPHA);
}

static void SpawnPads(void) {
    PlayState* play = gPlayState;

    if (play == NULL || sPadCount == 0 || sPadActorId < 0 || !AreShown()) {
        return;
    }
    for (uint32_t index = 0; index < sPadCount; index++) {
        Pad* pad = &sPads[index];

        if (pad->actor == NULL && (pad->isPlaced || PlacePad(play, pad))) {
            pad->actor = Actor_Spawn(&play->actorCtx, play, sPadActorId, pad->position.x, pad->position.y,
                                     pad->position.z, 0, 0, 0, 0);
        }
    }
}

// The soil an adult never planted removes itself as it spawns, so its place is noted before it runs.
static void NoteSoil(void* actor, bool* result) {
    const Vec3f soil = ((Actor*)actor)->home.pos;
    const int32_t plantedSwitch = ((Actor*)actor)->params & SOIL_SWITCH_MASK;

    for (uint32_t index = 0; index < sPadCount; index++) {
        if (Math_Vec3f_DistXYZ(&sPads[index].soil, (Vec3f*)&soil) < SOIL_DISTANCE) {
            return;
        }
    }
    if (sPadCount < MAX_PADS) {
        sPads[sPadCount++] = (Pad){ .soil = soil, .plantedSwitch = plantedSwitch };
    }
}

// The pad stands in for the bare soil; a planted one keeps its sprout.
static void HideBareSoil(Actor* actor, PlayState* play, bool* drawVanilla) {
    if (AreShown() && !Flags_GetSwitch(play, actor->params & SOIL_SWITCH_MASK)) {
        *drawVanilla = false;
    }
}

static void ForgetScene(int16_t sceneNum) {
    sPadCount = 0;
}

static bool IsStandingOnPad(const BtPlayerState* state) {
    const Vec3f feet = Tooie_ToGameUnits(state->position);

    for (uint32_t index = 0; index < sPadCount && state->isGrounded; index++) {
        const Vec3f* pad = &sPads[index].position;
        const float dx = feet.x - pad->x;
        const float dz = feet.z - pad->z;

        if (sPads[index].actor != NULL && dx * dx + dz * dz < PAD_RADIUS * PAD_RADIUS &&
            fabsf(feet.y - pad->y) < PAD_REACH_Y) {
            return true;
        }
    }
    return false;
}

void TooieShockPads_Arm(BtBanjo* banjo, const BtPlayerState* state) {
    sTransformation = state->transformation;
    if (AreShown() && CanSpring() && IsStandingOnPad(state)) {
        bt_banjo_touch_shock_spring_pad(banjo);
    }
}

bool TooieShockPads_ReadPosition(uint32_t index, Vec3f* outPosition) {
    if (index >= sPadCount || sPads[index].actor == NULL) {
        return false;
    }
    *outPosition = sPads[index].position;
    return true;
}

void TooieShockPads_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = PAD_KEY;
    definition.description = "A Banjo-Kazooie Shock Spring Jump pad on soft soil";
    definition.category = ACTORCAT_MISC;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(Actor);
    definition.init = InitPad;
    definition.destroy = DestroyPad;
    definition.update = UpdatePad;
    definition.draw = DrawPad;
    sPadActorId = api->RegisterActor(&definition);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetScene);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, SpawnPads);
    SOH_REGISTER_HOOK_FOR_ID(api, ShouldActorInit, ACTOR_OBJ_BEAN, NoteSoil);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDraw, ACTOR_OBJ_BEAN, HideBareSoil);
}
