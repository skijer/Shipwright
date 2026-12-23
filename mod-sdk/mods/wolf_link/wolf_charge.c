#include "wolf_internal.h"

static void PruneLocks(PlayState* play);
static bool IsLocked(Actor* actor);
static Actor* FindLockTarget(PlayState* play, WolfBody* body);
static void AddLock(Actor* enemy);
static Actor* TakeFirstLock(void);
static void CloseDome(void);
static void StartRollChargeMove(void);
static f32 GetProneMoveSpeed(void);
static bool DidCrossProneStepEnd(void);
static void UpdateProneStep(const WolfInput* in);
static void UpdateChargeDome(PlayState* play, WolfBody* body);
static void ReleaseCharge(PlayState* play, WolfBody* body, const WolfInput* in);
static void StartLockAttack(PlayState* play, WolfBody* body);
static void StartLockAttackTurn(WolfBody* body);

static const TpAnm kLockFrontLandAnm = { 6, 3.0f, 0, 3, 15 };

static const TpAnm kLockRearLandAnm = { 6, 2.0f, 0, 2, 20 };

static void PruneLocks(PlayState* play) {
    s32 kept = 0;
    for (s32 i = 0; i < gWolf.lockCount; i++) {
        if (IsLiveActor(play, gWolf.locks[i])) {
            gWolf.locks[kept++] = gWolf.locks[i];
        }
    }
    gWolf.lockCount = kept;
}

static bool IsLocked(Actor* actor) {
    for (s32 i = 0; i < gWolf.lockCount; i++) {
        if (gWolf.locks[i] == actor) {
            return true;
        }
    }
    return false;
}

// TP's searchWolfLockEnemy: the nearest targetable enemy whose eyes are inside the dome and not below the wolf.
static Actor* FindLockTarget(PlayState* play, WolfBody* body) {
    Vec3f* center = &body->actor->world.pos;
    f32 nearest = SQ(TpLength(gWolf.domeRadius));
    Actor* found = NULL;
    for (Actor* enemy = WOLF_FIRST_ACTOR(play, ACTORCAT_ENEMY); enemy != NULL; enemy = enemy->next) {
        bool isTargetable = (enemy->flags & ACTOR_FLAG_ATTENTION_ENABLED) && enemy->update != NULL;
        if (!isTargetable || IsLocked(enemy) || enemy->focus.pos.y < center->y - TpLength(LOCK_TARGET_MIN_EYE_DROP)) {
            continue;
        }
        f32 distanceSquared = Math3D_Vec3fDistSq(center, &enemy->focus.pos);
        if (distanceSquared < nearest) {
            nearest = distanceSquared;
            found = enemy;
        }
    }
    return found;
}

static void AddLock(Actor* enemy) {
    for (s32 i = gWolf.lockCount; i > 0; i--) {
        gWolf.locks[i] = gWolf.locks[i - 1];
    }
    gWolf.locks[0] = enemy;
    gWolf.lockCount++;
}

static Actor* TakeFirstLock(void) {
    Actor* first = gWolf.locks[0];
    gWolf.lockCount--;
    for (s32 i = 0; i < gWolf.lockCount; i++) {
        gWolf.locks[i] = gWolf.locks[i + 1];
    }
    return first;
}

static void CloseDome(void) {
    gWolf.hasDome = false;
    gWolf.domeRadius = 0.0f;
}

void StartRollCharge(WolfBody* body) {
    SwitchProc(PROC_WOLF_ROLL_CHARGE);
    SetAnim(WANM_CUT_TURN_CHARGE, 0.0f, 0.0f, -1.0f, CHARGE_READY_INTERP);
    gWolf.lockCount = 0;
    CloseDome();
    PlayVoiceLevel("WL_V_ROAR");
}

static void StartRollChargeMove(void) {
    SwitchProc(PROC_WOLF_ROLL_CHARGE_MOVE);
    gWolf.chargeTicks = CHARGE_TIME;
    gWolf.autoReleaseTicks = LOCK_AUTO_RELEASE_TIME;
}

void UpdateRollCharge(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!in->bHeld) {
        TryAttack(play, body, in);
        return;
    }
    if (gWolf.morphWeight < CHARGE_MORPH_SETTLED) {
        StartRollChargeMove();
        return;
    }
    ChaseF(&gWolf.speedF, 0.0f, NOP_DECELERATION);
    TurnShapeToLockOn(body);
    gWolf.moveYaw = gWolf.shapeYaw;
    PlayVoiceLevel("WL_V_ROAR");
}

// TP's getWolfLieMoveSpeed: the crouched step surges and stops twice per cycle of the charge pose.
static f32 GetProneMoveSpeed(void) {
    f32 phase = gWolf.frame >= CHARGE_HALF_STEP_FRAME ? gWolf.frame - CHARGE_HALF_STEP_FRAME : gWolf.frame;
    return PRONE_MOVE_RATE * gWolf.rate * sinf(phase * PRONE_STEP_PHASE);
}

static bool DidCrossProneStepEnd(void) {
    f32 half = CHARGE_HALF_STEP_FRAME;
    bool hasWrapped = fabsf(gWolf.frame - gWolf.prevFrame) > half;
    bool hasCrossedHalf = (gWolf.prevFrame - half) * (gWolf.frame - half) <= 0.0f && gWolf.prevFrame != gWolf.frame;
    return hasWrapped || hasCrossedHalf;
}

static void UpdateProneStep(const WolfInput* in) {
    f32 speed = PRONE_MIN_ANM_SPEED + (PRONE_MAX_ANM_SPEED - PRONE_MIN_ANM_SPEED) * in->stickValue;
    bool isStill = gWolf.rate == 0.0f;
    if (!isStill) {
        gWolf.rate = gWolf.rate > 0.0f ? speed : -speed;
    }
    if (!isStill && !DidCrossProneStepEnd()) {
        return;
    }
    if (IsInputOn(in)) {
        gWolf.rate = gWolf.atnDir == DIR_BACKWARD ? -speed : speed;
        gWolf.loop = true;
    } else {
        gWolf.rate = 0.0f;
        gWolf.frame = gWolf.frame >= CHARGE_HALF_STEP_FRAME * 0.5f && gWolf.frame < CHARGE_HALF_STEP_FRAME * 1.5f
                          ? CHARGE_HALF_STEP_FRAME
                          : 0.0f;
    }
}

static void UpdateChargeDome(PlayState* play, WolfBody* body) {
    f32 ticks = TpTicks();
    if (gWolf.chargeTicks > 0.0f) {
        gWolf.chargeTicks -= ticks;
        if (gWolf.chargeTicks <= 0.0f && IsMidnaRiding()) {
            gWolf.hasDome = true;
            gWolf.domeRadius = LOCK_START_RADIUS;
            gWolf.domeFrame = 0.0f;
            PlayVoice("MIDNA_BIND_AREA_OPEN");
        }
        return;
    }
    if (!gWolf.hasDome) {
        return;
    }
    gWolf.autoReleaseTicks -= ticks;
    gWolf.domeFrame += ticks;
    PlayVoiceLevel("MIDNA_BIND_AREA_SUS");
    ChaseF(&gWolf.domeRadius, LOCK_MAX_RADIUS, LOCK_RADIUS_ACCEL);
    PruneLocks(play);
    if (gWolf.lockCount >= LOCK_MAX_TARGETS) {
        return;
    }
    // The lock's sound, MIDNA_BIND_LOCK_ON, comes with its bind effect (wolf_bind.c), as the enemy plays it in TP.
    Actor* enemy = FindLockTarget(play, body);
    if (enemy != NULL) {
        AddLock(enemy);
    }
}

// Releasing before the charge completes is an ordinary bite; after it, the locks are hunted down or the wolf spins.
static void ReleaseCharge(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool isCharged = gWolf.chargeTicks <= 0.0f;
    FaceLockOn(body);
    CloseDome();
    PruneLocks(play);
    if (!isCharged) {
        TryAttack(play, body, in);
    } else if (gWolf.lockCount > 0) {
        ResetCombo();
        StartLockAttack(play, body);
    } else {
        StartSpin(play, body, true);
    }
}

void UpdateRollChargeMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool isAutoReleased = gWolf.hasDome && gWolf.autoReleaseTicks <= 0.0f;
    if (!in->bHeld || isAutoReleased) {
        ReleaseCharge(play, body, in);
        return;
    }
    UpdateChargeDome(play, body);
    PlayVoiceLevel("WL_V_ROAR");
    UpdateProneStep(in);
    UpdateAtnDirection(body, in);
    UpdateSpeedAndAngleAtn(body, in);
    gWolf.speedF = fabsf(GetProneMoveSpeed());
}

// TP's procWolfLockAttackInit: a straight leap at the target's eyes, timed by the attack speed, gravity solved to it.
static void StartLockAttack(PlayState* play, WolfBody* body) {
    Actor* target = TakeFirstLock();
    f32 scale = RenderScale();
    Vec3f aim = target->focus.pos;

    SwitchProc(PROC_WOLF_LOCK_ATTACK);
    gWolf.pendingEffects |= PENDING_LOCK_DASH;
    SetAnimTp(WANM_ATTACK_A_START, &kNjumpAerialAnm);
    FaceYaw(Math_Vec3f_Yaw(&body->actor->world.pos, &aim));
    f32 rise = CLAMP((aim.y - body->actor->focus.pos.y) / scale, LOCK_MIN_JUMP_HEIGHT, LOCK_MAX_JUMP_HEIGHT);
    f32 reach = MIN(Math_Vec3f_DistXZ(&body->actor->focus.pos, &aim) / scale, LOCK_MAX_JUMP_DISTANCE);
    f32 distance = sqrtf(SQ(rise) + SQ(reach));
    f32 flight = MAX(distance / LOCK_ATTACK_SPEED, 1.0f);
    gWolf.speedF = LOCK_ATTACK_SPEED / distance * reach;
    gWolf.gravity = rise * -2.0f / SQ(flight);
    gWolf.lockFlightTicks = flight;
    gWolf.airborne = false;
    body->actor->velocity.y = TpSpeed(-gWolf.gravity * flight);
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
    SetAttackCollider(play, body, LOCK_ATTACK_RADIUS, LOCK_ATTACK_HEIGHT, LOCK_ATTACK_RADIUS_OFFSET, WOLF_ATTACK_LEAP);
    PlayVoice("WL_V_ATTACK_THRUST");
}

static void StartLockAttackTurn(WolfBody* body) {
    s16 toTarget = Math_Vec3f_Yaw(&body->actor->world.pos, &gWolf.locks[0]->focus.pos);
    bool isBehind = AngleDistance(toTarget, gWolf.shapeYaw) > 0x4000;

    SwitchProc(PROC_WOLF_LOCK_ATTACK_TURN);
    gWolf.isLockTurnBack = isBehind;
    SetAnimTp(isBehind ? WANM_ATTACK_A_END_BACK : WANM_ATTACK_A_END_FRONT,
              isBehind ? &kLockRearLandAnm : &kLockFrontLandAnm);
    if (isBehind) {
        SetRootOverride(-1.0f);
    }
    gWolf.speedF *= 0.5f;
    gWolf.comboCount++;
}

void UpdateLockAttack(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (DidAttackBounce()) {
        StartAttackReverse(body);
        return;
    }
    if (gWolf.lockFlightTicks > 0.0f) {
        gWolf.lockFlightTicks -= TpTicks();
        if (gWolf.lockFlightTicks <= 0.0f) {
            gWolf.gravity = LOCK_GRAVITY;
        }
    } else if (gWolf.speedF > LOCK_GLIDE_SPEED) {
        AddCalcF(&gWolf.speedF, LOCK_GLIDE_SPEED, 0.3f, 5.0f, 1.0f);
    }
    if (IsAnimDone() && gWolf.anim == WANM_ATTACK_A_START) {
        SetAnim(WANM_ATTACK_A, NJUMP_AERIAL_ANM_SPEED, 0.0f, -1.0f, kNjumpAerialAnm.interp);
    }
    if (IsOnGround(body) && gWolf.airborne) {
        PruneLocks(play);
        if (gWolf.lockCount > 0) {
            StartLockAttackTurn(body);
        } else {
            gWolf.speedF = MIN(gWolf.speedF, NJUMP_MAX_H);
            StartLungeLand(play, body, true, false);
        }
        return;
    }
    gWolf.airborne = true;
    PlayVoiceLevel("WOLFATTACK_WIND_RUSH");
    gWolf.attackActive = true;
}

void UpdateLockAttackTurn(PlayState* play, WolfBody* body, const WolfInput* in) {
    PruneLocks(play);
    if (gWolf.lockCount > 0) {
        s16 target = Math_Vec3f_Yaw(&body->actor->world.pos, &gWolf.locks[0]->focus.pos);
        if (gWolf.isLockTurnBack) {
            target = (s16)(target + 0x8000);
        }
        AddCalcAngle(&gWolf.shapeYaw, target, 2, 0x2000, 0x800);
    }
    AddCalcF(&gWolf.speedF, 0.0f, 0.3f, 5.0f, 1.0f);
    if (!IsAnimDone()) {
        return;
    }
    if (gWolf.lockCount > 0) {
        StartLockAttack(play, body);
    } else if (IsStopped()) {
        NextAction(play, body, in, false);
    }
}
