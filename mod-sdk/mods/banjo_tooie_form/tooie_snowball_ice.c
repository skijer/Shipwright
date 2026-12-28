#include "tooie_snowball_ice.h"

#include <math.h>

#include "tooie_floe.h"
#include "tooie_gimmicks.h"
#include "tooie_transform.h"

#define TRANSFORM_SNOWBALL 0x2
#define FREEZE_AHEAD 30.0f
// The snowball freezes the water it is about to roll into, not a lake far below a cliff or the surface over its head.
#define MAX_HEIGHT_OVER_WATER 40.0f
#define MAX_DEPTH_UNDER_WATER 5.0f
#define ICE_RISE 1.0f
#define FLOOR_PROBE_RISE 30.0f
#define FREEZE_COOLDOWN_SECONDS 0.15f

static float sCooldownSeconds;
static uint32_t sFloeCount;

static bool HasFloorAtSurface(PlayState* play, Vec3f point, float surface) {
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f probe = { point.x, surface + FLOOR_PROBE_RISE, point.z };
    const float floor = BgCheck_EntityRaycastFloor3(&play->colCtx, &poly, &bgId, &probe);

    return poly != NULL && floor >= surface - ICE_RISE;
}

static bool FindOpenWaterAhead(PlayState* play, const BtPlayerState* state, Vec3f* outIceTop) {
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const float reach = TooieTransform_GetBodyRadius() + FREEZE_AHEAD;
    const Vec3f ahead = { feet.x + sinf(yaw) * reach, feet.y, feet.z + cosf(yaw) * reach };
    WaterBox* waterBox = NULL;
    float surface = 0.0f;

    if (!WaterBox_GetSurface1(play, &play->colCtx, ahead.x, ahead.z, &surface, &waterBox) ||
        feet.y < surface - MAX_DEPTH_UNDER_WATER || feet.y > surface + MAX_HEIGHT_OVER_WATER ||
        HasFloorAtSurface(play, ahead, surface)) {
        return false;
    }
    *outIceTop = (Vec3f){ ahead.x, surface + ICE_RISE, ahead.z };
    return true;
}

void TooieSnowballIce_Follow(PlayState* play, const BtPlayerState* state) {
    Vec3f iceTop;

    sCooldownSeconds = fmaxf(sCooldownSeconds - Tooie_GetDeltaSeconds(), 0.0f);
    if (state->transformation != TRANSFORM_SNOWBALL || TooieTransform_IsTransforming() || sCooldownSeconds > 0.0f ||
        TooieGimmicks_IsWarmScene(play) || !FindOpenWaterAhead(play, state, &iceTop)) {
        return;
    }
    if (TooieFloe_Spawn(play, iceTop, TOOIE_FLOE_ICE) != NULL) {
        sFloeCount++;
        sCooldownSeconds = FREEZE_COOLDOWN_SECONDS;
    }
}

uint32_t TooieSnowballIce_CountFloes(void) {
    return sFloeCount;
}
