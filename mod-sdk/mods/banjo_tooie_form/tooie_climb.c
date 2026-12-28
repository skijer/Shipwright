#include "tooie_climb.h"

#include <math.h>

#include "tooie_walls.h"

// Where Banjo touches a ladder or vine wall, a line up its face from the floor at its foot to its top edge is the
// pole libbt's climb holds him to, facing the wall; the same pole is declared again until he leaves that wall,
// so Tooie's wait before taking a pole he just jumped off holds.
#define NO_SCENE (-1)
#define TOUCH_REACH 32.0f
#define TOUCH_DIRECTIONS 4
#define HANG_STANDOFF 16.0f
#define FLOOR_SEARCH_RISE 10.0f
#define MAX_CLIMB_DROP 600.0f
// Banjo's feet hang this far below the lowest hold; a floor within FLOOR_SNAP of that is the bottom instead.
#define HANG_BELOW_HOLD 30.0f
#define FLOOR_SNAP 30.0f
// Feet this far below a top edge with floor behind it leave Banjo's hands over the edge for Tooie's exit jump.
#define EXIT_BELOW_EDGE 30.0f
#define STOP_BELOW_EDGE 45.0f
#define MIN_CLIMB_HEIGHT 20.0f
#define SAME_WALL_DISTANCE 40.0f
// Feet this close above the bottom are standing at the foot of the wall: nothing to grab there yet.
#define MIN_GRAB_HEIGHT 6.0f
#define CLIMB_SOUND_SET 1

static const float kTouchHeights[] = { 15.0f, 40.0f, 65.0f };

typedef struct WallPole {
    BtClimbable climbable;
    Vec3f wallPoint;
    bool isValid;
} WallPole;

static int16_t sSceneId = NO_SCENE;
static WallPole sPole;

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static void ToTooieUnits(Vec3f position, float out[3]) {
    out[0] = position.x * TOOIE_BT_UNITS_PER_GAME_UNIT;
    out[1] = position.y * TOOIE_BT_UNITS_PER_GAME_UNIT;
    out[2] = position.z * TOOIE_BT_UNITS_PER_GAME_UNIT;
}

// Ahead, behind and to both sides: Banjo falling past vines he walked off faces away from them.
static bool FindTouchedWall(PlayState* play, const BtPlayerState* state, Vec3f* outHit, Vec3f* outNormal) {
    const Vec3f feet = ToGameUnits(state->position);

    for (int32_t height = 0; height < ARRAY_COUNT(kTouchHeights); height++) {
        const Vec3f from = { feet.x, feet.y + kTouchHeights[height], feet.z };

        for (int32_t direction = 0; direction < TOUCH_DIRECTIONS; direction++) {
            const float yaw = (state->facingYaw + direction * (360.0f / TOUCH_DIRECTIONS)) * TOOIE_RADIANS_PER_DEGREE;
            const Vec3f heading = { sinf(yaw), 0.0f, cosf(yaw) };

            if (TooieWalls_FindClimbable(play, from, TooieWalls_Offset(from, heading, TOUCH_REACH), outHit,
                                         outNormal)) {
                return true;
            }
        }
    }
    return false;
}

// Where the climb ends below: the floor, or the vines' lower end when they stop well above it.
static float FindClimbBottom(PlayState* play, Vec3f feet, Vec3f hit, Vec3f normal) {
    CollisionPoly* poly;
    const Vec3f hang = TooieWalls_Offset((Vec3f){ hit.x, feet.y, hit.z }, normal, HANG_STANDOFF);
    Vec3f probe = { hang.x, hang.y + FLOOR_SEARCH_RISE, hang.z };
    const float floorHeight = fmaxf(BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe), feet.y - MAX_CLIMB_DROP);
    const float lowestHang = TooieWalls_FindBottomEdge(play, hit, normal).y - HANG_BELOW_HOLD;

    return (lowestHang - floorHeight > FLOOR_SNAP) ? lowestHang : floorHeight;
}

static bool BuildPole(PlayState* play, Vec3f feet, Vec3f hit, Vec3f normal, WallPole* outPole) {
    const float bottom = FindClimbBottom(play, feet, hit, normal);
    const Vec3f topEdge = TooieWalls_FindTopEdge(play, hit, normal);
    Vec3f over;
    Vec3f ledge;
    const bool hasLedge = TooieWalls_FindLedgeTop(play, topEdge, normal, &over, &ledge);
    const float top = topEdge.y - (hasLedge ? EXIT_BELOW_EDGE : STOP_BELOW_EDGE);

    if (top - bottom < MIN_CLIMB_HEIGHT) {
        return false;
    }
    ToTooieUnits((Vec3f){ hit.x, bottom, hit.z }, outPole->climbable.bottom);
    outPole->climbable.topHeight = top * TOOIE_BT_UNITS_PER_GAME_UNIT;
    outPole->climbable.radius = HANG_STANDOFF * TOOIE_BT_UNITS_PER_GAME_UNIT;
    outPole->climbable.facingYaw = atan2f(normal.x, normal.z) / TOOIE_RADIANS_PER_DEGREE;
    outPole->climbable.isFacingFixed = true;
    outPole->climbable.canExitTop = hasLedge;
    outPole->climbable.soundSet = CLIMB_SOUND_SET;
    outPole->wallPoint = hit;
    outPole->isValid = true;
    return true;
}

// Runs after the player update, so the declaration waits for Banjo's next step, which takes it.
static void TouchClimbableWalls(void* actor) {
    PlayState* play = gPlayState;
    BtBanjo* banjo = bt_get_controlled_banjo();
    BtPlayerState state;
    Vec3f hit;
    Vec3f normal;

    if (play == NULL || banjo == NULL || bt_banjo_is_clambering(banjo)) {
        return;
    }
    if (sSceneId != play->sceneNum) {
        sSceneId = play->sceneNum;
        sPole.isValid = false;
    }
    if (bt_banjo_is_climbing(banjo) && sPole.isValid) {
        bt_banjo_touch_climbable(banjo, &sPole.climbable);
        return;
    }
    bt_banjo_get_state(banjo, &state);
    if (!FindTouchedWall(play, &state, &hit, &normal)) {
        return;
    }
    const bool isSameWall = sPole.isValid && Math_Vec3f_DistXYZ(&hit, &sPole.wallPoint) < SAME_WALL_DISTANCE;

    if (!isSameWall && !BuildPole(play, ToGameUnits(state.position), hit, normal, &sPole)) {
        return;
    }
    // Feet at the top have just left it: Tooie's top exit jumps from there, and taking the wall again would pull
    // Banjo back onto it, short of the ledge.
    const bool isOverTop = state.position[1] >= sPole.climbable.topHeight;
    const bool isOverFoot =
        state.position[1] - sPole.climbable.bottom[1] > MIN_GRAB_HEIGHT * TOOIE_BT_UNITS_PER_GAME_UNIT;

    if (isOverFoot && !isOverTop) {
        bt_banjo_touch_climbable(banjo, &sPole.climbable);
    }
}

void TooieClimb_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_PLAYER, TouchClimbableWalls);
}
