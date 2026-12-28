#include "tooie_claw_trail.h"

#include <math.h>
#include <stdlib.h>

#include "tooie_story_items.h"

#define CHEST_HEIGHT 30.0f
// Fine enough to find a target edge-on at the hook's full reach.
#define YAW_STEP 2
#define MAX_YAW 30
#define PITCH_STEP 2
#define MAX_PITCH 84
#define MIN_PITCH (-20)
// Straight ahead wins over high up, and near over far.
#define PITCH_WEIGHT 0.3f
#define DISTANCE_WEIGHT 0.02f
// Banjo's feet stop this far short of the target and below it, as Link hangs from the hook.
#define TARGET_CLEARANCE 25.0f
#define HANG_HEIGHT 30.0f
#define SCARECROW_HEIGHT 50.0f
#define BINARY_ANGLE_PER_DEGREE (0x10000 / 360.0f)
#define START_OFFSET 6.0f
#define LANDING_LIFT 1.0f
#define RUN_POINTS 6
#define TRAIL_POINTS (RUN_POINTS + 1)
#define START_PATIENCE 40
// Link's hook flies 13 frames, the longshot 26, at 30 units a frame (z_arms_hook.c).
#define HOOKSHOT_REACH 410.0f
#define LONGSHOT_REACH 800.0f
// The boots on a trail (bashoessuck's state).
#define BS_CLAMBER 0x17C

typedef struct Trail {
    float points[TRAIL_POINTS][3];
    float yawDegrees;
    int32_t startFrames;
    bool hasStarted;
    bool isRunning;
} Trail;

static const SOHModApi* sApi;
static Trail sTrail;

static Vec3f PointAlong(Vec3f origin, Vec3f direction, float distance) {
    return (Vec3f){ origin.x + direction.x * distance, origin.y + direction.y * distance,
                    origin.z + direction.z * distance };
}

static bool FindHookshotSurface(PlayState* play, Vec3f chest, Vec3f direction, float reach, Vec3f* outHit) {
    Vec3f from = chest;
    Vec3f to = PointAlong(chest, direction, reach);
    CollisionPoly* poly = NULL;
    int32_t bgId = BGCHECK_SCENE;

    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, outHit, &poly, true, true, true, true, &bgId) &&
           poly != NULL && SurfaceType_IsHookshotSurface(&play->colCtx, poly, bgId);
}

static bool FindTarget(PlayState* play, Vec3f chest, float facingYaw, float reach, Vec3f* outHit, Vec3f* outDirection) {
    float best = INFINITY;

    for (int32_t pitch = MIN_PITCH; pitch <= MAX_PITCH; pitch += PITCH_STEP) {
        for (int32_t turn = -MAX_YAW; turn <= MAX_YAW; turn += YAW_STEP) {
            const float yaw = (facingYaw + turn) * TOOIE_RADIANS_PER_DEGREE;
            const float rise = pitch * TOOIE_RADIANS_PER_DEGREE;
            const Vec3f direction = { sinf(yaw) * cosf(rise), sinf(rise), cosf(yaw) * cosf(rise) };
            Vec3f hit;

            if (!FindHookshotSurface(play, chest, direction, reach, &hit)) {
                continue;
            }

            const float rating =
                abs(turn) + abs(pitch) * PITCH_WEIGHT + Math_Vec3f_DistXYZ(&chest, &hit) * DISTANCE_WEIGHT;
            if (rating < best) {
                best = rating;
                *outHit = hit;
                *outDirection = direction;
            }
        }
    }
    return best < INFINITY;
}

static bool IsScarecrow(const Actor* actor) {
    return (actor->id == ACTOR_EN_KAKASI || actor->id == ACTOR_EN_KAKASI2 || actor->id == ACTOR_EN_KAKASI3) &&
           actor->draw != NULL && actor->shape.yOffset == 0.0f && (actor->flags & ACTOR_FLAG_HOOKSHOT_PULLS_PLAYER);
}

static bool IsInSight(PlayState* play, Vec3f from, Vec3f to) {
    CollisionPoly* poly = NULL;
    int32_t bgId = BGCHECK_SCENE;
    Vec3f hit;

    return !BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId);
}

// The trail ends short of its hit: set beyond the scarecrow, Banjo lands where it stands, over its ledge.
static bool AimAtScarecrow(PlayState* play, Vec3f chest, const Actor* scarecrow, Vec3f* outHit, Vec3f* outDirection) {
    const Vec3f target = { scarecrow->world.pos.x, scarecrow->world.pos.y + SCARECROW_HEIGHT, scarecrow->world.pos.z };
    const Vec3f toTarget = { target.x - chest.x, target.y - chest.y, target.z - chest.z };
    const float distance = Math_Vec3f_DistXYZ(&chest, &target);

    if (distance <= TARGET_CLEARANCE || !IsInSight(play, chest, target)) {
        return false;
    }
    *outDirection = (Vec3f){ toTarget.x / distance, toTarget.y / distance, toTarget.z / distance };
    *outHit = PointAlong(target, *outDirection, TARGET_CLEARANCE);
    return true;
}

static bool FindScarecrow(PlayState* play, Vec3f chest, float facingYaw, float reach, Vec3f* outHit,
                          Vec3f* outDirection) {
    for (int32_t category = 0; category < ACTORCAT_MAX; category++) {
        for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            if (!IsScarecrow(actor) || Math_Vec3f_DistXYZ(&chest, &actor->world.pos) > reach) {
                continue;
            }

            const s16 yaw = Math_Vec3f_Yaw(&chest, &actor->world.pos);
            const s16 turn = yaw - (s16)(int32_t)(facingYaw * BINARY_ANGLE_PER_DEGREE);
            if (ABS(turn) <= MAX_YAW * BINARY_ANGLE_PER_DEGREE &&
                AimAtScarecrow(play, chest, actor, outHit, outDirection)) {
                return true;
            }
        }
    }
    return false;
}

static void SetPoint(int32_t index, Vec3f point) {
    Tooie_ToTooieUnits(point, sTrail.points[index]);
}

static void LayTrail(PlayState* play, Vec3f feet, Vec3f hit, Vec3f direction) {
    Vec3f end = PointAlong(hit, direction, -TARGET_CLEARANCE);
    CollisionPoly* floor = NULL;
    int32_t bgId;
    Vec3f above = end;
    const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &above);

    if (floor == NULL) {
        return;
    }
    end.y = fmaxf(end.y - HANG_HEIGHT, floorY + LANDING_LIFT);

    const Vec3f start = PointAlong(feet, (Vec3f){ direction.x, 0.0f, direction.z }, START_OFFSET);
    for (int32_t index = 0; index < RUN_POINTS; index++) {
        const float share = index / (float)(RUN_POINTS - 1);

        SetPoint(index, (Vec3f){ start.x + (end.x - start.x) * share, start.y + (end.y - start.y) * share,
                                 start.z + (end.z - start.z) * share });
    }
    SetPoint(RUN_POINTS, (Vec3f){ end.x, floorY + LANDING_LIFT, end.z });
    sTrail.yawDegrees = atan2f(direction.x, direction.z) / TOOIE_RADIANS_PER_DEGREE;
    sTrail.startFrames = 0;
    sTrail.hasStarted = false;
    sTrail.isRunning = true;
}

static float GetReach(void) {
    return (INV_CONTENT(ITEM_HOOKSHOT) == ITEM_LONGSHOT) ? LONGSHOT_REACH : HOOKSHOT_REACH;
}

void TooieClawTrail_Start(PlayState* play, const BtPlayerState* state) {
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const Vec3f chest = { feet.x, feet.y + CHEST_HEIGHT, feet.z };
    const float reach = GetReach();
    Vec3f hit;
    Vec3f direction;

    if (!TooieStoryItems_AreShown()) {
        return;
    }
    if (FindScarecrow(play, chest, state->facingYaw, reach, &hit, &direction) ||
        FindTarget(play, chest, state->facingYaw, reach, &hit, &direction)) {
        LayTrail(play, feet, hit, direction);
    }
}

static void EndTrail(void) {
    if (sTrail.isRunning) {
        bt_clear_clamber_paths();
        sTrail.isRunning = false;
    }
}

void TooieClawTrail_ShapeInput(const BtPlayerState* state, BtInput* input) {
    const bool isClambering = state->stateId == BS_CLAMBER;

    if (!sTrail.isRunning) {
        return;
    }
    if ((sTrail.hasStarted && !isClambering) || (!sTrail.hasStarted && sTrail.startFrames++ > START_PATIENCE)) {
        EndTrail();
        return;
    }
    sTrail.hasStarted = isClambering;
    if (!isClambering) {
        bt_clear_clamber_paths();
        bt_add_clamber_path((const float(*)[3])sTrail.points, TRAIL_POINTS);
    }
    input->buttonsHeld = 0;
    input->stickX = 0.0f;
    input->stickY = 1.0f;
    input->cameraYaw = sTrail.yawDegrees + 180.0f;
}

static void EndInScene(int16_t sceneNum) {
    EndTrail();
}

// The game took Link (a cutscene, a textbox) or the story ended: nobody is left walking up.
static void EndInterruptedTrail(void) {
    if (sApi->IsFormSuspended() || !TooieStoryItems_AreShown()) {
        EndTrail();
    }
}

void TooieClawTrail_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnSceneInit, EndInScene);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, EndInterruptedTrail);
}
