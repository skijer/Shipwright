// TP's wolf in water: he never dives, he paddles on the surface, climbs out at low ledges and shakes himself dry.
#include "wolf_internal.h"

#define SWIM_TURN_RATE 5
#define SWIM_TURN_MAX 1600
#define SWIM_TURN_MIN 1000
#define SWIM_IDLE_TURN_RATE 5
#define SWIM_IDLE_TURN_MAX 1024
#define SWIM_IDLE_TURN_MIN 2500
#define SWIM_START_HEIGHT 90.0f
#define SWIM_SURFACING_HEIGHT 50.0f
#define SWIM_MAX_SPEED 20.0f
#define SWIM_MAX_SPEED_WEAK 9.0f
#define SWIM_DECELERATION 0.35f
#define SWIM_ACCELERATION 3.0f
#define SWIM_MAX_FALL_SPEED (-10.0f)
#define SWIM_MAX_SURFACING_SPEED 10.0f
#define SWIM_BUOYANCY 1.5f
#define SWIM_ENTRY_SPEED_RATE 0.75f
#define SWIM_IDLE_ANM_SPEED 1.4f
#define SWIM_IDLE_ANM_SPEED_WEAK 1.0f
#define SWIM_IDLE_INTERP 10.0f
#define SWIM_SWAY 3.5f
#define SWIM_SWAY_STEP 2330.0f
#define SWIM_MOVE_MIN_ANM_SPEED 0.5f
#define SWIM_MOVE_MAX_ANM_SPEED 1.5f
#define SWIM_MOVE_MIN_ANM_SPEED_WEAK 0.4f
#define SWIM_MOVE_MAX_ANM_SPEED_WEAK 1.2f
#define SWIM_MOVE_INTERP 5.0f
#define SWIM_CLIMB_HEIGHT 37.5f
#define SWIM_CLIMB_BELOW_SURFACE (-37.5f)
#define SWIM_SHALLOW_MARGIN 5.0f
#define SWIM_FLOOR_MIN_SPEED (-1.0f)
#define SWIM_ROOF_MAX_SPEED 1.0f
#define SWIM_DASH_PILLAR_FRAME 7.0f
#define SWIM_DASH_PILLAR_DISTANCE 60.0f
#define SWIM_DASH_VOICE_FRAME 3.0f
#define SWIM_WAIT_VOICE_FRAME 13.0f
#define SWIM_MOVE_VOICE_FRAME 1.0f
#define SWIM_WAKE_MIN_SPEED 8.0f
#define SWIM_WAKE_DISTANCE 40.0f
#define SWIM_WAKE_INTERVAL 4
#define AUTO_UP_HEIGHT (AUTO_WALK_HEIGHT + 0.1f)

// The swimming wolf's three wall circles (daAlink_c::setBgCheckParam), 35 wide, around the surface he floats on.
#define SWIM_WALL_RADIUS 35.0f
#define WALL_REACH_EXTRA 25.0f
#define LEDGE_REACH_EXTRA 50.0f
#define WALL_MAX_NORMAL_Y 0.05f
#define WALL_FACING_LIMIT 0x1000
#define WALL_HANG_CLIMB_HEIGHT 250.0f
#define LEDGE_INNER_PROBE 7.5f
#define LEDGE_EDGE_PROBE 1.5f
#define LEDGE_CLEAR_BACK 10.0f
#define LEDGE_CLEAR_DEPTH 36.5f
#define LEDGE_MAX_REACH 120.0f
#define LEDGE_GROUND_LIFT 10.0f
#define GROUND_MIN_NORMAL_Y 0.5f
#define GRAB_INPUT_TIME 3.0f
#define HANG_DROP_BACK 50.0f
#define CLIMB_START_FRAME 17.0f
#define CLIMB_INTERP 2.0f
#define CLIMB_NO_DROP_FRAME 23.0f
#define ROOT_JOINT 0

#define SHAKE_SOUND_FRAME 6.0f
#define SHAKE_SPRAY_END_FRAME 30.0f
#define DRIP_TIME 150.0f
#define DRIP_SUBMERGED_MARGIN 5.0f
#define DRIP_INTERVAL 6
#define DRIP_JOINT_COUNT 2

typedef struct {
    WolfAnim surface;
    WolfAnim wait;
    WolfAnim paddle;
    WolfAnim dash;
    WolfAnim shake;
    WolfAnim climb;
    WolfAnim wallGrab;
} SwimAnims;

typedef struct {
    Vec3f edge;
    s16 wallYaw;
} SwimLedge;

static void UpdateSwimUp(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSwimWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSwimMove(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSwimClimbOut(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSwimEndWait(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kSwimUp = { "wolf_swim_up", UpdateSwimUp, WOLF_PROC_FLAG_IN_WATER };
static const WolfModuleProc kSwimWait = { "wolf_swim_wait", UpdateSwimWait,
                                          WOLF_PROC_FLAG_IN_WATER | WOLF_PROC_FLAG_FREE };
static const WolfModuleProc kSwimMove = { "wolf_swim_move", UpdateSwimMove,
                                          WOLF_PROC_FLAG_IN_WATER | WOLF_PROC_FLAG_FREE };
static const WolfModuleProc kSwimClimbOut = { "wolf_swim_climb_out", UpdateSwimClimbOut, 0 };
static const WolfModuleProc kSwimEndWait = { "wolf_swim_end_wait", UpdateSwimEndWait, WOLF_PROC_FLAG_GROUNDED };

static const TpAnm kSurfacingAnm = { 25, 0.9f, 0, 5, -1 };
static const TpAnm kShakeAnm = { 45, 1.0f, 0, 3, 20 };
static const TpAnm kDashAnm = { 28, 1.1f, 0, 1, 32 };
static const TpAnm kWallGrabAnm = { 5, 1.0f, 0, 3, 6 };
static const TpAnm kClimbAnm = { 39, 1.1f, 0, 3, 31 };

// The wet fur drips from the two backbone joints.
static const s32 kDripJoints[DRIP_JOINT_COUNT] = { 1, 2 };

static SwimAnims sAnims;
static bool sHasAnims;
static bool sHasWater;
static f32 sWaterY;
static bool sIsSurfaced = true;
static s16 sSwayPhase;
static f32 sSwayOffset;
static f32 sWallPushTicks;
static SwimLedge sLedge;
static bool sIsClimbing;
static bool sIsClimbFromWater;
static f32 sClimbRootY;
static f32 sDripTicks[DRIP_JOINT_COUNT];
static bool sOwnsWaterFlag;
static s32 sEffectFrame;

static bool LoadSwimAnims(void) {
    if (sHasAnims || !gAssetsLoaded) {
        return sHasAnims;
    }
    sAnims.surface = FindWolfAnim("wl_swimp");
    sAnims.wait = FindWolfAnim("wl_swimwait");
    sAnims.paddle = FindWolfAnim("wl_swiming");
    sAnims.dash = FindWolfAnim("wl_swimdash");
    sAnims.shake = FindWolfAnim("wl_swaitb");
    sAnims.climb = FindWolfAnim("wl_vjmpcl");
    sAnims.wallGrab = FindWolfAnim("wl_vjmpch");
    sHasAnims = sAnims.surface != WANM_NONE && sAnims.wait != WANM_NONE && sAnims.paddle != WANM_NONE &&
                sAnims.dash != WANM_NONE && sAnims.shake != WANM_NONE && sAnims.climb != WANM_NONE &&
                sAnims.wallGrab != WANM_NONE;
    return sHasAnims;
}

bool CanWolfSwim(void) {
    return LoadSwimAnims();
}

bool IsWolfSwimming(void) {
    return HasProcFlag(WOLF_PROC_FLAG_IN_WATER);
}

f32 GetWolfSwimSway(void) {
    return IsWolfSwimming() ? sSwayOffset : 0.0f;
}

// OoT has one waterbox per column; TP's water check also ignores water lying below the floor.
static void ProbeWater(PlayState* play, Actor* actor) {
    WaterBox* waterBox;
    f32 surface = actor->world.pos.y;
    sHasWater =
        WaterBox_GetSurface1(play, &play->colCtx, actor->world.pos.x, actor->world.pos.z, &surface, &waterBox) &&
        surface > actor->floorHeight;
    sWaterY = sHasWater ? surface : BGCHECK_Y_MIN;
}

// Past Link's own swim depth OoT installs its swim action, so the player wolf starts paddling no deeper than that.
static f32 GetStartDepth(WolfBody* body) {
    f32 depth = TpLength(SWIM_START_HEIGHT);
    if (body->player != NULL) {
        depth = MIN(depth, body->player->ageProperties->unk_2C - 1.0f);
    }
    return depth;
}

static void KeepAboveVanillaSwimDepth(WolfBody* body) {
    if (body->player != NULL) {
        f32 deepest = sWaterY - (body->player->ageProperties->unk_2C - 1.0f);
        body->actor->world.pos.y = MAX(body->actor->world.pos.y, deepest);
    }
}

static bool IsSwimDashAnim(void) {
    return gWolf.anim == sAnims.dash;
}

static f32 GetSwimMaxSpeed(void) {
    return IsDashMode() ? SWIM_MAX_SPEED : SWIM_MAX_SPEED_WEAK;
}

static f32 GetSwimWaitRate(void) {
    return IsDashMode() ? SWIM_IDLE_ANM_SPEED : SWIM_IDLE_ANM_SPEED_WEAK;
}

static f32 GetSwimMoveRate(void) {
    f32 rate = MIN(fabsf(gWolf.speedF) / gWolf.maxSpeed, 1.0f);
    if (IsDashMode()) {
        return SWIM_MOVE_MIN_ANM_SPEED + rate * (SWIM_MOVE_MAX_ANM_SPEED - SWIM_MOVE_MIN_ANM_SPEED);
    }
    return SWIM_MOVE_MIN_ANM_SPEED_WEAK + rate * (SWIM_MOVE_MAX_ANM_SPEED_WEAK - SWIM_MOVE_MIN_ANM_SPEED_WEAK);
}

static void SetLoopAnim(WolfAnim anim, f32 rate, f32 morph) {
    SetAnim(anim, rate, 0.0f, -1.0f, morph);
    gWolf.loop = true;
}

static void HoldSurface(Actor* actor) {
    actor->world.pos.y = sWaterY;
    actor->velocity.y = 0.0f;
    gWolf.gravity = 0.0f;
}

static Vec3f GetForwardPoint(Actor* actor, f32 distance, f32 y) {
    Vec3f point;
    point.x = actor->world.pos.x + Math_SinS(gWolf.shapeYaw) * distance;
    point.y = y;
    point.z = actor->world.pos.z + Math_CosS(gWolf.shapeYaw) * distance;
    return point;
}

static void SpawnSurfaceSplash(PlayState* play, Actor* actor, f32 forward, f32 scale) {
    Vec3f pos = GetForwardPoint(actor, TpLength(forward), sWaterY);
    f32 size = RenderScale() / DEFAULT_RENDER_SCALE;
    EffectSsGSplash_Spawn(play, &pos, NULL, NULL, 0, (s16)(300.0f * scale * size));
    EffectSsGRipple_Spawn(play, &pos, (s16)(100.0f * size), (s16)(500.0f * size), 0);
}

static void SwimOutAfter(void) {
    sIsSurfaced = true;
    sSwayOffset = 0.0f;
    sWallPushTicks = 0.0f;
}

static void StartSwimUp(WolfBody* body) {
    SwitchModuleProc(&kSwimUp);
    sIsSurfaced = true;
    HoldSurface(body->actor);
    SetAnimTp(sAnims.surface, &kSurfacingAnm);
    PlayVoice("WL_OUTOF_WATER");
}

static void StartSwimWait(WolfBody* body, bool isFromAir) {
    f32 morph = IsModuleProc(&kSwimUp) ? 0.0f : SWIM_IDLE_INTERP;
    SwitchModuleProc(&kSwimWait);
    if (isFromAir) {
        PlayVoice("WL_INTO_WATER");
    }
    SetLoopAnim(sAnims.wait, GetSwimWaitRate(), morph);
    if (sIsSurfaced) {
        HoldSurface(body->actor);
    }
    sSwayPhase = 0;
}

static void StartSwimMove(WolfBody* body) {
    SwitchModuleProc(&kSwimMove);
    gWolf.maxSpeed = GetSwimMaxSpeed();
    SetLoopAnim(sAnims.paddle, GetSwimMoveRate(), SWIM_MOVE_INTERP);
    if (sIsSurfaced) {
        HoldSurface(body->actor);
    }
}

// TP's checkSwimAction entry: a plunge from the air sinks first, wading in deeper pops straight to the surface.
static void EnterWater(PlayState* play, WolfBody* body) {
    Actor* actor = body->actor;
    sIsSurfaced = false;
    gWolf.maxSpeed = GetSwimMaxSpeed();
    gWolf.speedF = MIN(gWolf.speedF * SWIM_ENTRY_SPEED_RATE, gWolf.maxSpeed);
    gWolf.dashAttackQueued = false;
    if (IsOnGround(body)) {
        StartSwimUp(body);
        return;
    }
    if (body->player != NULL) {
        Rumble_Request(0.0f, 180, 10, 100);
    }
    actor->world.pos.y += TpLength(SWIM_START_HEIGHT);
    KeepAboveVanillaSwimDepth(body);
    actor->velocity.y = CLAMP(actor->velocity.y * SWIM_ENTRY_SPEED_RATE, TpSpeed(SWIM_MAX_FALL_SPEED), 0.0f);
    SpawnSurfaceSplash(play, actor, 0.0f, 1.0f);
    StartSwimWait(body, true);
}

// TP's checkSwimOutAction: paddling off the water drops him, a floor close under the surface lets him walk out.
static bool LeaveWater(PlayState* play, WolfBody* body, const WolfInput* in) {
    Actor* actor = body->actor;
    if (!sHasWater || actor->world.pos.y > sWaterY + TpLength(AUTO_UP_HEIGHT)) {
        SwimOutAfter();
        gWolf.speedF = MIN(gWolf.speedF, WEAK_JUMP_MAX_SPEED);
        actor->bgCheckFlags &= ~BG_ON_GROUND;
        StartFromCurrentPace(body);
        return true;
    }
    if (sWaterY - actor->floorHeight > TpLength(SWIM_START_HEIGHT - SWIM_SHALLOW_MARGIN)) {
        return false;
    }
    actor->world.pos.y = sWaterY;
    SwimOutAfter();
    NextAction(play, body, in, false);
    return true;
}

static bool IsBusyOutOfWater(void) {
    return IsModuleProc(&kSwimClimbOut) || gWolf.proc == PROC_WOLF_LOCK_ATTACK ||
           gWolf.proc == PROC_WOLF_LOCK_ATTACK_TURN;
}

// Runs before every proc, as TP's execute calls checkSwimAction ahead of the current proc.
static bool CheckSwimAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!LoadSwimAnims()) {
        return false;
    }
    ProbeWater(play, body->actor);
    if (IsWolfSwimming()) {
        return LeaveWater(play, body, in);
    }
    if (IsBusyOutOfWater()) {
        return false;
    }
    f32 depth = sWaterY - body->actor->world.pos.y;
    if (sHasWater && depth > GetStartDepth(body)) {
        EnterWater(play, body);
        return true;
    }
    if (sIsSurfaced) {
        return false;
    }
    SwimOutAfter();
    StartFromCurrentPace(body);
    return true;
}

// TP's setNormalSpeedF: the stick squared caps the speed, the dash stroke always reaches the top.
static void ApproachSwimSpeed(const WolfInput* in, f32 acceleration) {
    f32 limit = IsSwimDashAnim() ? gWolf.maxSpeed : gWolf.maxSpeed * in->stickValue * in->stickValue;
    if (acceleration <= 0.0f || gWolf.speedF > limit) {
        ChaseF(&gWolf.speedF, acceleration <= 0.0f ? 0.0f : limit, SWIM_DECELERATION);
        return;
    }
    gWolf.speedF = MIN(gWolf.speedF + acceleration * TpTicks(), limit);
}

// TP's setSpeedAndAngleSwimWolf: hard turns brake through the cosine of the turn made this tick.
static void UpdateSwimSpeedAndAngle(WolfBody* body, const WolfInput* in) {
    f32 acceleration = 0.0f;
    gWolf.maxSpeed = GetSwimMaxSpeed();
    if (IsInputOn(in)) {
        s16 previousYaw = gWolf.moveYaw;
        AddCalcAngle(&gWolf.moveYaw, in->moveYaw, SWIM_TURN_RATE, SWIM_TURN_MAX, SWIM_TURN_MIN);
        acceleration = in->stickValue * SWIM_ACCELERATION * Math_CosS((s16)(gWolf.moveYaw - previousYaw));
        gWolf.shapeYaw = gWolf.moveYaw;
    }
    if (IsSwimDashAnim()) {
        acceleration = SWIM_ACCELERATION;
    }
    bool isAttention = body->focus != NULL || body->isParallel;
    if (isAttention && IsModuleProc(&kSwimWait)) {
        if (body->focus != NULL) {
            TurnShapeToLockOn(body);
        } else {
            AddCalcAngle(&gWolf.shapeYaw, body->parallelYaw, SWIM_IDLE_TURN_RATE, SWIM_IDLE_TURN_MAX,
                         SWIM_IDLE_TURN_MIN);
        }
        gWolf.moveYaw = gWolf.shapeYaw;
    }
    ApproachSwimSpeed(in, acceleration);
}

// TP's setSwimUpDownOffset: a slow, slightly irregular bob of the drawn body only.
static void UpdateSway(void) {
    f32 step = (Rand_ZeroFloat(0.3f) + 0.85f) * SWIM_SWAY_STEP * TpTicks();
    sSwayPhase = (s16)(sSwayPhase + (s16)step);
    sSwayOffset = TpLength(SWIM_SWAY) * Math_SinS(sSwayPhase);
}

// TP's checkSwimUpAction and the swim branch of posMove: submerged he rises by buoyancy, never through floor or roof.
static bool CheckSwimUp(WolfBody* body) {
    Actor* actor = body->actor;
    if (sIsSurfaced) {
        HoldSurface(actor);
        return false;
    }
    gWolf.gravity = SWIM_BUOYANCY;
    f32 maxRise = TpSpeed(SWIM_MAX_SURFACING_SPEED) - TpAccel(SWIM_BUOYANCY);
    actor->velocity.y = CLAMP(actor->velocity.y, TpSpeed(SWIM_MAX_FALL_SPEED), maxRise);
    if (actor->velocity.y >= 0.0f && sWaterY - actor->world.pos.y < TpLength(SWIM_SURFACING_HEIGHT)) {
        StartSwimUp(body);
        return true;
    }
    f32 lowest = actor->floorHeight + TpLength(SWIM_START_HEIGHT);
    if (actor->world.pos.y < lowest) {
        actor->world.pos.y = lowest;
        actor->velocity.y = MAX(actor->velocity.y, TpSpeed(SWIM_FLOOR_MIN_SPEED));
    } else if (actor->bgCheckFlags & BGCHECKFLAG_CEILING) {
        actor->velocity.y = MIN(actor->velocity.y, TpSpeed(SWIM_ROOF_MAX_SPEED));
    }
    return false;
}

// TP's decideDoStatusSwimWolf: on the surface A is the dash stroke, and the stroke throws up a water pillar.
static void DecideSwimDash(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool canDash = sIsSurfaced && gWolf.dashCooldownTicks <= 0.0f && !IsSwimDashAnim() && IsModuleProc(&kSwimMove);
    if (canDash && in->aPress) {
        gWolf.dashModeTicks = A_DASH_DURATION;
        SetAnimTp(sAnims.dash, &kDashAnm);
    }
    if (!IsSwimDashAnim()) {
        return;
    }
    if (DidFramePass(SWIM_DASH_VOICE_FRAME)) {
        PlayVoice("WL_V_DASH");
    }
    if (DidFramePass(SWIM_DASH_PILLAR_FRAME)) {
        SpawnSurfaceSplash(play, body->actor, SWIM_DASH_PILLAR_DISTANCE, 0.75f);
        PlayVoice("WL_SWIM_DASH");
    }
}

static void UpdateSwimUp(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, SWIM_DECELERATION);
    if (IsAnimDone()) {
        StartSwimWait(body, false);
    } else if (IsInputOn(in) && gWolf.frame > kSurfacingAnm.cancel) {
        StartSwimMove(body);
    } else {
        HoldSurface(body->actor);
    }
}

static void UpdateSwimWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    UpdateSwimSpeedAndAngle(body, in);
    UpdateSway();
    gWolf.rate = GetSwimWaitRate();
    if (DidFramePass(SWIM_WAIT_VOICE_FRAME)) {
        PlayVoice("WL_V_BREATH_WAIT");
    }
    if (CheckSwimUp(body)) {
        return;
    }
    if (IsInputOn(in)) {
        StartSwimMove(body);
    }
}

static bool TestWallLine(PlayState* play, Vec3f* from, Vec3f* to, Vec3f* hit, CollisionPoly** poly) {
    s32 bgId;
    return BgCheck_EntityLineTest1(&play->colCtx, from, to, hit, poly, true, false, false, true, &bgId);
}

static f32 FindFloor(PlayState* play, Vec3f* from, CollisionPoly** poly) {
    s32 bgId;
    return BgCheck_EntityRaycastFloor3(&play->colCtx, poly, &bgId, from);
}

static bool IsGroundPoly(CollisionPoly* poly) {
    return poly != NULL && COLPOLY_GET_NORMAL(poly->normal.y) >= GROUND_MIN_NORMAL_Y;
}

static Vec3f GetWallNormal(CollisionPoly* poly) {
    Vec3f normal = { COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y),
                     COLPOLY_GET_NORMAL(poly->normal.z) };
    return normal;
}

// The near-vertical wall the wolf paddles into, tried at each of his three wall circle heights.
static CollisionPoly* FindFrontWall(PlayState* play, Actor* actor, Vec3f* hit) {
    static const f32 kWallHeights[3] = { -50.0f, -25.0f, 0.0f };
    for (s32 i = 0; i < ARRAY_COUNT(kWallHeights); i++) {
        f32 y = actor->world.pos.y + TpLength(kWallHeights[i]);
        Vec3f from = GetForwardPoint(actor, 0.0f, y);
        Vec3f to = GetForwardPoint(actor, TpLength(WALL_REACH_EXTRA + SWIM_WALL_RADIUS), y);
        CollisionPoly* poly = NULL;
        if (TestWallLine(play, &from, &to, hit, &poly) && poly != NULL) {
            return poly;
        }
    }
    return NULL;
}

// A wall going on above the climb height, or a low roof, leaves nowhere to climb to.
static bool IsClimbBlocked(PlayState* play, Actor* actor) {
    f32 top = actor->world.pos.y + TpLength(WALL_HANG_CLIMB_HEIGHT + 0.01f);
    Vec3f from = GetForwardPoint(actor, 0.0f, top);
    Vec3f to = GetForwardPoint(actor, TpLength(LEDGE_REACH_EXTRA + SWIM_WALL_RADIUS), top);
    Vec3f hit;
    CollisionPoly* poly = NULL;
    if (TestWallLine(play, &from, &to, &hit, &poly) && poly != NULL) {
        Vec3f normal = GetWallNormal(poly);
        hit.x += TpLength(WALL_REACH_EXTRA) * normal.x;
        hit.z += TpLength(WALL_REACH_EXTRA) * normal.z;
        CollisionPoly* floor = NULL;
        f32 floorY = FindFloor(play, &hit, &floor);
        if (!(floorY > actor->world.pos.y + TpLength(AUTO_UP_HEIGHT) && IsGroundPoly(floor))) {
            return true;
        }
    }
    CollisionPoly* roof = NULL;
    s32 roofBgId;
    f32 roofY;
    return BgCheck_EntityCheckCeiling(&play->colCtx, &roofY, &actor->world.pos,
                                      TpLength(WALL_HANG_CLIMB_HEIGHT + LEDGE_GROUND_LIFT), &roof, &roofBgId, actor);
}

// TP's setFrontWallType in swim mode (wall type 7): a ledge top within 37.5 of the surface, either side.
static bool FindSwimLedge(PlayState* play, Actor* actor, SwimLedge* ledge) {
    Vec3f wallHit;
    CollisionPoly* wall = FindFrontWall(play, actor, &wallHit);
    if (wall == NULL) {
        return false;
    }
    Vec3f normal = GetWallNormal(wall);
    if (fabsf(normal.y) > WALL_MAX_NORMAL_Y) {
        return false;
    }
    s16 wallYaw = Math_Atan2S(normal.z, normal.x);
    if (AngleDistance(wallYaw, (s16)(gWolf.shapeYaw + 0x8000)) > WALL_FACING_LIMIT || IsClimbBlocked(play, actor)) {
        return false;
    }
    f32 probeY = actor->world.pos.y + TpLength(WALL_HANG_CLIMB_HEIGHT + 0.01f);
    Vec3f inner = { wallHit.x - TpLength(LEDGE_INNER_PROBE) * normal.x, probeY,
                    wallHit.z - TpLength(LEDGE_INNER_PROBE) * normal.z };
    Vec3f edge = { wallHit.x - TpLength(LEDGE_EDGE_PROBE) * normal.x, probeY,
                   wallHit.z - TpLength(LEDGE_EDGE_PROBE) * normal.z };
    CollisionPoly* innerFloor = NULL;
    CollisionPoly* edgeFloor = NULL;
    f32 innerY = FindFloor(play, &inner, &innerFloor);
    edge.y = FindFloor(play, &edge, &edgeFloor);
    if (edge.y <= BGCHECK_Y_MIN || fabsf(innerY - edge.y) >= TpLength(AUTO_UP_HEIGHT) || !IsGroundPoly(edgeFloor)) {
        return false;
    }
    Vec3f clearFrom = { edge.x + TpLength(LEDGE_CLEAR_BACK) * normal.x, edge.y + TpLength(AUTO_UP_HEIGHT),
                        edge.z + TpLength(LEDGE_CLEAR_BACK) * normal.z };
    Vec3f clearTo = { edge.x - TpLength(LEDGE_CLEAR_DEPTH) * normal.x, clearFrom.y,
                      edge.z - TpLength(LEDGE_CLEAR_DEPTH) * normal.z };
    Vec3f clearHit;
    CollisionPoly* blocker = NULL;
    if (TestWallLine(play, &clearFrom, &clearTo, &clearHit, &blocker)) {
        return false;
    }
    f32 rise = edge.y - actor->world.pos.y;
    if (rise > TpLength(SWIM_CLIMB_HEIGHT + 0.01f) || rise < TpLength(SWIM_CLIMB_BELOW_SURFACE)) {
        return false;
    }
    ledge->edge = edge;
    ledge->wallYaw = wallYaw;
    return true;
}

static f32 GetRootY(Actor* actor) {
    Vec3f root;
    return GetJointWorldPos(actor, ROOT_JOINT, &root) ? root.y : actor->world.pos.y;
}

// TP's procWolfHangWallCatchInit(7): the wolf grabs the edge facing the wall, standing on the ground just past it.
static bool StartSwimClimbOut(PlayState* play, WolfBody* body) {
    Actor* actor = body->actor;
    Vec3f stand = { sLedge.edge.x - TpLength(LEDGE_EDGE_PROBE) * Math_SinS(sLedge.wallYaw),
                    sLedge.edge.y + TpLength(LEDGE_GROUND_LIFT),
                    sLedge.edge.z - TpLength(LEDGE_EDGE_PROBE) * Math_CosS(sLedge.wallYaw) };
    if (Math_Vec3f_DistXZ(&sLedge.edge, &actor->world.pos) > TpLength(LEDGE_MAX_REACH)) {
        return false;
    }
    CollisionPoly* floor = NULL;
    stand.y = FindFloor(play, &stand, &floor);
    if (fabsf(stand.y - sLedge.edge.y) > TpLength(AUTO_UP_HEIGHT)) {
        return false;
    }
    SwimOutAfter();
    SwitchModuleProc(&kSwimClimbOut);
    FaceYaw((s16)(sLedge.wallYaw + 0x8000));
    actor->world.pos = stand;
    actor->velocity.y = 0.0f;
    gWolf.speedF = 0.0f;
    gWolf.gravity = 0.0f;
    sIsClimbing = false;
    sIsClimbFromWater = true;
    SetAnimTp(sAnims.wallGrab, &kWallGrabAnm);
    sClimbRootY = GetRootY(actor);
    return true;
}

// TP's checkFrontWallTypeAction: the ledge must be pushed into, stick forward, for a few ticks.
static bool TryClimbOut(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool isPushingForward = IsInputOn(in) && GetCutDirection(in) == DIR_FORWARD;
    if (!sIsSurfaced || !isPushingForward || !FindSwimLedge(play, body->actor, &sLedge)) {
        sWallPushTicks = 0.0f;
        return false;
    }
    sWallPushTicks += TpTicks();
    if (sWallPushTicks <= GRAB_INPUT_TIME) {
        return false;
    }
    sWallPushTicks = 0.0f;
    return StartSwimClimbOut(play, body);
}

static void UpdateSwimMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    UpdateSwimSpeedAndAngle(body, in);
    if (!IsSwimDashAnim()) {
        gWolf.rate = GetSwimMoveRate();
        if (DidFramePass(SWIM_MOVE_VOICE_FRAME)) {
            PlayVoice("WL_V_BREATH_WALK");
            PlayVoice("WL_SWIM");
        }
    }
    if (CheckSwimUp(body)) {
        return;
    }
    DecideSwimDash(play, body, in);
    if (IsSwimDashAnim() && IsAnimDone()) {
        SetLoopAnim(sAnims.paddle, GetSwimMoveRate(), SWIM_MOVE_INTERP);
        gWolf.dashCooldownTicks = A_DASH_COOLDOWN;
    }
    if (TryClimbOut(play, body, in)) {
        return;
    }
    if (!IsInputOn(in) && !IsSwimDashAnim()) {
        StartSwimWait(body, false);
    }
}

static void StartSwimEndWait(void) {
    SwitchModuleProc(&kSwimEndWait);
    SetAnimTp(sAnims.shake, &kShakeAnm);
    gWolf.cancelFrame = kShakeAnm.cancel;
    for (s32 i = 0; i < DRIP_JOINT_COUNT; i++) {
        sDripTicks[i] = 0.0f;
    }
}

// TP's changeWolfHangEndProc: while still hanging, A lets go and drops him back.
static bool TryDropFromHang(WolfBody* body, const WolfInput* in) {
    if (!in->aPress || in->blocked) {
        return false;
    }
    Actor* actor = body->actor;
    actor->world.pos.x -= Math_SinS(gWolf.shapeYaw) * TpLength(HANG_DROP_BACK);
    actor->world.pos.z -= Math_CosS(gWolf.shapeYaw) * TpLength(HANG_DROP_BACK);
    actor->bgCheckFlags &= ~BG_ON_GROUND;
    StartFromCurrentPace(body);
    return true;
}

static void FinishClimb(PlayState* play, WolfBody* body, const WolfInput* in) {
    NextAction(play, body, in, false);
    if (gWolf.proc == PROC_WOLF_WAIT && sIsClimbFromWater) {
        StartSwimEndWait();
    }
}

// TP's procWolfHangWallCatch: hold the edge, then scramble up; the sound marks the body leaving the water.
static void UpdateSwimClimbOut(PlayState* play, WolfBody* body, const WolfInput* in) {
    Actor* actor = body->actor;
    actor->velocity.y = 0.0f;
    gWolf.gravity = 0.0f;
    bool canDrop = !sIsClimbing || gWolf.frame < CLIMB_NO_DROP_FRAME;
    if (canDrop && TryDropFromHang(body, in)) {
        return;
    }
    f32 rootY = GetRootY(actor);
    if (sClimbRootY < sWaterY && rootY >= sWaterY) {
        PlayVoice("WL_OUTOF_WATER");
    }
    sClimbRootY = rootY;
    if (IsAnimDone()) {
        if (!sIsClimbing) {
            SetAnim(sAnims.climb, kClimbAnm.speed, CLIMB_START_FRAME, kClimbAnm.end, CLIMB_INTERP);
            sIsClimbing = true;
            return;
        }
        FinishClimb(play, body, in);
        return;
    }
    if (sIsClimbing && gWolf.frame > kClimbAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

// TP's procWolfSwimEndWait: the wet-dog shake; past its cancel frame the stick takes over.
static void UpdateSwimEndWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (DidFramePass(SHAKE_SOUND_FRAME)) {
        PlayVoice("WOLF_WIPE_OFF_WATER");
    }
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kShakeAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

// TP's setWolfSwimEndEffect: spray flung from the neck while the shake is strongest.
static void SpawnShakeSpray(PlayState* play, Actor* actor) {
    Vec3f neck;
    bool isShaking = gWolf.frame >= SHAKE_SOUND_FRAME && gWolf.frame <= SHAKE_SPRAY_END_FRAME;
    if (!isShaking || (sEffectFrame % 2) != 0 || !GetJointWorldPos(actor, NECK_BONE, &neck)) {
        return;
    }
    f32 size = RenderScale() / DEFAULT_RENDER_SCALE;
    for (s32 i = 0; i < 2; i++) {
        Vec3f velocity = { Rand_CenteredFloat(4.0f) * size, (2.0f + Rand_ZeroFloat(2.0f)) * size,
                           Rand_CenteredFloat(4.0f) * size };
        Vec3f accel = { 0.0f, -0.6f * size, 0.0f };
        Color_RGBA8 prim = { 255, 255, 255, 255 };
        Color_RGBA8 env = { 150, 200, 255, 255 };
        EffectSsDtBubble_SpawnCustomColor(play, &neck, &velocity, &accel, &prim, &env, (s16)(30.0f * size), 15, 1);
    }
}

// TP's setWaterDropEffect: each backbone joint drips for 150 ticks after it leaves the water.
static void UpdateDrips(PlayState* play, Actor* actor) {
    for (s32 i = 0; i < DRIP_JOINT_COUNT; i++) {
        Vec3f joint;
        if (!GetJointWorldPos(actor, kDripJoints[i], &joint)) {
            continue;
        }
        bool isSubmerged = sHasWater && joint.y < sWaterY - TpLength(DRIP_SUBMERGED_MARGIN);
        if (isSubmerged) {
            sDripTicks[i] = -1.0f;
            continue;
        }
        if (sDripTicks[i] < 0.0f) {
            sDripTicks[i] = DRIP_TIME;
        }
        if (sDripTicks[i] <= 0.0f) {
            continue;
        }
        sDripTicks[i] = MAX(0.0f, sDripTicks[i] - TpTicks());
        if ((sEffectFrame + i * (DRIP_INTERVAL / 2)) % DRIP_INTERVAL == 0) {
            Vec3f velocity = { 0.0f, 0.0f, 0.0f };
            Vec3f accel = { 0.0f, -0.4f, 0.0f };
            Color_RGBA8 prim = { 255, 255, 255, 255 };
            Color_RGBA8 env = { 150, 200, 255, 255 };
            EffectSsDtBubble_SpawnCustomColor(play, &joint, &velocity, &accel, &prim, &env, 20, 12, 1);
        }
    }
}

// TP's surface wake (ZI_J_HIKINAMI_A) ahead of a fast swimmer.
static void SpawnWake(PlayState* play, Actor* actor) {
    if (!sIsSurfaced || gWolf.speedF <= SWIM_WAKE_MIN_SPEED || (sEffectFrame % SWIM_WAKE_INTERVAL) != 0) {
        return;
    }
    Vec3f pos = GetForwardPoint(actor, TpLength(SWIM_WAKE_DISTANCE), sWaterY);
    f32 size = RenderScale() / DEFAULT_RENDER_SCALE;
    EffectSsGRipple_Spawn(play, &pos, (s16)(60.0f * size), (s16)(400.0f * size), 0);
}

// TP restarts the room when the floor under the water is a void; OoT's matching respawn is the void-out.
static void CheckVoidBelowWater(PlayState* play, WolfBody* body) {
    Actor* actor = body->actor;
    bool hasNoFloor = actor->floorPoly == NULL || actor->floorHeight <= BGCHECK_Y_MIN;
    u32 property = hasNoFloor ? 0 : func_80041EA4(&play->colCtx, actor->floorPoly, actor->floorBgId);
    bool isVoid = hasNoFloor || property == FLOOR_PROPERTY_5 || property == FLOOR_PROPERTY_12;
    if (!isVoid || play->transitionTrigger != TRANS_TRIGGER_OFF) {
        return;
    }
    if (body->player == NULL) {
        actor->world.pos = GET_PLAYER(play)->actor.world.pos;
        return;
    }
    PlayVoice("WL_V_FALL_TO_RESTART");
    Sfx_PlaySfxCentered(NA_SE_OC_ABYSS);
    Play_TriggerVoidOut(play);
}

// OoT's systems (camera, doors, wallmasters) read IN_WATER; vanilla's own swim check is kept from seeing it.
static void UpdatePlayerWaterState(Player* player, bool isSwimming) {
    if (!isSwimming) {
        if (sOwnsWaterFlag) {
            player->stateFlags1 &= ~PLAYER_STATE1_IN_WATER;
        }
        sOwnsWaterFlag = false;
        return;
    }
    player->stateFlags1 |= PLAYER_STATE1_IN_WATER;
    player->stateFlags2 &= ~(PLAYER_STATE2_UNDERWATER | PLAYER_STATE2_DIVING);
    player->fallStartHeight = (s16)player->actor.world.pos.y;
    player->fallDistance = 0;
    player->underwaterTimer = 0;
    sOwnsWaterFlag = true;
}

static void FinishSwimFrame(PlayState* play, WolfBody* body) {
    if (!sHasAnims) {
        return;
    }
    sEffectFrame++;
    bool isSwimming = IsWolfSwimming();
    if (body->player != NULL) {
        UpdatePlayerWaterState(body->player, isSwimming && gWolf.ownsPlayer);
    }
    UpdateDrips(play, body->actor);
    if (IsModuleProc(&kSwimEndWait)) {
        SpawnShakeSpray(play, body->actor);
    }
    if (!isSwimming) {
        return;
    }
    SpawnWake(play, body->actor);
    CheckVoidBelowWater(play, body);
}

// Runs before Player_UpdateCommon: func_8083D53C would read a surfaced IN_WATER as climbing out and take Link over.
static void HideWaterFromVanillaSwim(Player* player, Input* input) {
    if (!sOwnsWaterFlag || gPlayState == NULL || player != GET_PLAYER(gPlayState)) {
        return;
    }
    if (gSaveContext.health > 0) {
        player->stateFlags1 &= ~PLAYER_STATE1_IN_WATER;
        return;
    }
    // At 0 HP the wolf sinks just past Link's float depth so vanilla runs its in-water death.
    player->actor.world.pos.y = sWaterY - (player->ageProperties->unk_24 + 1.0f);
}

// A plunge fast enough to pass Link's swim depth in one frame would hand Link to vanilla before the wolf sees water.
void LimitWolfWaterPlunge(Player* player) {
    if (IsWolfSwimming() || !sHasAnims || gPlayState == NULL) {
        return;
    }
    Actor* actor = &player->actor;
    WaterBox* waterBox;
    f32 surface = actor->world.pos.y;
    if (!WaterBox_GetSurface1(gPlayState, &gPlayState->colCtx, actor->world.pos.x, actor->world.pos.z, &surface,
                              &waterBox)) {
        return;
    }
    f32 deepest = surface - (player->ageProperties->unk_2C - 1.0f);
    f32 nextY = actor->world.pos.y + MAX(actor->velocity.y + actor->gravity, actor->minVelocityY);
    if (actor->world.pos.y > deepest && nextY < deepest && deepest > actor->floorHeight) {
        actor->velocity.y = deepest - actor->world.pos.y - actor->gravity;
    }
}

static void ResetSwimState(int16_t sceneNum) {
    sIsSurfaced = true;
    sHasWater = false;
    sSwayOffset = 0.0f;
    sWallPushTicks = 0.0f;
    sOwnsWaterFlag = false;
    for (s32 i = 0; i < DRIP_JOINT_COUNT; i++) {
        sDripTicks[i] = 0.0f;
    }
}

void InitWolfSwim(void) {
    RegisterWolfPreStepHook(CheckSwimAction);
    RegisterWolfFrameHook(FinishSwimFrame);
    SOH_REGISTER_HOOK(gApi, OnPlayerFilterInput, HideWaterFromVanillaSwim);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ResetSwimState);
}
