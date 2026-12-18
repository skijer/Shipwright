// TP's wolf ledges, steps and slopes (setFrontWallType, procWolfHang*, procWolfStepMove, procWolfSlide*,
// procWolfWaitSlip).
#include "wolf_internal.h"

// daAlinkHIO_wlWallHang_c0.
static const TpAnm kPreGrabJumpAnm = { 13, 1.2f, 8, 2, 14 };

static const TpAnm kClimbAnm = { 39, 1.1f, 0, 3, 31 };

static const TpAnm kFallGrabAnm = { 39, 1.0f, 0, 5, 40 };

static const TpAnm kWallGrabAnm = { 5, 1.0f, 0, 3, 6 };

static const TpAnm kLedgeClimbAnm = { 6, 1.0f, 0, 3, 7 };

static const TpAnm kLedgeLandAnm = { 16, 1.0f, 0, 3, 10 };

// daAlinkHIO_wlSlide_c0.
static const TpAnm kFrontSlideAnm = { 20, 1.25f, 0, 3, 25 };

static const TpAnm kBackSlideAnm = { 7, 1.0f, 0, 3, 8 };

static const TpAnm kSlideLandAnm = { 14, 1.0f, 0, 3, 15 };

static const TpAnm kSlipDownRecoveryAnm = { 29, 1.0f, 0, 3, 27 };

// daAlinkHIO_wlAutoJump_c0's landing, as procWolfLandInit plays it.
static const TpAnm kLandAnm = { 24, 1.0f, 1, 2, 2 };

#define PRE_GRAB_END_FRAME 12.0f

#define PRE_GRAB_VOICE_FRAME 9.0f

#define CLIMB_ROOT_FRAME 23.0f

#define CLIMB_VOICE_FRAME 25.0f

#define CLIMB_FROM_GRAB_FRAME 17.0f

#define CLIMB_FROM_GRAB_INTERP 2.0f

#define HANG_DANGLE_FRAME 22.0f

#define HANG_SHOCK_FRAME 6.0f

#define STEP_VOICE_FRAME 3.0f

#define SLIDE_W_VOICE_FRAME 1.0f

#define SMALL_JUMP_HEIGHT 100.0f

#define WALL_GRAB_HEIGHT 200.0f

#define CLIMB_HEIGHT 250.0f

#define HANG_LIMIT_HEIGHT 100.0f

#define HANGING_FOOT_HEIGHT 100.0f

#define HANGING_FALL_INTERP 10.0f

#define HANG_FOOT_POS_HEIGHT 200.0f

#define SMALL_JUMP_INPUT_TIME 2.0f

#define GRAB_INPUT_TIME 3.0f

#define WOLF_HEIGHT 115.0f

#define WALL_PROBE_RADIUS 90.0f

#define AUTO_UP_HEIGHT (AUTO_WALK_HEIGHT + 0.01f)

#define WALL_FACING_LIMIT 0x1000

#define CLIMBABLE_FACING_LIMIT 0x2000

#define VERTICAL_WALL_NORMAL_Y 0.05f

#define WALKABLE_NORMAL_Y 0.5f

#define CATCH_REACH 120.0f

#define EDGE_INSET 1.5f

#define EDGE_INSET_FAR 7.5f

#define EDGE_TOP_CLEARANCE 36.5f

#define HANG_SIDE_PROBE 35.0f

#define HANG_DROP_BACK 50.0f

#define HANG_WALL_BELOW_DEPTH 120.0f

#define FALL_OFF_PUSH 50.0f

#define FALL_OFF_BACK 75.0f

#define STEP_PULL_BACK 10.0f

#define STEP_LAND_FORWARD 2.0f

#define SWIM_START_HEIGHT 90.0f

#define SWIM_CLIMB_BELOW_SURFACE (-37.5f)

#define FALL_GRAB_DELAY 7.0f

#define HANG_ROOT_X 0.33864477f

#define HANG_ROOT_Z (-29.525135f)

#define SLIDE_ANGLE_DEGREES 50.0f

#define CLIMB_ANGLE_DEGREES 35.0f

#define SLIDE_MAX_SPEED 35.0f

#define SLIDE_ACCELERATION 3.0f

#define SLIDE_BRAKE 8.0f

#define SLIDE_BRAKE_TICKS 8.0f

#define SLIDE_BRAKE_SPEED 5.0f

#define SLIDE_HEAD_FIRST_ANGLE 0x3800

#define SLIDE_LAND_DECELERATION 4.0f

#define SLIP_DOWN_ACCELERATION 0.7f

#define SLIP_DOWN_MAX_SPEED 30.0f

#define SLIP_DOWN_ROT_MAX 512

#define SLIP_DOWN_ROT_MIN 64

#define SLOPE_ANM_SPEED 2.6f

#define SLOPE_MAX_SPEED 18.0f

#define SLOPE_ANM_SPEED_WEAK 2.1f

#define SLOPE_MAX_SPEED_WEAK 10.0f

#define SLOPE_VOICE_FRAME_A 1.0f

#define SLOPE_VOICE_FRAME_B 18.0f

typedef enum {
    ROOT_CLEAR_X = 1 << 0,
    ROOT_CLEAR_Z = 1 << 2,
} RootClear;

typedef enum {
    FRONT_WALL_NONE = 0,
    FRONT_WALL_STEP = 6,
    FRONT_WALL_GRAB = 7,
    FRONT_WALL_CLIMB = 8,
    FRONT_WALL_AIR_GRAB = 10,
} FrontWall;

typedef enum {
    FALL_GRAB_NEVER,
    FALL_GRAB_AFTER_DELAY,
    FALL_GRAB_ANY_TIME,
} FallGrab;

typedef enum {
    LANM_VJMP_START,
    LANM_BUMP_START,
    LANM_BUMP_END,
    LANM_VJMP_CLIMB,
    LANM_VJMP_CLIMB_HANG,
    LANM_HANG,
    LANM_WALK_SLOPE,
    LANM_SLIDE_BACKWARD,
    LANM_SLIDE_BACKWARD_END,
    LANM_SLIDE_FORWARD_START,
    LANM_SLIDE_W,
    LANM_COUNT,
} LedgeAnim;

typedef struct {
    Vec3f normal;
    f32 dist;
    CollisionPoly* poly;
    s32 bgId;
} LedgePlane;

static const char* const kLedgeAnimNames[LANM_COUNT] = {
    "wl_vjmpst",     "wl_bumpst", "wl_bumped",   "wl_vjmpcl",   "wl_vjmpch", "wl_hang",
    "wl_walkslopew", "wl_slideb", "wl_slidebed", "wl_slidefst", "wl_slidew",
};

static const f32 kWallCircleHeights[3] = { AUTO_UP_HEIGHT, 0.5f * (WOLF_HEIGHT + AUTO_UP_HEIGHT), WOLF_HEIGHT };

static WolfAnim sAnims[LANM_COUNT];
static bool sAreAnimsFound;

static FrontWall sFrontWall;
static Vec3f sEdge;
static Vec3f sWallNormal;
static s16 sWallYaw;
static f32 sWallInputTicks;

static FrontWall sHangType;
static s16 sHangTargetYaw;
static bool sIsClimbing;
static bool sIsHangHeld;
static bool sHasWallBelow;
static bool sIsClimbLatched;
static bool sJustClimbed;
static f32 sRootWorldY;
static bool sChainsToSlide;
static bool sFacesUphill;
static f32 sStepSpeed;
static bool sIsStepLanding;
static f32 sSlideBrakeTicks = SLIDE_BRAKE_TICKS;

static u32 sRootClear;
static WolfAnim sRootAnim;
static f32 sRootBaseX;
static f32 sRootBaseZ;

static WolfProc sLastProc = PROC_WOLF_GAME_DRIVEN;
static WolfProc sProcBeforeStep = PROC_WOLF_GAME_DRIVEN;
static WolfInput sStepInput;
static FallGrab sFallGrab;
static f32 sFallGrabDelay;

static f32 sMorphWeightBefore;
static f32 sMorphStepBefore;
static bool sIsSlopeBlend;
static WolfAnim sSlopeAnimA;
static WolfAnim sSlopeAnimB;
static f32 sSlopeLastFrame;

static void UpdateHangReady(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateHangWallCatch(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateHangFallStart(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateStepMove(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateWaitSlip(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlopeStart(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlideReady(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlide(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlideLand(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kHangReady = { "wolf_hang_ready", UpdateHangReady, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kHangWallCatch = { "wolf_hang_wall_catch", UpdateHangWallCatch, 0 };

static const WolfModuleProc kHangFallStart = { "wolf_hang_fall_start", UpdateHangFallStart, 0 };

static const WolfModuleProc kStepMove = { "wolf_step_move", UpdateStepMove, 0 };

static const WolfModuleProc kWaitSlip = { "wolf_wait_slip", UpdateWaitSlip, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kSlopeStart = { "wolf_slope_start", UpdateSlopeStart, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kSlideReady = { "wolf_slide_ready", UpdateSlideReady, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kSlide = { "wolf_slide", UpdateSlide, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kSlideLand = { "wolf_slide_land", UpdateSlideLand, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc* const kLedgeProcs[] = {
    &kHangReady,  &kHangWallCatch, &kHangFallStart, &kStepMove,  &kWaitSlip,
    &kSlopeStart, &kSlideReady,    &kSlide,         &kSlideLand,
};

static bool FindLedgeAnims(void) {
    if (sAreAnimsFound) {
        return true;
    }
    bool isComplete = true;
    for (s32 i = 0; i < LANM_COUNT; i++) {
        sAnims[i] = FindWolfAnim(kLedgeAnimNames[i]);
        isComplete = isComplete && sAnims[i] != WANM_NONE;
    }
    sAreAnimsFound = isComplete;
    return sAreAnimsFound;
}

static bool IsLedgeProc(void) {
    for (u32 i = 0; i < ARRAY_COUNT(kLedgeProcs); i++) {
        if (IsModuleProc(kLedgeProcs[i])) {
            return true;
        }
    }
    return false;
}

static s16 DegreesToAngle(f32 degrees) {
    return (s16)(degrees * 0x8000 / 180.0f);
}

// TP's cM_atan2s(sinPart, cosPart).
static s16 Atan2s(f32 sinPart, f32 cosPart) {
    return (s16)(s32)(atan2f(sinPart, cosPart) * (32768.0f / M_PI));
}

static s16 GetNormalYaw(const Vec3f* normal) {
    return Atan2s(normal->x, normal->z);
}

static Vec3f GetYawDirection(s16 yaw) {
    Vec3f direction = { Math_SinS(yaw), 0.0f, Math_CosS(yaw) };
    return direction;
}

static Vec3f StepXZ(const Vec3f* from, s16 yaw, f32 tpDistance) {
    Vec3f to = *from;
    to.x += Math_SinS(yaw) * TpLength(tpDistance);
    to.z += Math_CosS(yaw) * TpLength(tpDistance);
    return to;
}

static Vec3f OffsetAlongNormal(const Vec3f* from, const Vec3f* normal, f32 tpDistance) {
    Vec3f to = *from;
    to.x += normal->x * TpLength(tpDistance);
    to.z += normal->z * TpLength(tpDistance);
    return to;
}

// A teleport also moves prevPos, or the next wall sweep would push the wolf back off the ledge it was set on.
static void PlaceBody(Actor* actor, const Vec3f* pos) {
    actor->world.pos = *pos;
    actor->prevPos = *pos;
}

static void ReadPlane(CollisionPoly* poly, s32 bgId, LedgePlane* plane) {
    plane->normal.x = COLPOLY_GET_NORMAL(poly->normal.x);
    plane->normal.y = COLPOLY_GET_NORMAL(poly->normal.y);
    plane->normal.z = COLPOLY_GET_NORMAL(poly->normal.z);
    plane->dist = poly->dist;
    plane->poly = poly;
    plane->bgId = bgId;
}

// TP's commonLineCheck.
static bool TestLine(PlayState* play, const Vec3f* from, const Vec3f* to, Vec3f* hit, LedgePlane* plane) {
    Vec3f start = *from;
    Vec3f end = *to;
    Vec3f result;
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    if (!BgCheck_EntityLineTest1(&play->colCtx, &start, &end, &result, &poly, true, true, true, true, &bgId) ||
        poly == NULL) {
        return false;
    }
    if (hit != NULL) {
        *hit = result;
    }
    if (plane != NULL) {
        ReadPlane(poly, bgId, plane);
    }
    return true;
}

// TP's GroundCross: BGCHECK_Y_MIN when nothing is below.
static f32 FindGround(PlayState* play, const Vec3f* from, LedgePlane* plane) {
    Vec3f pos = *from;
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    f32 y = BgCheck_EntityRaycastFloor3(&play->colCtx, &poly, &bgId, &pos);
    if (poly == NULL) {
        return BGCHECK_Y_MIN;
    }
    if (plane != NULL) {
        ReadPlane(poly, bgId, plane);
    }
    return y;
}

static bool HasGround(f32 groundY) {
    return groundY > BGCHECK_Y_MIN + 1.0f;
}

static f32 GetSignedDistance(const LedgePlane* plane, const Vec3f* pos) {
    return plane->normal.x * pos->x + plane->normal.y * pos->y + plane->normal.z * pos->z + plane->dist;
}

static Vec3f Cross(const Vec3f* a, const Vec3f* b) {
    Vec3f out = { a->y * b->z - a->z * b->y, a->z * b->x - a->x * b->z, a->x * b->y - a->y * b->x };
    return out;
}

static f32 Dot(const Vec3f* a, const Vec3f* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

// TP's getWallEdgePos: the wall, the top and a vertical plane across the wall meet at the lip.
static bool FindWallEdge(const Vec3f* near, const LedgePlane* wall, const LedgePlane* ground, Vec3f* edge) {
    Vec3f across = { wall->normal.z, 0.0f, -wall->normal.x };
    f32 length = sqrtf(SQ(across.x) + SQ(across.z));
    if (length < 0.0001f) {
        return false;
    }
    across.x /= length;
    across.z /= length;
    f32 acrossDist = -Dot(&across, near);
    Vec3f groundCrossAcross = Cross(&ground->normal, &across);
    f32 determinant = Dot(&wall->normal, &groundCrossAcross);
    if (fabsf(determinant) < 0.0001f) {
        return false;
    }
    Vec3f acrossCrossWall = Cross(&across, &wall->normal);
    Vec3f wallCrossGround = Cross(&wall->normal, &ground->normal);
    edge->x = -(wall->dist * groundCrossAcross.x + ground->dist * acrossCrossWall.x + acrossDist * wallCrossGround.x) /
              determinant;
    edge->y = -(wall->dist * groundCrossAcross.y + ground->dist * acrossCrossWall.y + acrossDist * wallCrossGround.y) /
              determinant;
    edge->z = -(wall->dist * groundCrossAcross.z + ground->dist * acrossCrossWall.z + acrossDist * wallCrossGround.z) /
              determinant;
    return true;
}

static bool IsVerticalWall(const LedgePlane* wall) {
    return fabsf(wall->normal.y) <= VERTICAL_WALL_NORMAL_Y;
}

static bool IsWalkable(const LedgePlane* ground) {
    return ground->normal.y >= WALKABLE_NORMAL_Y;
}

// OoT's "no ledge grab" wall flag is TP's wall code 2.
static bool RefusesGrab(PlayState* play, const LedgePlane* wall) {
    return func_80041DE4(&play->colCtx, wall->poly, wall->bgId) != 0;
}

static bool IsClimbableWall(PlayState* play, const LedgePlane* wall) {
    return (SurfaceType_GetWallFlags(&play->colCtx, wall->poly, wall->bgId) &
            (WALL_FLAG_CLIMBABLE | WALL_FLAG_LADDER)) != 0;
}

static bool IsUnderWater(PlayState* play, const Vec3f* pos, f32* surface) {
    WaterBox* box = NULL;
    return WaterBox_GetSurface1(play, &play->colCtx, pos->x, pos->z, surface, &box) && pos->y < *surface;
}

static void RequestShock(WolfBody* body, u8 strength) {
    if (body->player != NULL) {
        Rumble_Request(0.0f, strength, 4, 120);
    }
}

static void SetRootClear(u32 clear, f32 baseX, f32 baseZ) {
    sRootClear = clear;
    sRootAnim = gWolf.anim;
    sRootBaseX = baseX;
    sRootBaseZ = baseZ;
}

static void SampleRoot(f32 frame, WolfJointPose* pose) {
    SkinnedModel_SampleJoint(&gWolfModel, gWolf.clip, frame, gWolfModel.boneOrder[0], pose);
}

// TP's root-trans clear modes: the cleared part of the root bone's travel moves the body instead of the mesh.
static void ApplyRootMotion(Actor* actor) {
    u32 clear = sRootClear;
    sRootClear = 0;
    if (clear == 0 || gWolf.anim != sRootAnim || gWolf.clip == NULL || gWolf.isDouble ||
        gWolf.frame < gWolf.prevFrame) {
        return;
    }
    WolfJointPose previous;
    WolfJointPose current;
    SampleRoot(gWolf.prevFrame, &previous);
    SampleRoot(gWolf.frame, &current);
    f32 dx = (clear & ROOT_CLEAR_X) ? current.translation[0] - previous.translation[0] : 0.0f;
    f32 dz = (clear & ROOT_CLEAR_Z) ? current.translation[2] - previous.translation[2] : 0.0f;
    f32 sin = Math_SinS(gWolf.shapeYaw);
    f32 cos = Math_CosS(gWolf.shapeYaw);
    actor->world.pos.x += TpLength(dz * sin + dx * cos);
    actor->world.pos.z += TpLength(dz * cos - dx * sin);
}

static void HoldInPlace(WolfBody* body) {
    gWolf.speedF = 0.0f;
    gWolf.gravity = 0.0f;
    body->actor->velocity.y = 0.0f;
}

static bool FindFrontWall(PlayState* play, Actor* actor, Vec3f* hit, LedgePlane* wall) {
    for (s32 i = 0; i < 3; i++) {
        Vec3f start = actor->world.pos;
        start.y += TpLength(kWallCircleHeights[i]);
        Vec3f end = StepXZ(&start, gWolf.shapeYaw, 25.0f + WALL_PROBE_RADIUS);
        if (TestLine(play, &start, &end, hit, wall)) {
            return true;
        }
    }
    return false;
}

// On the ground TP also needs the wall square in front of the body at one of its collision heights.
static bool IsWallInFront(PlayState* play, Actor* actor, const LedgePlane* wall, f32 depth) {
    for (s32 i = 0; i < 3; i++) {
        Vec3f start = actor->world.pos;
        start.y += TpLength(kWallCircleHeights[i]);
        Vec3f end = start;
        end.x -= 2.0f * depth * wall->normal.x;
        end.z -= 2.0f * depth * wall->normal.z;
        LedgePlane hit;
        if (TestLine(play, &start, &end, NULL, &hit) && fabsf(hit.normal.x - wall->normal.x) < 0.001f &&
            fabsf(hit.normal.y - wall->normal.y) < 0.001f && fabsf(hit.normal.z - wall->normal.z) < 0.001f) {
            return true;
        }
    }
    return false;
}

static bool IsOverheadBlocked(PlayState* play, Actor* actor, f32 hang) {
    Vec3f start = actor->world.pos;
    start.y += TpLength(hang + 0.01f);
    Vec3f end = StepXZ(&start, gWolf.shapeYaw, 50.0f + WALL_PROBE_RADIUS);
    Vec3f hit;
    LedgePlane blocker;
    if (TestLine(play, &start, &end, &hit, &blocker)) {
        Vec3f above = OffsetAlongNormal(&hit, &blocker.normal, 25.0f);
        LedgePlane floor;
        f32 floorY = FindGround(play, &above, &floor);
        if (floorY <= actor->world.pos.y + TpLength(AUTO_UP_HEIGHT) || !IsWalkable(&floor)) {
            return true;
        }
    }
    f32 ceilingY;
    CollisionPoly* ceiling = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f pos = actor->world.pos;
    return BgCheck_EntityCheckCeiling(&play->colCtx, &ceilingY, &pos, TpLength(10.0f + hang), &ceiling, &bgId, actor);
}

// The top behind the lip: walkable, level across 6 units, and clear far enough onto it for the wolf.
static bool FindLedgeTop(PlayState* play, Actor* actor, f32 hang, const LedgePlane* wall, LedgePlane* top, f32* topY) {
    f32 probeY = actor->world.pos.y + TpLength(hang + 0.01f);
    Vec3f far = OffsetAlongNormal(&sEdge, &wall->normal, -EDGE_INSET_FAR);
    far.y = probeY;
    Vec3f near = OffsetAlongNormal(&sEdge, &wall->normal, -EDGE_INSET);
    near.y = probeY;
    f32 farY = FindGround(play, &far, NULL);
    *topY = FindGround(play, &near, top);
    if (!HasGround(*topY) || fabsf(farY - *topY) >= TpLength(AUTO_UP_HEIGHT)) {
        return false;
    }
    if (*topY < actor->world.pos.y || !IsWalkable(top)) {
        return false;
    }
    Vec3f edge;
    if (!FindWallEdge(&sEdge, wall, top, &edge)) {
        return false;
    }
    Vec3f start = OffsetAlongNormal(&edge, &wall->normal, 10.0f);
    start.y = edge.y + TpLength(AUTO_UP_HEIGHT);
    Vec3f end = OffsetAlongNormal(&edge, &wall->normal, -EDGE_TOP_CLEARANCE);
    end.y = start.y;
    if (TestLine(play, &start, &end, NULL, NULL)) {
        return false;
    }
    sEdge = edge;
    return true;
}

static FrontWall ClassifyLedge(Actor* actor, f32 topY, bool isAirborne) {
    f32 height = (sEdge.y - actor->world.pos.y) / RenderScale();
    if (isAirborne) {
        bool isAboveFloor = topY - actor->floorHeight > TpLength(WOLF_HEIGHT);
        return isAboveFloor && height < HANG_LIMIT_HEIGHT ? FRONT_WALL_AIR_GRAB : FRONT_WALL_NONE;
    }
    if (height >= CLIMB_HEIGHT + 0.01f) {
        return FRONT_WALL_NONE;
    }
    if (height < SMALL_JUMP_HEIGHT + 0.01f) {
        return FRONT_WALL_STEP;
    }
    return height < WALL_GRAB_HEIGHT + 0.01f ? FRONT_WALL_GRAB : FRONT_WALL_CLIMB;
}

// TP's setFrontWallType for the wolf; walls the wolf faces within its tolerance and lips 50 to 250 high.
static FrontWall ProbeFrontWall(PlayState* play, Actor* actor, bool isAirborne, bool isLunge) {
    Vec3f hit;
    LedgePlane wall;
    if (!FindFrontWall(play, actor, &hit, &wall) || !IsVerticalWall(&wall)) {
        return FRONT_WALL_NONE;
    }
    sWallYaw = GetNormalYaw(&wall.normal);
    s32 facingLimit = (isLunge || IsClimbableWall(play, &wall)) ? CLIMBABLE_FACING_LIMIT : WALL_FACING_LIMIT;
    if (AngleDistance(sWallYaw, (s16)(gWolf.shapeYaw + 0x8000)) > facingLimit) {
        return FRONT_WALL_NONE;
    }
    if (isAirborne) {
        sEdge = hit;
    } else {
        f32 depth = GetSignedDistance(&wall, &actor->world.pos);
        sEdge = actor->world.pos;
        sEdge.x -= depth * wall.normal.x;
        sEdge.z -= depth * wall.normal.z;
        if (!IsWallInFront(play, actor, &wall, depth)) {
            return FRONT_WALL_NONE;
        }
    }
    if (RefusesGrab(play, &wall)) {
        return FRONT_WALL_NONE;
    }
    f32 hang = isAirborne ? HANG_LIMIT_HEIGHT : CLIMB_HEIGHT;
    LedgePlane top;
    f32 topY;
    if (IsOverheadBlocked(play, actor, hang) || !FindLedgeTop(play, actor, hang, &wall, &top, &topY)) {
        return FRONT_WALL_NONE;
    }
    sWallNormal = wall.normal;
    return ClassifyLedge(actor, topY, isAirborne);
}

// TP's checkHangStartSideWall: a hang that starts against a side wall slides out of the corner.
static void AvoidHangSideWall(PlayState* play, Actor* actor, s16 wallYaw) {
    s16 sideYaw = (s16)(wallYaw - 0x4000);
    s16 facingWall = (s16)(wallYaw + 0x8000);
    Vec3f side = GetYawDirection(sideYaw);
    side.x *= TpLength(HANG_SIDE_PROBE);
    side.z *= TpLength(HANG_SIDE_PROBE);
    Vec3f right = StepXZ(&actor->world.pos, wallYaw, 4.5f);
    right.x += side.x;
    right.z += side.z;
    right.y = actor->world.pos.y - TpLength(WOLF_HEIGHT * 0.5f);
    for (s32 i = 0; i < 2; i++) {
        Vec3f left = { right.x - side.x * 2.0f, right.y, right.z - side.z * 2.0f };
        LedgePlane hit;
        if (TestLine(play, &right, &left, NULL, &hit) &&
            AngleDistance(GetNormalYaw(&hit.normal), facingWall) < 0x549F) {
            actor->world.pos.x += side.x;
            actor->world.pos.z += side.z;
            return;
        }
        if (TestLine(play, &left, &right, NULL, &hit) &&
            AngleDistance(GetNormalYaw(&hit.normal), facingWall) < 0x549F) {
            actor->world.pos.x -= side.x;
            actor->world.pos.z -= side.z;
            return;
        }
        right.y = actor->world.pos.y - TpLength(5.0f);
    }
}

static void UpdateRootWorldY(Actor* actor) {
    Vec3f root;
    if (GetJointWorldPos(actor, gWolfModel.boneOrder[0], &root)) {
        sRootWorldY = root.y;
    }
}

// TP's setWolfHangGroundY: the floor under the hanging body, not under the lip it holds.
static f32 FindHangGroundY(PlayState* play, Actor* actor) {
    Vec3f root;
    if (!GetJointWorldPos(actor, gWolfModel.boneOrder[0], &root)) {
        root = StepXZ(&actor->world.pos, gWolf.shapeYaw, HANG_ROOT_Z);
        root.y = actor->world.pos.y;
    }
    return FindGround(play, &root, NULL);
}

// procWolfLandInit, for a hang whose paws already touch the floor below.
static void StartLandFromHang(WolfBody* body) {
    SwitchProc(PROC_WOLF_LAND);
    gWolf.speedF = 0.0f;
    SetAnimTp(WANM_JUMP_ATTACK_END, &kLandAnm);
    gWolf.pendingEffects |= PENDING_LAND;
    gWolf.cancelFrame = kLandAnm.cancel;
}

// procWolfFallInit(2): letting go of a ledge.
static void StartDropFall(WolfBody* body, f32 morph) {
    SwitchProc(PROC_WOLF_FALL);
    f32 last = GetClip(WANM_JUMP_ATTACK)->frameCount - 1.0f;
    SetAnim(WANM_JUMP_ATTACK, 0.0f, last, last, morph);
    gWolf.fallStartY = body->actor->world.pos.y;
}

// TP's changeWolfHangEndProc: feet near the floor land, otherwise A lets go.
static bool TryEndHang(PlayState* play, WolfBody* body, const WolfInput* in) {
    Actor* actor = body->actor;
    f32 groundY = FindHangGroundY(play, actor);
    f32 surface;
    Vec3f groundPos = { actor->world.pos.x, groundY, actor->world.pos.z };
    f32 footHeight =
        IsUnderWater(play, &groundPos, &surface) ? SWIM_START_HEIGHT + SWIM_CLIMB_BELOW_SURFACE : HANGING_FOOT_HEIGHT;
    if (actor->world.pos.y < groundY + TpLength(footHeight) - TpLength(1.0f)) {
        StartLandFromHang(body);
        return true;
    }
    if (!in->aPress) {
        return false;
    }
    Vec3f back = StepXZ(&actor->world.pos, gWolf.shapeYaw, -HANG_DROP_BACK);
    PlaceBody(actor, &back);
    StartDropFall(body, HANGING_FALL_INTERP);
    return true;
}

static void StartHangReady(WolfBody* body) {
    SwitchModuleProc(&kHangReady);
    SetAnim(sAnims[LANM_VJMP_START], kPreGrabJumpAnm.speed, kPreGrabJumpAnm.start, PRE_GRAB_END_FRAME,
            kPreGrabJumpAnm.interp);
    sHangType = sFrontWall;
    sHangTargetYaw = (s16)(sWallYaw + 0x8000);
    gWolf.speedF = 0.0f;
    body->actor->velocity.y = 0.0f;
}

// Where TP's procWolfHangWallCatchInit sets the body: on the lip, if the lip is within reach and still there.
static bool FindCatchPosition(PlayState* play, WolfBody* body, Vec3f* catchPos) {
    Actor* actor = body->actor;
    Vec3f saved = actor->world.pos;
    bool isAirborne = !IsOnGround(body);
    if (isAirborne) {
        actor->world.pos = OffsetAlongNormal(&sEdge, &sWallNormal, -EDGE_INSET);
        AvoidHangSideWall(play, actor, sWallYaw);
    }
    f32 reach = Math_Vec3f_DistXZ(&sEdge, &actor->world.pos);
    Vec3f probe = isAirborne ? actor->world.pos : OffsetAlongNormal(&sEdge, &sWallNormal, -EDGE_INSET);
    actor->world.pos = saved;
    if (reach > TpLength(CATCH_REACH)) {
        return false;
    }
    probe.y = sEdge.y + TpLength(10.0f);
    probe.y = FindGround(play, &probe, NULL);
    if (fabsf(probe.y - sEdge.y) > TpLength(AUTO_UP_HEIGHT)) {
        return false;
    }
    *catchPos = probe;
    return true;
}

static bool StartHangWallCatch(PlayState* play, WolfBody* body, FrontWall type) {
    Vec3f catchPos = body->actor->world.pos;
    s16 shapeYaw = gWolf.shapeYaw;
    if (!IsModuleProc(&kHangFallStart)) {
        if (!FindCatchPosition(play, body, &catchPos)) {
            return false;
        }
        shapeYaw = (s16)(sWallYaw + 0x8000);
    }
    SwitchModuleProc(&kHangWallCatch);
    sIsClimbing = type == FRONT_WALL_CLIMB;
    SetAnimTp(sAnims[sIsClimbing ? LANM_VJMP_CLIMB : LANM_VJMP_CLIMB_HANG], sIsClimbing ? &kClimbAnm : &kWallGrabAnm);
    PlaceBody(body->actor, &catchPos);
    FaceYaw(shapeYaw);
    HoldInPlace(body);
    sIsHangHeld = false;
    UpdateRootWorldY(body->actor);
    return true;
}

static bool StartHangFallStart(PlayState* play, WolfBody* body, const LedgePlane* wall) {
    if (IsModuleProc(&kHangWallCatch) || sJustClimbed || !FindLedgeAnims()) {
        return false;
    }
    Actor* actor = body->actor;
    s16 wallYaw = GetNormalYaw(&wall->normal);
    Vec3f pos = OffsetAlongNormal(&actor->world.pos, &wall->normal, -EDGE_INSET);
    actor->world.pos = pos;
    AvoidHangSideWall(play, actor, wallYaw);
    Vec3f probe = actor->world.pos;
    probe.y += TpLength(50.0f);
    f32 groundY = FindGround(play, &probe, NULL);
    if (HasGround(groundY)) {
        if (groundY < actor->world.pos.y - TpLength(AUTO_UP_HEIGHT)) {
            return false;
        }
        actor->world.pos.y = groundY;
    }
    PlaceBody(actor, &actor->world.pos);
    SwitchModuleProc(&kHangFallStart);
    s16 facing = (s16)(wallYaw + 0x8000);
    SkinnedModel_RotateRoot(&gWolfModel, (s16)(gWolf.shapeYaw - facing));
    FaceYaw(facing);
    SetAnimTp(sAnims[LANM_HANG], &kFallGrabAnm);
    Vec3f start = StepXZ(&actor->world.pos, facing, -50.0f);
    start.y = actor->world.pos.y - TpLength(HANG_WALL_BELOW_DEPTH);
    Vec3f end = StepXZ(&actor->world.pos, facing, 1.0f);
    end.y = start.y;
    sHasWallBelow = TestLine(play, &start, &end, NULL, NULL);
    sIsClimbLatched = false;
    HoldInPlace(body);
    return true;
}

static void StartStepMove(WolfBody* body) {
    SwitchModuleProc(&kStepMove);
    SetAnimTp(sAnims[LANM_BUMP_START], &kLedgeClimbAnm);
    sStepSpeed = 0.5f * gWolf.speedF;
    gWolf.speedF = 0.0f;
    sIsStepLanding = false;
    Vec3f back = StepXZ(&body->actor->world.pos, gWolf.shapeYaw, -STEP_PULL_BACK);
    PlaceBody(body->actor, &back);
}

// TP's checkFrontWallTypeAction: the stick must hold the wolf against the wall for a few frames.
static bool TryFrontWallAction(PlayState* play, WolfBody* body, const WolfInput* in, bool isLunge) {
    if (!FindLedgeAnims()) {
        return false;
    }
    bool isAirborne = !IsOnGround(body);
    sFrontWall = ProbeFrontWall(play, body->actor, isAirborne, isLunge);
    f32 heldTicks = sWallInputTicks;
    sWallInputTicks = 0.0f;
    if (isAirborne) {
        if (sFrontWall != FRONT_WALL_AIR_GRAB) {
            return false;
        }
        RequestShock(body, 180);
        return StartHangWallCatch(play, body, FRONT_WALL_CLIMB);
    }
    if (GetCutDirection(in) != DIR_FORWARD) {
        return false;
    }
    sWallInputTicks = heldTicks + TpTicks();
    if (sFrontWall == FRONT_WALL_STEP) {
        if (sWallInputTicks > SMALL_JUMP_INPUT_TIME) {
            StartStepMove(body);
            return true;
        }
    } else if (sFrontWall == FRONT_WALL_GRAB || sFrontWall == FRONT_WALL_CLIMB) {
        if (sWallInputTicks > GRAB_INPUT_TIME) {
            StartHangReady(body);
            return true;
        }
    } else {
        sWallInputTicks = 0.0f;
    }
    return false;
}

static void UpdateHangReady(PlayState* play, WolfBody* body, const WolfInput* in) {
    AddCalcAngle(&gWolf.shapeYaw, sHangTargetYaw, 2, 0x1000, 0x400);
    gWolf.moveYaw = gWolf.shapeYaw;
    if (DidFramePass(PRE_GRAB_VOICE_FRAME)) {
        PlayVoice("WL_V_BREATH_JUMP");
    }
    if (!IsAnimDone()) {
        return;
    }
    FaceYaw(sHangTargetYaw);
    if (!StartHangWallCatch(play, body, sHangType)) {
        NextAction(play, body, in, false);
    }
}

static void PlayOutOfWaterSound(PlayState* play, Actor* actor) {
    f32 previousY = sRootWorldY;
    UpdateRootWorldY(actor);
    f32 surface;
    Vec3f root = { actor->world.pos.x, sRootWorldY, actor->world.pos.z };
    WaterBox* box = NULL;
    if (WaterBox_GetSurface1(play, &play->colCtx, root.x, root.z, &surface, &box) && previousY < surface &&
        sRootWorldY >= surface) {
        PlayVoice("WL_OUTOF_WATER");
    }
}

static void FinishClimb(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!sIsClimbing) {
        SetAnim(sAnims[LANM_VJMP_CLIMB], kClimbAnm.speed, CLIMB_FROM_GRAB_FRAME, kClimbAnm.end, CLIMB_FROM_GRAB_INTERP);
        sIsClimbing = true;
        return;
    }
    NextAction(play, body, in, false);
    sJustClimbed = true;
}

static void UpdateHangWallCatch(PlayState* play, WolfBody* body, const WolfInput* in) {
    HoldInPlace(body);
    if (sIsClimbing && gWolf.frame >= CLIMB_ROOT_FRAME) {
        SetRootClear(ROOT_CLEAR_Z, HANG_ROOT_X, HANG_ROOT_Z);
    } else if (TryEndHang(play, body, in)) {
        return;
    }
    PlayOutOfWaterSound(play, body->actor);
    if (sIsClimbing && DidFramePass(CLIMB_VOICE_FRAME)) {
        PlayVoice("WL_V_SLIP_CLIMB");
    }
    if (IsAnimDone()) {
        FinishClimb(play, body, in);
    } else if (sIsClimbing && gWolf.frame > kClimbAnm.cancel && NextAction(play, body, in, true)) {
        sJustClimbed = true;
    }
}

static void UpdateHangFallStart(PlayState* play, WolfBody* body, const WolfInput* in) {
    HoldInPlace(body);
    if (gWolf.morphWeight < 0.1f && TryEndHang(play, body, in)) {
        return;
    }
    if (DidFramePass(HANG_SHOCK_FRAME)) {
        RequestShock(body, 120);
        PlayVoice("WL_V_BREATH_JUMP");
    }
    bool isPullingUp = GetCutDirection(in) == DIR_FORWARD;
    if (!sHasWallBelow && !sIsClimbLatched) {
        if (gWolf.frame > HANG_DANGLE_FRAME) {
            gWolf.frame = HANG_DANGLE_FRAME;
            gWolf.rate = 0.0f;
            sIsClimbLatched = isPullingUp;
        }
        return;
    }
    gWolf.rate = kFallGrabAnm.speed;
    if (IsAnimDone() && (isPullingUp || sIsClimbLatched)) {
        StartHangWallCatch(play, body, FRONT_WALL_CLIMB);
    }
}

static void UpdateStepMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sIsStepLanding) {
        SetRootClear(ROOT_CLEAR_Z, BASE_ROOT_X, BASE_ROOT_Z);
        if (IsAnimDone()) {
            NextAction(play, body, in, false);
            return;
        }
        if (gWolf.frame > kLedgeLandAnm.cancel) {
            gWolf.speedF = sStepSpeed;
            if (!NextAction(play, body, in, true)) {
                gWolf.speedF = 0.0f;
            }
        }
        return;
    }
    if (DidFramePass(STEP_VOICE_FRAME)) {
        PlayVoice("WL_V_BREATH_JUMP");
    }
    if (IsAnimDone()) {
        SetAnimTp(sAnims[LANM_BUMP_END], &kLedgeLandAnm);
        Vec3f top = StepXZ(&sEdge, gWolf.shapeYaw, STEP_LAND_FORWARD);
        PlaceBody(body->actor, &top);
        sIsStepLanding = true;
    }
}

static bool GetFloorPlane(WolfBody* body, LedgePlane* floor) {
    Actor* actor = body->actor;
    if (!IsOnGround(body) || actor->floorPoly == NULL) {
        return false;
    }
    ReadPlane(actor->floorPoly, actor->floorBgId, floor);
    return true;
}

// TP's fopAcM_getPolygonAngle: the floor's pitch along a yaw, positive downhill.
static s16 GetGroundAngle(WolfBody* body, s16 yaw) {
    LedgePlane floor;
    if (!GetFloorPlane(body, &floor) || !IsWalkable(&floor)) {
        return 0;
    }
    f32 horizontal = sqrtf(SQ(floor.normal.x) + SQ(floor.normal.z));
    f32 along = horizontal * Math_CosS((s16)(yaw - GetNormalYaw(&floor.normal)));
    return Atan2s(along, floor.normal.y);
}

// TP's getSlidePolygon; OoT's slide floors play TP's forced-slide special code.
static bool FindSlideFloor(PlayState* play, WolfBody* body, LedgePlane* floor) {
    if (!GetFloorPlane(body, floor)) {
        return false;
    }
    bool isForcedSlide = SurfaceType_GetFloorEffect(&play->colCtx, floor->poly, floor->bgId) == FLOOR_EFFECT_1;
    return isForcedSlide || floor->normal.y < Math_CosS(DegreesToAngle(SLIDE_ANGLE_DEGREES));
}

// TP's checkWolfWaitSlipPolygon.
static bool IsWaitSlipFloor(WolfBody* body) {
    LedgePlane floor;
    if (!GetFloorPlane(body, &floor) || !IsWalkable(&floor)) {
        return false;
    }
    f32 horizontal = sqrtf(SQ(floor.normal.x) + SQ(floor.normal.z));
    return Atan2s(horizontal, floor.normal.y) > DegreesToAngle(CLIMB_ANGLE_DEGREES);
}

static bool IsSteepUphill(WolfBody* body, s16 yaw) {
    return GetGroundAngle(body, yaw) < -DegreesToAngle(CLIMB_ANGLE_DEGREES);
}

// TP's setWolfWaitSlip: the wolf slips down the fall line, facing whichever way it already faced.
static f32 SetWaitSlip(WolfBody* body) {
    LedgePlane floor;
    if (!GetFloorPlane(body, &floor)) {
        return 0.0f;
    }
    gWolf.moveYaw = GetNormalYaw(&floor.normal);
    sFacesUphill = AngleDistance(gWolf.shapeYaw, gWolf.moveYaw) >= 0x4000;
    return sqrtf(MAX(0.0f, 1.0f - floor.normal.y));
}

static void SpawnSlideDust(PlayState* play, Actor* actor) {
    if (fabsf(gWolf.speedF) <= SLIDE_EFFECT_MIN_SPEED) {
        return;
    }
    f32 scale = RenderScale() / DEFAULT_RENDER_SCALE;
    for (s32 paw = 0; paw < 4; paw++) {
        Vec3f pos;
        if (GetPawWorldPos(actor, paw, &pos)) {
            WolfEffects_SpawnFoot(play, actor, &pos, WOLF_FOOT_SLIP, scale);
        }
    }
}

static void PlaySlipLoop(Actor* actor) {
    func_800F4138(&actor->projectedPos, NA_SE_PL_SLIP_LEVEL - SFX_FLAG, TpSpeed(fabsf(gWolf.speedF)));
}

static bool StartWaitSlip(WolfBody* body) {
    if (IsModuleProc(&kWaitSlip)) {
        return false;
    }
    SwitchModuleProc(&kWaitSlip);
    SetAnim(WANM_ATN, GAZE_IDLE_ANM_SPEED, 0.0f, -1.0f, IDLE_INTERP);
    gWolf.loop = true;
    gWolf.speedF = 0.0f;
    SetWaitSlip(body);
    return true;
}

static void StartSlopeStart(bool isFromSlideReady) {
    SwitchModuleProc(&kSlopeStart);
    SetAnimTp(sAnims[LANM_SLIDE_W], &kSlipDownRecoveryAnm);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    if (isFromSlideReady) {
        SetRootClear(ROOT_CLEAR_X | ROOT_CLEAR_Z, BASE_ROOT_X, BASE_ROOT_Z);
    }
}

static void StartSlideReady(s16 slideYaw, bool chainsToSlide) {
    SwitchModuleProc(&kSlideReady);
    gWolf.moveYaw = slideYaw;
    SetAnimTp(sAnims[LANM_SLIDE_FORWARD_START], &kFrontSlideAnm);
    PlayVoice("WL_V_SLIP_ROLL");
    gWolf.speedF = 0.0f;
    gWolf.maxSpeed = SLIDE_MAX_SPEED;
    sChainsToSlide = chainsToSlide;
    sSlideBrakeTicks = SLIDE_BRAKE_TICKS;
}

static void StartSlide(s16 slideYaw, bool isFromSlideReady) {
    if (AngleDistance(slideYaw, gWolf.shapeYaw) < SLIDE_HEAD_FIRST_ANGLE && !isFromSlideReady) {
        StartSlideReady(slideYaw, true);
        return;
    }
    SwitchModuleProc(&kSlide);
    sSlideBrakeTicks = SLIDE_BRAKE_TICKS;
    gWolf.moveYaw = slideYaw;
    SetAnimTp(sAnims[LANM_SLIDE_BACKWARD], &kBackSlideAnm);
    if (isFromSlideReady) {
        gWolf.frame = kBackSlideAnm.end;
        gWolf.prevFrame = gWolf.frame;
    }
    gWolf.maxSpeed = SLIDE_MAX_SPEED;
}

static void StartSlideLand(void) {
    SwitchModuleProc(&kSlideLand);
    SetAnimTp(sAnims[LANM_SLIDE_BACKWARD_END], &kSlideLandAnm);
    gWolf.speedF *= 0.5f;
}

// TP's checkSlideAction: a wolf on the move brakes for a moment before the slope takes it.
static bool TrySlideAction(PlayState* play, WolfBody* body) {
    LedgePlane floor;
    if (!FindSlideFloor(play, body, &floor)) {
        sSlideBrakeTicks = SLIDE_BRAKE_TICKS;
        return false;
    }
    if (gWolf.speedF > ZERO_SPEED) {
        ChaseF(&gWolf.speedF, 0.0f, SLIDE_BRAKE);
        sSlideBrakeTicks -= TpTicks();
        if (gWolf.speedF > SLIDE_BRAKE_SPEED || sSlideBrakeTicks > 0.0f) {
            return false;
        }
    }
    StartSlide(GetNormalYaw(&floor.normal), false);
    return true;
}

static bool IsAttentionBody(WolfBody* body) {
    return body->focus != NULL || body->isParallel;
}

// procWolfWaitInit's slip check: an idle wolf on a floor steeper than 35 degrees slips instead of standing.
static bool TryWaitSlipAction(WolfBody* body, const WolfInput* in) {
    bool isIdling = gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_MOVE || gWolf.proc == PROC_WOLF_ATN_MOVE;
    if (!isIdling || IsInputOn(in) || !IsStopped() || !IsWaitSlipFloor(body)) {
        return false;
    }
    return StartWaitSlip(body);
}

static bool TryLedgeAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!FindLedgeAnims()) {
        return false;
    }
    return TrySlideAction(play, body) || TryWaitSlipAction(body, in);
}

static void UpdateWaitSlip(PlayState* play, WolfBody* body, const WolfInput* in) {
    f32 speed = gWolf.speedF;
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    bool isSlipFloor = IsWaitSlipFloor(body);
    if (IsInputOn(in) && isSlipFloor && IsSteepUphill(body, in->moveYaw)) {
        LedgePlane floor;
        GetFloorPlane(body, &floor);
        s32 fromDownhill = AngleDistance(GetNormalYaw(&floor.normal), gWolf.shapeYaw);
        if (fromDownhill >= 0x6000) {
            StartSlopeStart(false);
            return;
        }
        if (fromDownhill <= 0x2000) {
            StartSlideReady(gWolf.moveYaw, false);
            return;
        }
    }
    if (NextAction(play, body, in, isSlipFloor)) {
        return;
    }
    f32 slip = SetWaitSlip(body);
    gWolf.speedF = MIN(speed + SLIP_DOWN_ACCELERATION * (slip + 1.0f) * TpTicks(), SLIP_DOWN_MAX_SPEED);
    s16 target = sFacesUphill ? (s16)(gWolf.moveYaw + 0x8000) : gWolf.moveYaw;
    AddCalcAngle(&gWolf.shapeYaw, target, 4, SLIP_DOWN_ROT_MAX, SLIP_DOWN_ROT_MIN);
    SpawnSlideDust(play, body->actor);
    PlaySlipLoop(body->actor);
}

static void UpdateSlopeStart(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (DidFramePass(SLIDE_W_VOICE_FRAME)) {
        PlayVoice("WL_V_SLIP_CLIMB");
    }
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
        return;
    }
    if (gWolf.frame > kSlipDownRecoveryAnm.cancel && NextAction(play, body, in, true)) {
        return;
    }
    SetRootClear(ROOT_CLEAR_X | ROOT_CLEAR_Z, BASE_ROOT_X, BASE_ROOT_Z);
}

static void UpdateSlideReady(PlayState* play, WolfBody* body, const WolfInput* in) {
    f32 pivot = (0.5f - gWolf.frame / kFrontSlideAnm.end) * 2.0f;
    SetRootClear(ROOT_CLEAR_X | ROOT_CLEAR_Z, BASE_ROOT_X * pivot, BASE_ROOT_Z * pivot);
    LedgePlane floor;
    if (FindSlideFloor(play, body, &floor)) {
        AddCalcAngle(&gWolf.moveYaw, GetNormalYaw(&floor.normal), 4, 0x1000, 0x400);
        AddCalcAngle(&gWolf.shapeYaw, gWolf.moveYaw, 4, 0x1000, 0x400);
    }
    if (!IsAnimDone()) {
        return;
    }
    if (sChainsToSlide) {
        StartSlide(gWolf.moveYaw, true);
    } else {
        StartSlopeStart(true);
    }
}

static void UpdateSlide(PlayState* play, WolfBody* body, const WolfInput* in) {
    LedgePlane floor;
    if (!FindSlideFloor(play, body, &floor)) {
        StartSlideLand();
        return;
    }
    s16 downhill = GetNormalYaw(&floor.normal);
    AddCalcAngle(&gWolf.moveYaw, downhill, 4, 0x1000, 0x400);
    AddCalcAngle(&gWolf.shapeYaw, (s16)(gWolf.moveYaw + 0x8000), 4, 0x1000, 0x400);
    f32 pull =
        SLIDE_ACCELERATION * ((1.0f - floor.normal.y) * 0.5f + 1.0f) * Math_CosS((s16)(gWolf.moveYaw - downhill));
    gWolf.speedF = MIN(gWolf.speedF + pull * TpTicks(), SLIDE_MAX_SPEED);
    SpawnSlideDust(play, body->actor);
    PlaySlipLoop(body->actor);
}

static void UpdateSlideLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, SLIDE_LAND_DECELERATION);
    if (IsAnimDone()) {
        gWolf.moveYaw = gWolf.shapeYaw;
        NextAction(play, body, in, false);
        return;
    }
    if (gWolf.frame > kSlideLandAnm.cancel) {
        s16 slideYaw = gWolf.moveYaw;
        gWolf.moveYaw = gWolf.shapeYaw;
        if (!NextAction(play, body, in, true)) {
            gWolf.moveYaw = slideYaw;
        }
    }
}

// procWolfFallInit: a fall that starts at speed may grab at once, a standing drop only after a moment.
static void TrackFallStart(void) {
    if (gWolf.proc != PROC_WOLF_FALL || sLastProc == PROC_WOLF_FALL) {
        return;
    }
    sFallGrabDelay = FALL_GRAB_DELAY;
    if (gWolf.moveYaw != gWolf.shapeYaw) {
        sFallGrab = FALL_GRAB_NEVER;
    } else {
        sFallGrab = gWolf.speedF > 1.0f ? FALL_GRAB_ANY_TIME : FALL_GRAB_AFTER_DELAY;
    }
}

static bool CanFallGrab(const WolfInput* in) {
    if (sFallGrab == FALL_GRAB_ANY_TIME) {
        return true;
    }
    if (sFallGrab != FALL_GRAB_AFTER_DELAY) {
        return false;
    }
    if (sFallGrabDelay > 0.0f) {
        sFallGrabDelay -= TpTicks();
        return false;
    }
    return GetCutDirection(in) == DIR_FORWARD;
}

// procWolfAutoJump, procWolfFall and procWolfJumpAttack catch a ledge in the air before they move on.
static bool TryAirGrab(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsOnGround(body)) {
        return false;
    }
    switch (gWolf.proc) {
        case PROC_WOLF_AUTO_JUMP:
            return TryFrontWallAction(play, body, in, false);
        case PROC_WOLF_FALL:
            return CanFallGrab(in) && TryFrontWallAction(play, body, in, false);
        case PROC_WOLF_JUMP_ATTACK:
            return TryFrontWallAction(play, body, in, true);
        default:
            return false;
    }
}

static bool IsGroundedNow(void) {
    WolfProc proc = gWolf.proc;
    if (proc == PROC_WOLF_MODULE) {
        return HasProcFlag(WOLF_PROC_FLAG_GROUNDED);
    }
    return IsFreeProc(proc) || proc == PROC_WOLF_SLIP || proc == PROC_WOLF_SLIP_TURN_LAND || proc == PROC_WOLF_LAND ||
           proc == PROC_WOLF_DASH;
}

static bool IsLeavingGround(WolfBody* body) {
    Actor* actor = body->actor;
    return IsGroundedNow() && !IsOnGround(body) &&
           actor->world.pos.y - actor->floorHeight > TpLength(AUTO_WALK_HEIGHT) * TpTicks();
}

static bool CanAutoJump(const WolfInput* in) {
    return gWolf.speedF >= AUTO_JUMP_LIMIT_SPEED && in->stickValue > FULL_STICK_VALUE &&
           AngleDistance(gWolf.moveYaw, gWolf.shapeYaw) < AUTO_JUMP_FACING_LIMIT;
}

// TP takes the direction from the speed, else from the last step's displacement; no travel, no ledge.
static bool FindTravelYaw(Actor* actor, s16* yaw) {
    if (fabsf(gWolf.speedF) >= ZERO_SPEED) {
        *yaw = gWolf.speedF >= 0.0f ? gWolf.moveYaw : (s16)(gWolf.moveYaw + 0x8000);
        return true;
    }
    f32 dx = actor->world.pos.x - actor->prevPos.x;
    f32 dz = actor->world.pos.z - actor->prevPos.z;
    if (SQ(dx) + SQ(dz) < SQ(ZERO_SPEED)) {
        return false;
    }
    *yaw = Atan2s(dx, dz);
    return true;
}

// The wall below the lip the wolf just left, searched backward along its travel from just under its feet.
static bool FindWallBehind(PlayState* play, Actor* actor, s16 travelYaw, LedgePlane* wall, Vec3f* hit) {
    Vec3f start = StepXZ(&actor->world.pos, travelYaw, 30.0f);
    start.y = actor->world.pos.y - actor->velocity.y - TpLength(5.0f);
    Vec3f end = StepXZ(&actor->world.pos, travelYaw, -100.0f);
    end.y = start.y;
    if (!TestLine(play, &start, &end, hit, wall)) {
        return false;
    }
    if (IsVerticalWall(wall)) {
        return true;
    }
    start.y -= TpLength(50.0f);
    end.y = start.y;
    return TestLine(play, &start, &end, hit, wall);
}

static bool IsHangableWall(PlayState* play, Actor* actor, s16 travelYaw, const LedgePlane* wall, Vec3f* hit) {
    f32 surface;
    if (RefusesGrab(play, wall) || IsUnderWater(play, &actor->world.pos, &surface) ||
        actor->floorHeight - actor->world.pos.y >= -TpLength(HANG_FOOT_POS_HEIGHT)) {
        return false;
    }
    if (IsVerticalWall(wall)) {
        return true;
    }
    Vec3f behind = StepXZ(&actor->prevPos, travelYaw, -30.0f);
    behind.y += TpLength(100.0f);
    LedgePlane top;
    if (wall->normal.y >= VERTICAL_WALL_NORMAL_Y ||
        FindGround(play, &behind, &top) <= actor->world.pos.y - TpLength(100.0f)) {
        return false;
    }
    return FindWallEdge(hit, wall, &top, hit);
}

// TP's checkAutoJumpAction after the autojump: walking off a deep drop grabs the lip, otherwise the wolf is nudged off.
static bool TryWalkOffHang(PlayState* play, WolfBody* body, const WolfInput* in) {
    Actor* actor = body->actor;
    s16 travelYaw;
    if (!IsLeavingGround(body) || CanAutoJump(in) || !FindTravelYaw(actor, &travelYaw)) {
        return false;
    }
    LedgePlane wall;
    Vec3f hit;
    bool hasWall = FindWallBehind(play, actor, travelYaw, &wall, &hit);
    if (hasWall && IsHangableWall(play, actor, travelYaw, &wall, &hit)) {
        Vec3f lip = { hit.x, actor->world.pos.y, hit.z };
        actor->world.pos = lip;
        if (StartHangFallStart(play, body, &wall)) {
            return true;
        }
    }
    Vec3f push = hasWall ? wall.normal : GetYawDirection(travelYaw);
    actor->world.pos = OffsetAlongNormal(&actor->world.pos, &push, FALL_OFF_PUSH);
    if (AngleDistance(Atan2s(push.x, push.z), gWolf.shapeYaw) >= 0x4000) {
        actor->world.pos = StepXZ(&actor->world.pos, gWolf.shapeYaw, -FALL_OFF_BACK);
    }
    PlaceBody(actor, &actor->world.pos);
    return false;
}

static bool RunLedgePreStep(PlayState* play, WolfBody* body, const WolfInput* in) {
    ApplyRootMotion(body->actor);
    sMorphWeightBefore = gWolf.morphWeight;
    sMorphStepBefore = gWolf.morphStep;
    sProcBeforeStep = gWolf.proc;
    sStepInput = *in;
    bool hasSwitched = FindLedgeAnims() && gWolf.proc != PROC_WOLF_GAME_DRIVEN &&
                       (TryAirGrab(play, body, in) || TryWalkOffHang(play, body, in));
    sJustClimbed = false;
    return hasSwitched;
}

static bool CrossedFrame(f32 from, f32 to, f32 frame) {
    if (to < from) {
        return from < frame || to >= frame;
    }
    return from < frame && to >= frame;
}

// setBlendWolfMoveAnime's uphill branch: steep climbs walk slowly with the slope walk, never jog or run.
static void BlendSlopeWalk(WolfBody* body) {
    bool isDash = IsDashMode();
    f32 climbSpeed = isDash ? SLOPE_ANM_SPEED : SLOPE_ANM_SPEED_WEAK;
    f32 idleToWalk = isDash ? DASH_IDLE_TO_WALK : NOP_IDLE_TO_WALK;
    f32 idleSpeed = isDash ? DASH_IDLE_ANM_SPEED : NOP_IDLE_ANM_SPEED;
    f32 rate = fabsf(gWolf.speedF * Math_CosS(GetGroundAngle(body, gWolf.shapeYaw))) / gWolf.maxSpeed;
    WolfAnim slope = sAnims[LANM_WALK_SLOPE];
    WolfAnim animA = rate < idleToWalk ? WANM_WAIT : slope;
    bool isSteady = sIsSlopeBlend && sSlopeAnimA == animA && sSlopeAnimB == slope;
    if (rate < idleToWalk) {
        SetDoubleAnim(rate / idleToWalk, idleSpeed, climbSpeed, WANM_WAIT, slope, -1.0f);
    } else {
        SetDoubleAnim(1.0f, climbSpeed, climbSpeed, slope, slope, -1.0f);
    }
    // The core blend just set its own pair this frame; a steady slope walk keeps its morph instead of restarting it.
    if (isSteady) {
        gWolf.morphWeight = sMorphWeightBefore;
        gWolf.morphStep = sMorphStepBefore;
        if (animA == slope && (CrossedFrame(sSlopeLastFrame, gWolf.frame, SLOPE_VOICE_FRAME_A) ||
                               CrossedFrame(sSlopeLastFrame, gWolf.frame, SLOPE_VOICE_FRAME_B))) {
            PlayVoice("WL_V_BREATH_WALK");
        }
    }
    sIsSlopeBlend = true;
    sSlopeAnimA = animA;
    sSlopeAnimB = slope;
    sSlopeLastFrame = gWolf.frame;
}

static void UpdateSlopeWalk(WolfBody* body) {
    bool isWalking = gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_MOVE || gWolf.proc == PROC_WOLF_ATN_MOVE;
    if (!isWalking || !IsSteepUphill(body, gWolf.shapeYaw)) {
        sIsSlopeBlend = false;
        return;
    }
    gWolf.maxSpeed = IsDashMode() ? SLOPE_MAX_SPEED : SLOPE_MAX_SPEED_WEAK;
    if (IsAttentionBody(body) || gWolf.proc == PROC_WOLF_ATN_MOVE) {
        sIsSlopeBlend = false;
        return;
    }
    BlendSlopeWalk(body);
}

static void PinLedgeRoot(void) {
    if (!IsLedgeProc()) {
        return;
    }
    gWolf.rootOverride = sRootClear != 0;
    gWolf.rootX = sRootBaseX;
    gWolf.rootZ = sRootBaseZ;
}

// procWolfWait and procWolfMove try the wall in front only once checkNextActionWolf found nothing to do.
static void TryGroundWallAction(PlayState* play, WolfBody* body) {
    bool isFree = gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_MOVE;
    if (!isFree || gWolf.proc != sProcBeforeStep || !IsOnGround(body)) {
        sWallInputTicks = 0.0f;
        return;
    }
    TryFrontWallAction(play, body, &sStepInput, false);
}

static void FinishLedgeFrame(PlayState* play, WolfBody* body) {
    if (!FindLedgeAnims() || gWolf.proc == PROC_WOLF_GAME_DRIVEN) {
        sLastProc = gWolf.proc;
        return;
    }
    TryGroundWallAction(play, body);
    TrackFallStart();
    UpdateSlopeWalk(body);
    PinLedgeRoot();
    sLastProc = gWolf.proc;
}

void InitWolfLedge(void) {
    RegisterWolfActionHook(TryLedgeAction);
    RegisterWolfPreStepHook(RunLedgePreStep);
    RegisterWolfFrameHook(FinishLedgeFrame);
}
