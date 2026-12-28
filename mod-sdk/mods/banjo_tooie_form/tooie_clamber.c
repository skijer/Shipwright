#include "tooie_clamber.h"

#include <float.h>
#include <math.h>

#include "tooie_input.h"
#include "tooie_walls.h"

// OoT has no Banjo-Tooie footprint trails: the walls in front of Banjo stand in for them, each turned into a libbt
// clamber path from the floor at its foot straight up to its top edge.
#define NO_SCENE (-1)
#define PROBE_REACH 30.0f
#define PROBE_HEIGHT 10.0f
// Between the wall and where it stops Banjo (10 units out): libbt walks him from where he stands to the trail's start,
// and a start right under his feet leaves that walk no heading, so the trail lets go of him at once.
#define PATH_START_OFFSET 4.0f
#define WALL_STANDOFF 5.0f
#define CLIMB_STEP 15.0f
#define MAX_CLIMB_HEIGHT 600.0f
#define TOP_EDGE_RISE 4.0f
#define MIN_CLIMB_POINTS 3
#define SAME_START_DISTANCE 8.0f
#define LEAVE_DISTANCE 60.0f
// A plain wall climbs on only while it keeps facing about the same way and stays under Banjo's hands.
#define SAME_FACE_MIN_DOT 0.7f
#define SAME_FACE_MAX_STEP 20.0f
// Banjo's body fits a wall this far from its side edges; closer, his soles would hang past a narrow ladder's side.
#define EDGE_MARGIN 10.0f
#define EDGE_SEARCH_REACH (2.0f * EDGE_MARGIN)
#define EDGE_SEARCH_STEP 2.0f
#define MIN_PUSH 10.0f
// A wall with no safe ledge is climbed too when it is this high; Banjo stops short of its end and hangs there.
#define DEAD_END_MIN_RISE 60.0f
// He climbs 14 units a frame: the stick eases off over the last stretch so he never runs past the stop.
#define DEAD_END_STOP 25.0f
#define DEAD_END_SLOWDOWN 70.0f
// Running along a wall is not walking into it.
#define MIN_HEADING_INTO_WALL 0.5f
#define DOOR_REACH 60.0f
// Tooie walks him so close to the wall that a jump off it, stick still held, could end up on its far side.
#define LET_GO_CLEARANCE 12.0f
// The booted walk's states (Talon Trot's too, then Kazooie's alone), the only ones that start or follow a trail.
#define BS_BOOTS_IDLE 0x15
#define BS_BOOTS_WALK 0x16
#define BS_CLAMBER_IDLE 0x17B
#define BS_CLAMBER 0x17C
#define BS_KAZOOIE_IDLE 0xBB
#define BS_KAZOOIE_WALK 0xC7
#define BS_KAZOOIE_CLAMBER_IDLE 0x187
#define BS_KAZOOIE_CLAMBER 0x188

typedef struct ClimbPath {
    float points[BT_CLAMBER_PATH_MAX_POINTS][3];
    uint32_t pointCount;
    bool isDeadEnd;
} ClimbPath;

typedef bool (*WallFinder)(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, Vec3f* outNormal);

typedef struct ClimbSurface {
    WallFinder find;
    bool isLadder;
} ClimbSurface;

static const ClimbSurface kLadder = { TooieWalls_FindClimbable, true };
static const ClimbSurface kPlainWall = { TooieWalls_FindClamberable, false };

static int16_t sSceneId = NO_SCENE;
static bool sHasPath;
static Vec3f sPathStart;
// Banjo-Tooie heading (degrees) into the wall the declared trail climbs.
static float sTrailYaw;
// Feet this high on a trail that leads nowhere go no further up.
static float sStopHeight = FLT_MAX;
static bool sWasClambering;
static Vec3f sLastHold;
static uint32_t sPathsDeclared;

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static void AddPoint(ClimbPath* path, Vec3f point) {
    if (path->pointCount == BT_CLAMBER_PATH_MAX_POINTS) {
        return;
    }
    path->points[path->pointCount][0] = point.x * TOOIE_BT_UNITS_PER_GAME_UNIT;
    path->points[path->pointCount][1] = point.y * TOOIE_BT_UNITS_PER_GAME_UNIT;
    path->points[path->pointCount][2] = point.z * TOOIE_BT_UNITS_PER_GAME_UNIT;
    path->pointCount++;
}

static bool IsSameFace(const ClimbSurface* surface, Vec3f previous, Vec3f hit, Vec3f normal, Vec3f hitNormal) {
    const float dx = hit.x - previous.x;
    const float dz = hit.z - previous.z;

    return surface->isLadder || (normal.x * hitNormal.x + normal.z * hitNormal.z >= SAME_FACE_MIN_DOT &&
                                 sqrtf(dx * dx + dz * dz) <= SAME_FACE_MAX_STEP);
}

static bool AddLedge(PlayState* play, const ClimbSurface* surface, Vec3f topEdge, Vec3f normal, ClimbPath* path) {
    Vec3f over;
    Vec3f ledge;
    const bool hasLedge = surface->isLadder ? TooieWalls_FindLedgeTop(play, topEdge, normal, &over, &ledge)
                                            : TooieWalls_FindSafeLedgeTop(play, topEdge, normal, &over, &ledge);

    if (hasLedge) {
        AddPoint(path, over);
        AddPoint(path, ledge);
    }
    return hasLedge || surface->isLadder;
}

// How far the surface runs on sideways from a hit, up to EDGE_SEARCH_REACH.
static float MeasureRoomBeside(PlayState* play, const ClimbSurface* surface, Vec3f hit, Vec3f normal, float side) {
    const Vec3f sideways = { normal.z * side, 0.0f, -normal.x * side };
    float room = 0.0f;

    for (float distance = EDGE_SEARCH_STEP; distance <= EDGE_SEARCH_REACH; distance += EDGE_SEARCH_STEP) {
        const Vec3f beside = TooieWalls_Offset(hit, sideways, distance);
        Vec3f besideHit;
        Vec3f besideNormal;

        if (!surface->find(play, TooieWalls_Offset(beside, normal, PROBE_REACH),
                           TooieWalls_Offset(beside, normal, -PROBE_REACH), &besideHit, &besideNormal) ||
            !IsSameFace(surface, beside, besideHit, normal, besideNormal)) {
            break;
        }
        room = distance;
    }
    return room;
}

// The trail keeps EDGE_MARGIN from the wall's sides, or runs up the middle of a narrower one.
static Vec3f MoveOffSides(PlayState* play, const ClimbSurface* surface, Vec3f hit, Vec3f normal) {
    const float right = MeasureRoomBeside(play, surface, hit, normal, 1.0f);
    const float left = MeasureRoomBeside(play, surface, hit, normal, -1.0f);
    const float middle = (right - left) * 0.5f;
    const float shift =
        (right < left) ? fmaxf(middle, MIN(right - EDGE_MARGIN, 0.0f)) : fminf(middle, MAX(EDGE_MARGIN - left, 0.0f));

    return TooieWalls_Offset(hit, (Vec3f){ normal.z, 0.0f, -normal.x }, shift);
}

// The top edge and the ledge behind it; a high enough wall without one ends where Banjo last had a hold, short of the
// edge, or libbt would look for a floor of its own up there.
static bool FinishClimbPath(PlayState* play, const ClimbSurface* surface, Vec3f feet, Vec3f lastOnWall, Vec3f normal,
                            ClimbPath* path) {
    const uint32_t climbPoints = path->pointCount;
    Vec3f topEdge = lastOnWall;

    topEdge.y += TOP_EDGE_RISE;
    AddPoint(path, TooieWalls_Offset(topEdge, normal, WALL_STANDOFF));
    if (AddLedge(play, surface, topEdge, normal, path)) {
        return true;
    }
    path->pointCount = climbPoints - 1;
    path->isDeadEnd = true;
    return lastOnWall.y - feet.y >= DEAD_END_MIN_RISE;
}

// Walks up the wall a step at a time while it stays climbable, to its top edge and on onto the ledge behind it,
// as Tooie's trails run on onto the floor past the edge.
static bool BuildClimbPath(PlayState* play, const ClimbSurface* surface, Vec3f feet, Vec3f wallHit, Vec3f normal,
                           ClimbPath* outPath) {
    Vec3f lastOnWall = wallHit;

    outPath->pointCount = 0;
    outPath->isDeadEnd = false;
    AddPoint(outPath, TooieWalls_Offset((Vec3f){ wallHit.x, feet.y, wallHit.z }, normal, PATH_START_OFFSET));
    for (float height = PROBE_HEIGHT; height <= MAX_CLIMB_HEIGHT; height += CLIMB_STEP) {
        const Vec3f level = { lastOnWall.x, feet.y + height, lastOnWall.z };
        Vec3f hit;
        Vec3f hitNormal;

        if (!surface->find(play, TooieWalls_Offset(level, normal, PROBE_REACH),
                           TooieWalls_Offset(level, normal, -PROBE_REACH), &hit, &hitNormal) ||
            !IsSameFace(surface, lastOnWall, hit, normal, hitNormal)) {
            break;
        }
        lastOnWall = hit;
        AddPoint(outPath, TooieWalls_Offset(hit, normal, WALL_STANDOFF));
    }
    return outPath->pointCount >= MIN_CLIMB_POINTS && FinishClimbPath(play, surface, feet, lastOnWall, normal, outPath);
}

static void ForgetPath(void) {
    if (sHasPath) {
        bt_clear_clamber_paths();
    }
    sHasPath = false;
}

static void DeclarePath(const ClimbPath* path, Vec3f start, Vec3f normal) {
    if (sHasPath && Math_Vec3f_DistXYZ(&start, &sPathStart) < SAME_START_DISTANCE) {
        return;
    }
    sTrailYaw = atan2f(-normal.x, -normal.z) / TOOIE_RADIANS_PER_DEGREE;
    bt_clear_clamber_paths();
    sHasPath = bt_add_clamber_path((const float(*)[3])path->points, path->pointCount) >= 0;
    sPathStart = start;
    sStopHeight = path->isDeadEnd ? ToGameUnits(path->points[path->pointCount - 1]).y - DEAD_END_STOP : FLT_MAX;
    sPathsDeclared += sHasPath ? 1 : 0;
}

static const ClimbSurface* FindSurfaceAhead(PlayState* play, Vec3f from, Vec3f forward, bool isWearingClambers,
                                            Vec3f* outHit, Vec3f* outNormal) {
    const Vec3f to = TooieWalls_Offset(from, forward, PROBE_REACH);

    if (kLadder.find(play, from, to, outHit, outNormal)) {
        return &kLadder;
    }
    if (!isWearingClambers || !kPlainWall.find(play, from, to, outHit, outNormal)) {
        return NULL;
    }

    const float headingIntoWall = -(forward.x * outNormal->x + forward.z * outNormal->z);

    return (headingIntoWall >= MIN_HEADING_INTO_WALL) ? &kPlainWall : NULL;
}

static void FindWallAhead(PlayState* play, const BtPlayerState* state, bool isWearingClambers) {
    Vec3f feet = ToGameUnits(state->position);
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f forward = { sinf(yaw), 0.0f, cosf(yaw) };
    const Vec3f from = { feet.x, feet.y + PROBE_HEIGHT, feet.z };
    Vec3f hit;
    Vec3f normal;
    ClimbPath path;

    const ClimbSurface* surface = FindSurfaceAhead(play, from, forward, isWearingClambers, &hit, &normal);

    if (surface != NULL) {
        hit = MoveOffSides(play, surface, hit, normal);
    }
    if (surface == NULL || !BuildClimbPath(play, surface, feet, hit, normal, &path)) {
        if (sHasPath && Math_Vec3f_DistXYZ(&feet, &sPathStart) > LEAVE_DISTANCE) {
            ForgetPath();
        }
        return;
    }
    DeclarePath(&path, ToGameUnits(path.points[0]), normal);
}

static bool IsStickPushed(void) {
    const Input* controller = TooieInput_Read();

    return hypotf(controller->rel.stick_x, controller->rel.stick_y) > MIN_PUSH;
}

// The wall around a door stays the door's: walked into, it opens.
static bool IsAtDoor(const PlayState* play) {
    for (const Actor* door = play->actorCtx.actorLists[ACTORCAT_DOOR].head; door != NULL; door = door->next) {
        if (door->xzDistToPlayer < DOOR_REACH && fabsf(door->yDistToPlayer) < DOOR_REACH) {
            return true;
        }
    }
    return false;
}

static void KeepOffWall(BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);

    const Vec3f feet = ToGameUnits(state.position);
    const float yaw = sTrailYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f outward = { -sinf(yaw), 0.0f, -cosf(yaw) };
    const float distanceOut = (feet.x - sLastHold.x) * outward.x + (feet.z - sLastHold.z) * outward.z;

    if (state.isGrounded || distanceOut >= LET_GO_CLEARANCE) {
        return;
    }

    const Vec3f clear = TooieWalls_Offset(feet, outward, LET_GO_CLEARANCE - distanceOut);
    float position[3];

    Tooie_ToTooieUnits(clear, position);
    bt_banjo_set_position(banjo, position);
}

// Tells whether he still climbs, and sees him clear of the wall on the step he lets go.
static bool FollowClamber(BtBanjo* banjo) {
    const bool isClambering = bt_banjo_is_clambering(banjo);

    if (isClambering) {
        BtPlayerState state;

        bt_banjo_get_state(banjo, &state);
        sLastHold = ToGameUnits(state.position);
    } else if (sWasClambering) {
        KeepOffWall(banjo);
    }
    sWasClambering = isClambering;
    return isClambering;
}

static void UpdateClimbPaths(void* actor) {
    PlayState* play = gPlayState;
    BtBanjo* banjo = bt_get_controlled_banjo();
    BtPlayerState state;

    if (play == NULL || banjo == NULL) {
        return;
    }
    if (sSceneId != play->sceneNum) {
        sSceneId = play->sceneNum;
        sWasClambering = false;
        ForgetPath();
    }
    if (FollowClamber(banjo)) {
        return;
    }
    // A run that ends against a wall must not stick to it: the boots take one Banjo is walked into.
    if (!IsStickPushed() || IsAtDoor(play)) {
        ForgetPath();
        return;
    }
    BtPickup footwear;
    const bool isWearingClambers = bt_banjo_get_footwear(banjo, &footwear) && footwear == BT_PICKUP_CLAW_CLAMBER_BOOTS;

    bt_banjo_get_state(banjo, &state);
    FindWallAhead(play, &state, isWearingClambers);
}

static bool IsOnTrailFeet(const BtPlayerState* state) {
    switch (state->stateId) {
        case BS_BOOTS_IDLE:
        case BS_BOOTS_WALK:
        case BS_CLAMBER_IDLE:
        case BS_CLAMBER:
        case BS_KAZOOIE_IDLE:
        case BS_KAZOOIE_WALK:
        case BS_KAZOOIE_CLAMBER_IDLE:
        case BS_KAZOOIE_CLAMBER:
            return true;
        default:
            return false;
    }
}

// Tooie reads a trail's direction from the raw stick, up along it and down back, for a camera that faces the wall;
// OoT's may face Banjo from the wall. The view turns to face the trail and the stick turns the other way, so the
// stick still walks where it points.
void TooieClamber_FaceTrail(BtInput* input) {
    const BtBanjo* banjo = bt_get_controlled_banjo();
    BtPlayerState state;

    if (!sHasPath || banjo == NULL) {
        return;
    }
    bt_banjo_get_state(banjo, &state);
    if (!IsOnTrailFeet(&state)) {
        return;
    }

    const float viewYaw = sTrailYaw + 180.0f;
    const float turn = (input->cameraYaw - viewYaw) * TOOIE_RADIANS_PER_DEGREE;
    const float stickX = input->stickX;
    const float stickY = input->stickY;

    input->stickX = stickX * cosf(turn) - stickY * sinf(turn);
    input->stickY = stickY * cosf(turn) + stickX * sinf(turn);
    input->cameraYaw = viewYaw;
    if (TooieClamber_IsClimbing() && input->stickY > 0.0f) {
        const float climbLeft = sStopHeight - ToGameUnits(state.position).y;
        const float ease = CLAMP(climbLeft / DEAD_END_SLOWDOWN, 0.0f, 1.0f);

        input->stickX *= ease;
        input->stickY *= ease;
    }
}

uint32_t TooieClamber_CountPathsDeclared(void) {
    return sPathsDeclared;
}

bool TooieClamber_IsClimbing(void) {
    const BtBanjo* banjo = bt_get_controlled_banjo();

    return banjo != NULL && bt_banjo_is_clambering(banjo);
}

float TooieClamber_FindLinkYaw(const BtPlayerState* state) {
    return (sHasPath && TooieClamber_IsClimbing()) ? sTrailYaw : state->facingYaw;
}

void TooieClamber_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_PLAYER, UpdateClimbPaths);
}
