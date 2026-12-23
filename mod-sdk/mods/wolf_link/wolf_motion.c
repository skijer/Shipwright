#include "wolf_internal.h"
#include "wolf_damage.h"
#include "wolf_skills.h"

static WolfActionHook sActionHooks[MAX_ACTION_HOOKS];
static s32 sActionHookCount;
static WolfActionHook sPreStepHooks[MAX_ACTION_HOOKS];
static s32 sPreStepHookCount;
static WolfFrameHook sFrameHooks[MAX_ACTION_HOOKS];
static s32 sFrameHookCount;

static bool TryHooks(WolfActionHook* hooks, s32 count, PlayState* play, WolfBody* body, const WolfInput* in);

static WolfDir GetDirection(s16 angle);
static bool IsAttention(WolfBody* body);
static s16 GetTargetYaw(WolfBody* body);
static bool IsShapeReversed(void);
static bool EnterProc(WolfProc proc);
static void UpdateMaxSpeed(WolfBody* body);
static void ApproachSpeed(WolfBody* body, const WolfInput* in, f32 acceleration, f32 deceleration);
static f32 GetStickAngleDistanceRate(const WolfInput* in);
static void TurnShapeToMove(s16 turnRate, s16 turnMax, s16 turnMin);
static void UpdateSpeedAndAngle(WolfBody* body, const WolfInput* in);
static bool IsAtnMoveBack(s16 angle);
static void SetIdleBlendAnim(WolfBody* body, f32 rate, f32 idleToWalk, f32 walkSpeed, f32 idleSpeed, f32 morph);
static void SetBlendAtnMoveAnim(WolfBody* body, f32 morph);
static bool StartWait(WolfBody* body);
static bool StartMove(WolfBody* body);
static bool StartAtnMove(WolfBody* body, const WolfInput* in);
static void StartSlip(void);
static void StartSlipTurn(void);
static void StartSlipTurnLand(void);
static void StartAutoJump(WolfBody* body);
static bool StartFall(WolfBody* body, bool isDropping, f32 morph);
static void StartLand(PlayState* play, WolfBody* body);
static void LeaveGround(WolfBody* body, const WolfInput* in);
static void StartDash(void);
static bool TryButtonAction(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateMove(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateAtnMove(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlip(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlipTurn(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSlipTurnLand(PlayState* play, WolfBody* body, const WolfInput* in);
static bool UpdateFallAnim(WolfBody* body);
static void UpdateAutoJump(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateFall(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateLand(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDash(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDamage(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateProc(PlayState* play, WolfBody* body, const WolfInput* in);
static bool IsGroundedProc(WolfProc proc);
static bool FollowFloorDown(Actor* actor);

// daAlinkHIO_wlMove_c0: the A-dash, the dash mode it leaves behind, and the slip turn.
static const TpAnm kSlipAnm = { 14, 1.0f, 0, 3, 15 };

static const TpAnm kReverseAnm = { 14, 1.0f, 0, 3, 12 };

static const TpAnm kADashAnm = { 8, 1.0f, 0, 1, 20 };

// daAlinkHIO_wlAutoJump_c0 and daAlinkHIO_wlDamFall_c0: leaving a ledge, falling and landing.
static const TpAnm kAutoJumpAnm = { 3, 1.2f, 1, 2, 4 };

static const TpAnm kAutoLandAnm = { 24, 1.0f, 1, 2, 2 };

static const TpAnm kAutoClimbAnm = { 5, 0.5f, 2, 5, 7 };

static const TpAnm kLandDamageAnm = { 11, 1.0f, 0, 3, 12 };

bool IsOnGround(WolfBody* body) {
    return (body->actor->bgCheckFlags & BG_ON_GROUND) != 0;
}

bool IsDashMode(void) {
    return gWolf.dashModeTicks > 0.0f;
}

bool IsInputOn(const WolfInput* in) {
    return in->stickValue > INPUT_ON_VALUE;
}

bool IsStopped(void) {
    return fabsf(gWolf.speedF) < ZERO_SPEED;
}

static WolfDir GetDirection(s16 angle) {
    if (ABS(angle) > 0x6000) {
        return DIR_BACKWARD;
    }
    if (angle >= 0x2000) {
        return DIR_LEFT;
    }
    if (angle <= -0x2000) {
        return DIR_RIGHT;
    }
    return DIR_FORWARD;
}

WolfDir GetCutDirection(const WolfInput* in) {
    if (!IsInputOn(in)) {
        return DIR_NONE;
    }
    return GetDirection((s16)(in->moveYaw - gWolf.shapeYaw));
}

static bool IsAttention(WolfBody* body) {
    return body->focus != NULL || body->isParallel;
}

static s16 GetTargetYaw(WolfBody* body) {
    if (body->focus != NULL) {
        return Math_Vec3f_Yaw(&body->actor->world.pos, &body->focus->world.pos);
    }
    return body->parallelYaw;
}

void FaceYaw(s16 yaw) {
    gWolf.shapeYaw = yaw;
    gWolf.moveYaw = yaw;
}

void FaceLockOn(WolfBody* body) {
    if (body->focus != NULL) {
        FaceYaw(GetTargetYaw(body));
    }
}

void TurnShapeToLockOn(WolfBody* body) {
    if (body->focus != NULL) {
        gWolf.shapeYaw = GetTargetYaw(body);
    }
}

bool IsFreeProc(WolfProc proc) {
    if (proc == PROC_WOLF_MODULE) {
        return HasProcFlag(WOLF_PROC_FLAG_FREE);
    }
    return proc == PROC_WOLF_WAIT || proc == PROC_WOLF_MOVE || proc == PROC_WOLF_ATN_MOVE;
}

static bool IsShapeReversed(void) {
    return gWolf.proc == PROC_WOLF_SLIP_TURN_LAND || (gWolf.proc == PROC_WOLF_LOCK_ATTACK_TURN && gWolf.isLockTurnBack);
}

// TP's commonProcInit: a proc that drew the wolf facing back hands over a turned shape and pose.
void SwitchProc(WolfProc proc) {
    if (IsShapeReversed()) {
        SkinnedModel_RotateRoot(&gWolfModel, (s16)-0x8000);
        gWolf.shapeYaw = (s16)(gWolf.shapeYaw + 0x8000);
        gWolf.moveYaw = gWolf.shapeYaw;
    }
    gWolf.rootOverride = false;
    gWolf.attackActive = false;
    gWolf.gravity = TP_WOLF_GRAVITY;
    gWolf.proc = proc;
    gWolf.moduleProc = NULL;
}

static bool EnterProc(WolfProc proc) {
    if (gWolf.proc == proc) {
        return false;
    }
    SwitchProc(proc);
    return true;
}

static void UpdateMaxSpeed(WolfBody* body) {
    bool isBacking = gWolf.atnDir == DIR_BACKWARD;
    if (body->focus != NULL) {
        gWolf.maxSpeed = isBacking ? ATN_REAR_MAX_SPEED : ATN_MAX_SPEED;
    } else if (IsAttention(body)) {
        gWolf.maxSpeed = isBacking ? ATN_REAR_MAX_SPEED : GAZE_MAX_SPEED;
    } else if (IsDashMode()) {
        gWolf.maxSpeed = A_DASH_MAX_SPEED;
    } else {
        gWolf.maxSpeed = NOP_MAX_SPEED;
    }
}

// TP's setNormalSpeedF: the stick squared caps the speed, and running into a wall caps it further.
static void ApproachSpeed(WolfBody* body, const WolfInput* in, f32 acceleration, f32 deceleration) {
    f32 maxSpeed = in->stickValue * gWolf.maxSpeed * in->stickValue;
    if (body->actor->bgCheckFlags & BG_TOUCHING_WALL) {
        s32 intoWall = AngleDistance((s16)(gWolf.moveYaw + 0x8000), body->actor->wallYaw);
        if (intoWall < 0x400) {
            maxSpeed = 0.0f;
        } else if (intoWall < 0x4000) {
            maxSpeed *= 1.0f - Math_CosS((s16)intoWall);
        }
    }
    if (maxSpeed < gWolf.speedF || maxSpeed == 0.0f) {
        ChaseF(&gWolf.speedF, maxSpeed, deceleration);
    } else if (acceleration != 0.0f) {
        gWolf.speedF = MIN(gWolf.speedF + acceleration * TpTicks(), maxSpeed);
    } else {
        ChaseF(&gWolf.speedF, 0.0f, deceleration);
    }
}

static f32 GetStickAngleDistanceRate(const WolfInput* in) {
    if (AngleDistance(gWolf.prevStickYaw, in->stickYaw) <= 0x1000) {
        return 1.0f;
    }
    f32 rate = Math_CosS((s16)(in->moveYaw - gWolf.moveYaw));
    if (gWolf.speedF > 0.5f * gWolf.maxSpeed) {
        return MAX(rate, 0.7f);
    }
    return MAX(rate, 0.0f);
}

// TP's shape catches the move angle with twice the turn speed, and snaps to it once the two cross.
static void TurnShapeToMove(s16 turnRate, s16 turnMax, s16 turnMin) {
    s16 previousShape = gWolf.shapeYaw;
    s16 target = IsShapeReversed() ? (s16)(gWolf.moveYaw + 0x8000) : gWolf.moveYaw;
    AddCalcAngle(&gWolf.shapeYaw, target, turnRate, (s16)(turnMax * 2), (s16)(turnMin * 2));
    s32 crossing = (s16)(previousShape - gWolf.moveYaw) * (s16)(gWolf.shapeYaw - gWolf.moveYaw);
    if (crossing <= 0 && crossing >= -0x1000000) {
        gWolf.shapeYaw = gWolf.moveYaw;
    }
}

// TP's setSpeedAndAngleWolf; a full reversal at speed is left untouched, for NextAction to turn into a slip.
static void UpdateSpeedAndAngle(WolfBody* body, const WolfInput* in) {
    bool isDash = IsDashMode();
    s16 turnRate = isDash ? DASH_TURN_RATE : NOP_TURN_RATE;
    s16 turnMax = isDash ? DASH_TURN_MAX : NOP_TURN_MAX;
    s16 turnMin = isDash ? DASH_TURN_MIN : NOP_TURN_MIN;
    f32 acceleration = isDash ? A_DASH_ACCELERATION : NOP_ACCELERATION;
    f32 deceleration = isDash ? DASH_DECELERATION : NOP_DECELERATION;
    f32 speed = 0.0f;

    if (IsInputOn(in)) {
        f32 stickSquared = in->stickValue * in->stickValue;
        f32 speedRate = gWolf.speedF / gWolf.maxSpeed;
        bool isStill = gWolf.proc == PROC_WOLF_WAIT || gWolf.speedF < ZERO_SPEED;
        bool isReversing = false;
        if (AngleDistance(in->moveYaw, gWolf.moveYaw) > REVERSE_INPUT_ANGLE &&
            (!isStill || in->stickValue > FULL_STICK_VALUE)) {
            if (gWolf.proc == PROC_WOLF_MOVE && !isStill && speedRate > SLIP_START_RATE) {
                return;
            }
            AddCalcAngle(&gWolf.moveYaw, in->moveYaw, turnRate, turnMax, turnMin);
            isReversing = gWolf.proc == PROC_WOLF_MOVE && speedRate > 0.6f;
        } else {
            s16 maxStep = (s16)MAX(turnMax * stickSquared, 10.0f);
            s16 minStep = (s16)MAX(turnMin * stickSquared, 1.0f);
            AddCalcAngle(&gWolf.moveYaw, in->moveYaw, turnRate, maxStep, minStep);
        }
        f32 deadzone = (1.0f - fabsf(gWolf.speedF / gWolf.maxSpeed)) * 0.3f;
        if (!isReversing && in->stickValue > deadzone) {
            speed = GetStickAngleDistanceRate(in) * acceleration * stickSquared;
        }
        TurnShapeToMove(turnRate, turnMax, turnMin);
    } else if (IsAttention(body) && gWolf.proc == PROC_WOLF_WAIT) {
        AddCalcAngle(&gWolf.shapeYaw, GetTargetYaw(body), ATN_TURN_TO_TARGET_RATE, ATN_TURN_TO_TARGET_MAX,
                     ATN_TURN_TO_TARGET_MIN);
        gWolf.moveYaw = gWolf.shapeYaw;
    }
    ApproachSpeed(body, in, speed, deceleration);
}

static bool IsAtnMoveBack(s16 angle) {
    f32 cos = Math_CosS(angle);
    return gWolf.atnDir == DIR_BACKWARD ? cos < -0.1736481785774231f : cos < -0.3826834261417389f;
}

// TP's setWolfAtnMoveDirection: whether the stick walks the wolf on or backs it away from what it watches.
void UpdateAtnDirection(WolfBody* body, const WolfInput* in) {
    if (!IsAttention(body)) {
        gWolf.atnDir = DIR_FORWARD;
        return;
    }
    if (gWolf.proc == PROC_WOLF_ATN_MOVE && IsStopped()) {
        gWolf.moveYaw = IsInputOn(in) ? in->moveYaw : gWolf.shapeYaw;
    }
    s16 relative = (s16)(in->moveYaw - GetTargetYaw(body));
    if (IsInputOn(in)) {
        gWolf.atnDir = IsAtnMoveBack(relative) ? DIR_BACKWARD : GetDirection(relative);
        return;
    }
    if (gWolf.atnDir == DIR_BACKWARD) {
        gWolf.moveYaw = (s16)(gWolf.moveYaw + 0x8000);
        gWolf.speedF = -gWolf.speedF;
    }
    gWolf.atnDir = DIR_FORWARD;
}

// TP's setSpeedAndAngleWolfAtn: the wolf runs where the stick points, backing off with its face to the target.
void UpdateSpeedAndAngleAtn(WolfBody* body, const WolfInput* in) {
    bool isBacking = gWolf.atnDir == DIR_BACKWARD;
    f32 acceleration = isBacking ? ATN_REAR_ACCELERATION : ATN_ACCELERATION;
    f32 deceleration = isBacking ? ATN_REAR_DECELERATION : ATN_DECELERATION;
    f32 speed = 0.0f;

    if (IsInputOn(in)) {
        bool isAlongTarget = gWolf.atnDir == DIR_FORWARD || gWolf.atnDir == DIR_BACKWARD;
        if (GetDirection((s16)(in->moveYaw - gWolf.moveYaw)) == DIR_BACKWARD && isAlongTarget) {
            gWolf.moveYaw = (s16)(gWolf.moveYaw + 0x8000);
            gWolf.speedF = -gWolf.speedF;
            gWolf.atnDir = IsAtnMoveBack((s16)(gWolf.moveYaw - gWolf.shapeYaw)) ? DIR_BACKWARD : DIR_FORWARD;
        }
        s16 previousYaw = gWolf.moveYaw;
        AddCalcAngle(&gWolf.moveYaw, in->moveYaw, ATN_TURN_RATE, ATN_TURN_MAX, ATN_TURN_MIN);
        speed = acceleration * in->stickValue * Math_CosS((s16)(gWolf.moveYaw - previousYaw));
    } else if (IsStopped()) {
        if (gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_ATN_MOVE) {
            AddCalcAngle(&gWolf.shapeYaw, GetTargetYaw(body), ATN_TURN_TO_TARGET_RATE, ATN_TURN_TO_TARGET_MAX,
                         ATN_TURN_TO_TARGET_MIN);
        }
        gWolf.moveYaw = gWolf.atnDir == DIR_BACKWARD ? (s16)(gWolf.shapeYaw + 0x8000) : gWolf.shapeYaw;
    }
    s16 shapeTarget = gWolf.atnDir == DIR_BACKWARD ? (s16)(gWolf.moveYaw + 0x8000) : gWolf.moveYaw;
    AddCalcAngle(&gWolf.shapeYaw, shapeTarget, ATN_TURN_RATE, ATN_TURN_MAX * 2, ATN_TURN_MIN * 2);
    ApproachSpeed(body, in, speed, deceleration);
}

static void SetIdleBlendAnim(WolfBody* body, f32 rate, f32 idleToWalk, f32 walkSpeed, f32 idleSpeed, f32 morph) {
    WolfAnim idle = WANM_WAIT;
    bool isAttention = IsAttention(body);
    if (gWolf.proc == PROC_WOLF_WAIT) {
        s16 turn = (s16)(gWolf.shapeYaw - gWolf.prevShapeYaw);
        if (turn != 0 && !isAttention) {
            f32 idleWeight = MIN(0.65f + 0.001f * ABS(turn), 1.0f);
            SetDoubleAnim(1.0f - idleWeight, walkSpeed, idleSpeed, WANM_WALK_A, WANM_WAIT, morph);
            return;
        }
        if (isAttention) {
            idle = WANM_ATN;
            idleSpeed = GAZE_IDLE_ANM_SPEED;
        }
    }
    SetDoubleAnim(rate / idleToWalk, idleSpeed, walkSpeed, idle, WANM_WALK_A, morph);
}

// TP's setBlendWolfMoveAnime: idle, walk, jog and run blend by the share of top speed.
void SetBlendMoveAnim(WolfBody* body, f32 morph) {
    bool isDash = IsDashMode();
    f32 rate = fabsf(gWolf.speedF) / gWolf.maxSpeed;
    f32 walkToJog = isDash ? DASH_WALK_TO_BRISK : NOP_WALK_TO_JOG;
    f32 walkRunMorph = isDash ? DASH_WALK_RUN_INTERP : NOP_WALK_RUN_INTERP;

    if (rate < walkToJog || IsAttention(body)) {
        f32 idleToWalk = isDash ? DASH_IDLE_TO_WALK : NOP_IDLE_TO_WALK;
        f32 walkSpeed = isDash ? DASH_WALK_ANM_SPEED : NOP_WALK_ANM_SPEED;
        gWolf.dashModeTicks = 0.0f;
        if (gWolf.isRunBlend) {
            gWolf.isRunBlend = false;
            morph = walkRunMorph;
        }
        if (rate < idleToWalk) {
            f32 idleSpeed = isDash ? DASH_IDLE_ANM_SPEED : NOP_IDLE_ANM_SPEED;
            SetIdleBlendAnim(body, rate, idleToWalk, walkSpeed, idleSpeed, morph);
            return;
        }
        f32 jogSpeed = isDash ? DASH_BRISK_ANM_SPEED : NOP_JOG_ANM_SPEED;
        f32 jogWeight = MIN((rate - idleToWalk) / (walkToJog - idleToWalk), 1.0f);
        SetDoubleAnim(jogWeight, walkSpeed, jogSpeed, WANM_WALK_A, WANM_WALK_B, morph);
        return;
    }
    if (!gWolf.isRunBlend) {
        gWolf.isRunBlend = true;
        morph = walkRunMorph;
    }
    if (isDash) {
        f32 quickWeight = MIN((rate - DASH_STANDBY_TO_RUN) / (DASH_RUN_TO_QUICK - DASH_STANDBY_TO_RUN), 1.0f);
        SetDoubleAnim(quickWeight, DASH_RUN_ANM_SPEED, A_DASH_QUICK_RUN_ANM_SPEED, WANM_DASH_A, WANM_DASH_B, morph);
    } else {
        SetDoubleAnim(1.0f, NOP_RUN_ANM_SPEED, NOP_RUN_ANM_SPEED, WANM_DASH_A, WANM_DASH_A, morph);
    }
    if (DidBlendFramePass(RUN_BREATH_FRAME)) {
        PlayVoice("WL_V_BREATH_RUN");
    }
}

// TP's setBlendWolfAtnMoveAnime: walking at or backing from what the wolf watches; it growls at enemies.
static void SetBlendAtnMoveAnim(WolfBody* body, f32 morph) {
    bool isGrowling = body->focus != NULL && body->focus->category == ACTORCAT_ENEMY;
    WolfAnim idle = isGrowling ? WANM_ATN : WANM_WAIT;
    f32 idleSpeed = isGrowling ? GAZE_IDLE_ANM_SPEED : NOP_IDLE_ANM_SPEED;

    if (gWolf.atnDir == DIR_BACKWARD) {
        f32 rate = fabsf(gWolf.speedF) / ATN_REAR_MAX_SPEED;
        if (rate < ATN_REAR_WALK_CHANGE_RATE) {
            SetDoubleAnim(rate / ATN_REAR_WALK_CHANGE_RATE, idleSpeed, ATN_REAR_WALK_ANM_SPEED, idle,
                          WANM_ATN_WALK_BACK, morph);
        } else {
            SetDoubleAnim(1.0f, ATN_REAR_WALK_ANM_SPEED, ATN_REAR_WALK_ANM_SPEED, WANM_ATN_WALK_BACK,
                          WANM_ATN_WALK_BACK, morph);
        }
        return;
    }
    f32 rate = fabsf(gWolf.speedF) / gWolf.maxSpeed;
    if (rate < ATN_WALK_CHANGE_RATE) {
        SetDoubleAnim(rate / ATN_WALK_CHANGE_RATE, idleSpeed, ATN_WALK_ANM_SPEED, idle, WANM_ATN_WALK_FRONT, morph);
    } else if (rate < ATN_RUN_CHANGE_RATE) {
        f32 runWeight = (rate - ATN_WALK_CHANGE_RATE) / (ATN_RUN_CHANGE_RATE - ATN_WALK_CHANGE_RATE);
        SetDoubleAnim(runWeight, ATN_WALK_ANM_SPEED, ATN_RUN_ANM_SPEED, WANM_ATN_WALK_FRONT, WANM_ATN_RUN, morph);
    } else {
        SetDoubleAnim(1.0f, ATN_RUN_ANM_SPEED, ATN_RUN_ANM_SPEED, WANM_ATN_RUN, WANM_ATN_RUN, morph);
    }
}

static bool StartWait(WolfBody* body) {
    if (!EnterProc(PROC_WOLF_WAIT)) {
        return false;
    }
    SetBlendMoveAnim(body, IDLE_INTERP);
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.speedF = 0.0f;
    return true;
}

static bool StartMove(WolfBody* body) {
    if (!EnterProc(PROC_WOLF_MOVE)) {
        return false;
    }
    SetBlendMoveAnim(body, NORMAL_INTERP);
    return true;
}

static bool StartAtnMove(WolfBody* body, const WolfInput* in) {
    if (!EnterProc(PROC_WOLF_ATN_MOVE)) {
        return false;
    }
    UpdateAtnDirection(body, in);
    SetBlendAtnMoveAnim(body, NORMAL_INTERP);
    return true;
}

static void StartSlip(void) {
    SwitchProc(PROC_WOLF_SLIP);
    SetAnimTp(WANM_SLIP, &kSlipAnm);
    gWolf.speedF *= SLIP_INIT_SPEED_RATE;
    gWolf.moveYaw = gWolf.shapeYaw;
    SetRootOverride(1.0f);
}

// TP's procWolfSlipTurnInit: the wolf spins on the spot it skidded to and bounds back the way it came.
static void StartSlipTurn(void) {
    SwitchProc(PROC_WOLF_SLIP_TURN);
    SetAnim(WANM_TURN, kReverseAnm.speed, kReverseAnm.start, REVERSE_END_FRAME, kReverseAnm.interp);
    gWolf.moveYaw = (s16)(gWolf.shapeYaw + 0x8000);
    gWolf.reverseSpeed = IsDashMode() ? DASH_REVERSE_SPEED : NOP_REVERSE_SPEED;
    gWolf.isReverseLeaping = false;
    gWolf.speedF = 0.0f;
    SetRootOverride(1.0f);
    PlayVoice("WL_V_BREATH_JUMP");
}

static void StartSlipTurnLand(void) {
    f32 frame = gWolf.frame + kReverseAnm.speed;
    SwitchProc(PROC_WOLF_SLIP_TURN_LAND);
    gWolf.pendingEffects |= PENDING_SMALL_LAND_FRONT_LEFT;
    SetAnim(WANM_TURN, kReverseAnm.speed, frame, kReverseAnm.end, -1.0f);
    gWolf.speedF = REVERSE_LAND_SPEED_RATE * NOP_MAX_SPEED;
    gWolf.atnDir = DIR_FORWARD;
    SetRootOverride(-1.0f);
}

static void StartAutoJump(WolfBody* body) {
    bool isStrong = IsDashMode();
    f32 anmSpeed = isStrong ? kAutoJumpAnm.speed : WEAK_JUMP_ANM_SPEED;
    s16 angle = isStrong ? AUTO_JUMP_ANGLE : WEAK_JUMP_ANGLE;
    f32 launch = isStrong ? AUTO_JUMP_MAX_SPEED * AUTO_JUMP_SPEED_RATE : WEAK_JUMP_MAX_SPEED * WEAK_JUMP_SPEED_RATE;

    SwitchProc(PROC_WOLF_AUTO_JUMP);
    SetAnim(WANM_JUMP_ATTACK_START, anmSpeed, kAutoJumpAnm.start, kAutoJumpAnm.end, kAutoJumpAnm.interp);
    gWolf.speedF = launch * Math_CosS(angle);
    body->actor->velocity.y = TpSpeed(launch * Math_SinS(angle));
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.fallStartY = body->actor->world.pos.y;
    gWolf.isClimbRateSet = true;
    PlayVoice("WL_V_BREATH_JUMP");
}

static bool StartFall(WolfBody* body, bool isDropping, f32 morph) {
    if (!EnterProc(PROC_WOLF_FALL)) {
        return false;
    }
    if (isDropping) {
        gWolf.speedF = 0.0f;
        body->actor->velocity.y = 0.0f;
        gWolf.moveYaw = gWolf.shapeYaw;
    }
    f32 last = GetClip(WANM_JUMP_ATTACK)->frameCount - 1.0f;
    SetAnim(WANM_JUMP_ATTACK, 0.0f, last, last, morph);
    gWolf.fallStartY = body->actor->world.pos.y;
    return true;
}

// OoT keeps its own fall damage: vanilla measured the drop, TP only picks the landing animation.
static void StartLand(PlayState* play, WolfBody* body) {
    SwitchProc(PROC_WOLF_LAND);
    gWolf.speedF = 0.0f;
    bool isHurt = body->player != NULL && func_80843E64(play, body->player) > 0;
    const TpAnm* anm = isHurt ? &kLandDamageAnm : &kAutoLandAnm;
    SetAnimTp(isHurt ? WANM_FALL_LAND : WANM_JUMP_ATTACK_END, anm);
    gWolf.pendingEffects |= PENDING_LAND;
    gWolf.cancelFrame = anm->cancel;
}

// TP's ground-lost check: at speed with the stick held forward the wolf leaps the gap, otherwise it drops.
static void LeaveGround(WolfBody* body, const WolfInput* in) {
    bool canLeap = gWolf.speedF >= AUTO_JUMP_LIMIT_SPEED && in->stickValue > FULL_STICK_VALUE &&
                   AngleDistance(gWolf.moveYaw, gWolf.shapeYaw) < AUTO_JUMP_FACING_LIMIT;
    if (canLeap) {
        StartAutoJump(body);
    } else {
        StartFall(body, true, NORMAL_FALL_INTERP);
    }
}

static void StartDash(void) {
    SwitchProc(PROC_WOLF_DASH);
    SetAnimTp(WANM_DASH_START, &kADashAnm);
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.dashModeTicks = A_DASH_DURATION;
    gWolf.dashAttackQueued = false;
    gWolf.maxSpeed = A_DASH_MAX_SPEED;
    gWolf.speedF = MAX(gWolf.speedF, A_DASH_INIT_SPEED);
    PlayVoice("WL_V_DASH");
}

// TP's procWolfDamageInit: world.rot.y carries the blow; the flinch faces its source and the blow shoves the wolf.
void StartDamage(WolfBody* body) {
    s16 blowYaw = body->actor->world.rot.y;
    WolfAnim flinch = GetFlinchAnim(blowYaw);
    SwitchProc(PROC_WOLF_DAMAGE);
    ResetCombo();
    gWolf.dashModeTicks = 0.0f;
    SetAnimTp(flinch, &kFlinchAnm);
    SetRootOverride(1.0f);
    gWolf.moveYaw = blowYaw;
    gWolf.procTimer = blowYaw;
    gWolf.speedF = FLINCH_INIT_SPEED;
    PlayVoice("WL_V_DAMAGE");
}

// The partner keeps the whole moveset; Link's wolf charges once Midna's Charge is his.
static bool CanMidnaCharge(const WolfBody* body) {
    return body->player == NULL || IsWolfSkillOwned(WOLF_SKILL_MIDNA_CHARGE);
}

static bool TryButtonAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (in->blocked) {
        return false;
    }
    if (in->bPress || gWolf.comboReserved) {
        if (gWolf.comboCount == 0 && in->bHeld && CanMidnaCharge(body)) {
            StartRollCharge(body);
            return true;
        }
        return TryAttack(play, body, in);
    }
    if (!in->aPress || !IsOnGround(body)) {
        return false;
    }
    if (body->focus != NULL) {
        WolfDir dir = GetCutDirection(in);
        StartSideStep(body, dir == DIR_LEFT ? HOP_LEFT : dir == DIR_RIGHT ? HOP_RIGHT : HOP_BACK);
        return true;
    }
    if (gWolf.dashCooldownTicks <= 0.0f && in->stickValue > A_DASH_STICK_RATE) {
        StartDash();
        return true;
    }
    return false;
}

// TP's checkNextActionWolf: steer, then pick the proc the stick, the buttons and the speed call for.
bool NextAction(PlayState* play, WolfBody* body, const WolfInput* in, bool requireInput) {
    bool isAttention = IsAttention(body);
    bool keepsAttackFacing =
        isAttention && (gWolf.proc == PROC_WOLF_WAIT_ATTACK || gWolf.proc == PROC_WOLF_JUMP_AT_LAND);

    if (!keepsAttackFacing && (!requireInput || IsInputOn(in))) {
        if (isAttention) {
            UpdateSpeedAndAngleAtn(body, in);
        } else {
            UpdateSpeedAndAngle(body, in);
        }
    }
    UpdateMaxSpeed(body);
    if (TryHooks(sActionHooks, sActionHookCount, play, body, in) || TryButtonAction(play, body, in)) {
        return true;
    }
    if (requireInput && !IsInputOn(in)) {
        return false;
    }
    if (isAttention) {
        return StartAtnMove(body, in);
    }
    gWolf.atnDir = DIR_NONE;
    if (IsStopped()) {
        return StartWait(body);
    }
    bool isReversing = IsInputOn(in) && AngleDistance(in->moveYaw, gWolf.moveYaw) > REVERSE_INPUT_ANGLE;
    if (isReversing && gWolf.speedF / gWolf.maxSpeed > SLIP_START_RATE) {
        StartSlip();
        return true;
    }
    return StartMove(body);
}

static void UpdateWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!NextAction(play, body, in, false)) {
        SetBlendMoveAnim(body, -1.0f);
    }
}

static void UpdateMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!NextAction(play, body, in, false)) {
        SetBlendMoveAnim(body, -1.0f);
    }
}

static void UpdateAtnMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    UpdateAtnDirection(body, in);
    if (!NextAction(play, body, in, false)) {
        SetBlendAtnMoveAnim(body, -1.0f);
    }
}

static void UpdateSlip(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, SLIP_DECELERATION);
    if (!IsAnimDone()) {
        return;
    }
    gWolf.speedF = 0.0f;
    if (IsInputOn(in)) {
        StartSlipTurn();
    } else {
        NextAction(play, body, in, false);
    }
}

static void UpdateSlipTurn(PlayState* play, WolfBody* body, const WolfInput* in) {
    f32 progress = (gWolf.frame - kReverseAnm.start) / (REVERSE_END_FRAME - kReverseAnm.start);
    SetRootOverride((0.5f - progress) * 2.0f);
    if (IsAnimDone() && IsOnGround(body)) {
        StartSlipTurnLand();
        return;
    }
    if (!gWolf.isReverseLeaping && gWolf.frame > REVERSE_LEAP_FRAME) {
        gWolf.speedF = gWolf.reverseSpeed;
        gWolf.isReverseLeaping = true;
        gWolf.reverseLeapY = body->actor->world.pos.y;
    } else if (gWolf.isReverseLeaping &&
               body->actor->world.pos.y < gWolf.reverseLeapY - TpLength(REVERSE_FALL_HEIGHT)) {
        SkinnedModel_RotateRoot(&gWolfModel, (s16)-0x8000);
        gWolf.shapeYaw = gWolf.moveYaw;
        StartFall(body, false, REVERSE_FALL_INTERP);
    }
}

static void UpdateSlipTurnLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kReverseAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

// TP measures the fall from the highest point; past a metre the wolf braces in its long-fall pose.
static bool UpdateFallAnim(WolfBody* body) {
    gWolf.fallStartY = MAX(gWolf.fallStartY, body->actor->world.pos.y);
    f32 fallen = (gWolf.fallStartY - body->actor->world.pos.y) / RenderScale();
    if (gWolf.anim == WANM_FALL_LAND || fallen <= AIR_ANM_TRANSITION_HEIGHT) {
        return gWolf.anim == WANM_FALL_LAND;
    }
    SetAnim(WANM_FALL_LAND, 0.0f, 0.0f, -1.0f, AIR_ANM_INTERP);
    return true;
}

static void UpdateAutoJump(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsInputOn(in) && GetDirection((s16)(in->moveYaw - gWolf.moveYaw)) == DIR_BACKWARD) {
        ChaseF(&gWolf.speedF, 0.0f, in->stickValue * AIR_BRAKE_RATE);
    } else if (!IsInputOn(in)) {
        ChaseF(&gWolf.speedF, 0.0f, AIR_DRAG);
    }
    if (IsOnGround(body)) {
        StartLand(play, body);
        return;
    }
    if (UpdateFallAnim(body)) {
        return;
    }
    bool isNearApex = body->actor->velocity.y / TpSpeed(1.0f) < -TP_WOLF_GRAVITY;
    if (gWolf.anim == WANM_JUMP_ATTACK_START) {
        if (isNearApex) {
            SetAnimTp(WANM_JUMP_ATTACK, &kAutoClimbAnm);
        } else if (IsAnimDone()) {
            SetAnim(WANM_JUMP_ATTACK, 0.0f, kAutoClimbAnm.start, kAutoClimbAnm.end, kAutoClimbAnm.interp);
            gWolf.isClimbRateSet = false;
        }
    } else if (!gWolf.isClimbRateSet && gWolf.anim == WANM_JUMP_ATTACK && isNearApex) {
        gWolf.isClimbRateSet = true;
        gWolf.rate = kAutoClimbAnm.speed;
    }
}

static void UpdateFall(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, AIR_DRAG);
    if (IsOnGround(body)) {
        StartLand(play, body);
        return;
    }
    UpdateFallAnim(body);
}

static void UpdateLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > gWolf.cancelFrame) {
        NextAction(play, body, in, true);
    }
}

static void UpdateDash(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, gWolf.maxSpeed, A_DASH_ACCELERATION);
    if (IsInputOn(in)) {
        AddCalcAngle(&gWolf.moveYaw, in->moveYaw, DASH_TURN_RATE, DASH_TURN_MAX, DASH_TURN_MIN);
        gWolf.shapeYaw = gWolf.moveYaw;
    }
    if (in->bPress) {
        gWolf.dashAttackQueued = true;
    }
    if (!IsAnimDone() && gWolf.frame <= kADashAnm.cancel) {
        return;
    }
    gWolf.dashCooldownTicks = A_DASH_COOLDOWN;
    if (gWolf.dashAttackQueued) {
        TryAttack(play, body, in);
    } else {
        NextAction(play, body, in, !IsAnimDone());
    }
}

// TP's procWolfDamage: past the cancel frame a move ends the flinch, else the shove keeps its course.
static void UpdateDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, FLINCH_DECELERATION);
    if (IsAnimDone()) {
        gWolf.moveYaw = gWolf.shapeYaw;
        NextAction(play, body, in, false);
        return;
    }
    if (gWolf.frame <= kFlinchAnm.cancel) {
        return;
    }
    gWolf.moveYaw = gWolf.shapeYaw;
    if (!NextAction(play, body, in, true)) {
        gWolf.moveYaw = (s16)gWolf.procTimer;
    }
}

static void UpdateProc(PlayState* play, WolfBody* body, const WolfInput* in) {
    switch (gWolf.proc) {
        case PROC_WOLF_WAIT:
            UpdateWait(play, body, in);
            break;
        case PROC_WOLF_MOVE:
            UpdateMove(play, body, in);
            break;
        case PROC_WOLF_ATN_MOVE:
            UpdateAtnMove(play, body, in);
            break;
        case PROC_WOLF_SLIP:
            UpdateSlip(play, body, in);
            break;
        case PROC_WOLF_SLIP_TURN:
            UpdateSlipTurn(play, body, in);
            break;
        case PROC_WOLF_SLIP_TURN_LAND:
            UpdateSlipTurnLand(play, body, in);
            break;
        case PROC_WOLF_AUTO_JUMP:
            UpdateAutoJump(play, body, in);
            break;
        case PROC_WOLF_FALL:
            UpdateFall(play, body, in);
            break;
        case PROC_WOLF_LAND:
            UpdateLand(play, body, in);
            break;
        case PROC_WOLF_DASH:
            UpdateDash(play, body, in);
            break;
        case PROC_WOLF_WAIT_ATTACK:
            UpdateWaitAttack(play, body, in);
            break;
        case PROC_WOLF_JUMP_ATTACK:
            UpdateLunge(play, body, in);
            break;
        case PROC_WOLF_JUMP_AT_LAND:
            UpdateLungeLand(play, body, in);
            break;
        case PROC_WOLF_ROLL_ATTACK:
            UpdateSpin(play, body, in);
            break;
        case PROC_WOLF_ATTACK_REVERSE:
            UpdateAttackReverse(play, body, in);
            break;
        case PROC_WOLF_DAMAGE:
            UpdateDamage(play, body, in);
            break;
        case PROC_WOLF_SIDESTEP:
            UpdateSideStep(play, body, in);
            break;
        case PROC_WOLF_SIDESTEP_LAND:
            UpdateSideStepLand(play, body, in);
            break;
        case PROC_WOLF_ROLL_CHARGE:
            UpdateRollCharge(play, body, in);
            break;
        case PROC_WOLF_ROLL_CHARGE_MOVE:
            UpdateRollChargeMove(play, body, in);
            break;
        case PROC_WOLF_LOCK_ATTACK:
            UpdateLockAttack(play, body, in);
            break;
        case PROC_WOLF_LOCK_ATTACK_TURN:
            UpdateLockAttackTurn(play, body, in);
            break;
        case PROC_WOLF_MODULE:
            gWolf.moduleProc->update(play, body, in);
            break;
        default:
            NextAction(play, body, in, false);
            break;
    }
}

void RegisterWolfActionHook(WolfActionHook hook) {
    if (sActionHookCount < MAX_ACTION_HOOKS) {
        sActionHooks[sActionHookCount++] = hook;
    }
}

void RegisterWolfFrameHook(WolfFrameHook hook) {
    if (sFrameHookCount < MAX_ACTION_HOOKS) {
        sFrameHooks[sFrameHookCount++] = hook;
    }
}

void RegisterWolfPreStepHook(WolfActionHook hook) {
    if (sPreStepHookCount < MAX_ACTION_HOOKS) {
        sPreStepHooks[sPreStepHookCount++] = hook;
    }
}

static bool TryHooks(WolfActionHook* hooks, s32 count, PlayState* play, WolfBody* body, const WolfInput* in) {
    for (s32 i = 0; i < count; i++) {
        if (hooks[i](play, body, in)) {
            return true;
        }
    }
    return false;
}

void SwitchModuleProc(const WolfModuleProc* proc) {
    SwitchProc(PROC_WOLF_MODULE);
    gWolf.moduleProc = proc;
    gWolf.procTimer = 0;
    gWolf.procValue = 0.0f;
}

bool IsModuleProc(const WolfModuleProc* proc) {
    return gWolf.proc == PROC_WOLF_MODULE && gWolf.moduleProc == proc;
}

bool HasProcFlag(u32 flag) {
    return gWolf.proc == PROC_WOLF_MODULE && (gWolf.moduleProc->flags & flag) != 0;
}

void UpdateTimers(void) {
    f32 ticks = TpTicks();
    gWolf.dashModeTicks = MAX(0.0f, gWolf.dashModeTicks - ticks);
    gWolf.dashCooldownTicks = MAX(0.0f, gWolf.dashCooldownTicks - ticks);
    if (!IsFreeProc(gWolf.proc) && gWolf.proc != PROC_WOLF_LAND) {
        return;
    }
    if (gWolf.comboWindow > 0) {
        gWolf.comboWindow--;
    } else if (gWolf.comboCount != 0 || gWolf.comboReserved) {
        ResetCombo();
    }
}

static bool IsGroundedProc(WolfProc proc) {
    if (proc == PROC_WOLF_MODULE) {
        return HasProcFlag(WOLF_PROC_FLAG_GROUNDED);
    }
    return IsFreeProc(proc) || proc == PROC_WOLF_SLIP || proc == PROC_WOLF_SLIP_TURN_LAND || proc == PROC_WOLF_LAND ||
           proc == PROC_WOLF_DASH;
}

void StartFromCurrentPace(WolfBody* body) {
    UpdateMaxSpeed(body);
    if (!IsOnGround(body)) {
        StartFall(body, false, NORMAL_FALL_INTERP);
    } else if (IsStopped()) {
        StartWait(body);
    } else {
        StartMove(body);
    }
}

// TP's ground check follows the floor down by daAlinkHIO_wlWallHang_c0's auto walk height every tick; OoT only by 11.
static bool FollowFloorDown(Actor* actor) {
    f32 drop = actor->world.pos.y - actor->floorHeight;
    if (drop > TpLength(AUTO_WALK_HEIGHT) * TpTicks()) {
        return false;
    }
    actor->world.pos.y = actor->floorHeight;
    actor->velocity.y = 0.0f;
    actor->bgCheckFlags |= BG_ON_GROUND;
    return true;
}

void StepWolf(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.prevShapeYaw = gWolf.shapeYaw;
    if (TryHooks(sPreStepHooks, sPreStepHookCount, play, body, in)) {
        return;
    }
    if (IsGroundedProc(gWolf.proc) && !IsOnGround(body) && !FollowFloorDown(body->actor)) {
        LeaveGround(body, in);
        return;
    }
    UpdateProc(play, body, in);
}

void ApplyActorMotion(Actor* actor) {
    actor->world.rot.y = gWolf.moveYaw;
    actor->shape.rot.y = gWolf.shapeYaw;
    actor->gravity = TpAccel(gWolf.gravity);
    actor->minVelocityY = TpSpeed(TP_WOLF_MAX_FALL_SPEED);
    if ((actor->bgCheckFlags & BG_ON_GROUND) && actor->velocity.y < 0.0f) {
        actor->velocity.y = 0.0f;
    }
}

void FinishWolfFrame(PlayState* play, WolfBody* body, const WolfInput* in) {
    for (s32 i = 0; i < sFrameHookCount; i++) {
        sFrameHooks[i](play, body);
    }
    SubmitAttackCollider(play, body);
    gWolf.prevStickYaw = in->stickYaw;
    AdvanceAnim();
    SpawnWolfEffects(play, body->actor);
    UpdateMidna();
}
