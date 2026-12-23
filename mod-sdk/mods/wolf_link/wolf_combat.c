#include "wolf_internal.h"

static ColliderCylinderInit sAttackInit = WOLF_ATTACK_CYLINDER_INIT;

static void ReserveCombo(const WolfInput* in);
static void StartWaitAttack(PlayState* play, WolfBody* body, WolfWaitAttack attack);
static void AimLunge(WolfBody* body, WolfLunge lunge, f32* h, f32* v);
static void StartLunge(PlayState* play, WolfBody* body, WolfLunge lunge);
static void StartSideStepLand(WolfBody* body);

static const TpWaitAttack kAtWaLr = {
    { 41, 0.9f, 4, 3, 16 }, 5, 3, 0.0f, 10.0f, 4.0f, 11.0f, 18.0f, 5.0f, 70, 70, 150
};

static const TpWaitAttack kAtWaSc = {
    { 15, 0.9f, 0, 3, 15 }, 5, 5, 10.0f, 3.0f, 5.0f, 11.0f, 18.0f, 0.0f, 100, 85, 150
};

static const TpWaitAttack kAtWaTl = {
    { 42, 1.05f, 3, 3, 28 }, 0, 3, 10.0f, 5.0f, 10.0f, 14.0f, 25.0f, 0.0f, 40, 150, 100
};

static const TpAnm kLandNormalAnm = { 19, 0.9f, 0, 2, 2 };

static const TpAnm kLandFrontSlideAnm = { 14, 1.0f, 0, 3, 1 };

static const TpAnm kLandBackSlideAnm = { 19, 1.1f, 0, 2, 1 };

static const TpAnm kJumpBackLandAnm = { 59, 1.2f, 0, 2, 5 };

static const TpAnm kSideJumpAnm = { 5, 1.0f, 0, 3, 6 };

static const TpAnm kSideLandAnm = { 23, 1.0f, 1, 2, 2 };

static const TpAnm kBackJumpAnm = { 4, 0.9f, 0, 3, 5 };

static const TpAnm kBackLandAnm = { 23, 1.0f, 1, 2, 3 };

static const TpAnm kRollAnm = { 40, 1.0f, 4, 3, 23 };

static const u8 kAttackDamages[] = {
    [WOLF_ATTACK_WEAK] = DAMAGE_WEAK / WOLF_HIT_DAMAGE_DIVISOR,
    [WOLF_ATTACK_STRONG] = DAMAGE_STRONG / WOLF_HIT_DAMAGE_DIVISOR,
    [WOLF_ATTACK_LEAP] = DAMAGE_LEAP / WOLF_HIT_DAMAGE_DIVISOR,
};

static const u32 kAttackDamageFlags[] = {
    [WOLF_ATTACK_WEAK] = DMG_SLASH_KOKIRI,
    [WOLF_ATTACK_STRONG] = DMG_SLASH_MASTER,
    [WOLF_ATTACK_LEAP] = DMG_JUMP_MASTER,
};

void SetAttackCollider(PlayState* play, WolfBody* body, f32 tpRadius, f32 tpHeight, f32 tpOffset,
                       WolfAttackStrength strength) {
    if (!gAttackReady || gAttackCylinder.base.actor != body->actor) {
        Collider_InitCylinder(play, &gAttackCylinder);
        Collider_SetCylinder(play, &gAttackCylinder, body->actor, &sAttackInit);
        gAttackReady = true;
    }
    gAttackCylinder.dim.radius = (s16)MAX(MIN_ATTACK_RADIUS, TpLength(tpRadius));
    gAttackCylinder.dim.height = (s16)MAX(MIN_ATTACK_HEIGHT, TpLength(tpHeight));
    gAttackCylinder.dim.yShift = 0;
    WOLF_AT_DAMAGE(gAttackCylinder).damage = kAttackDamages[strength];
    WOLF_AT_DAMAGE(gAttackCylinder).dmgFlags = kAttackDamageFlags[strength];
    gAttackCylinder.base.atFlags &= ~(AT_HIT | AT_BOUNCED);
    gWolf.radiusOffset = tpOffset;
    gWolf.attackActive = true;
}

void SubmitAttackCollider(PlayState* play, WolfBody* body) {
    if (!gWolf.attackActive || !gAttackReady) {
        return;
    }
    f32 offset = TpLength(gWolf.radiusOffset);
    gAttackCylinder.dim.pos.x = (s16)(body->actor->world.pos.x + Math_SinS(gWolf.shapeYaw) * offset);
    gAttackCylinder.dim.pos.y = (s16)body->actor->world.pos.y;
    gAttackCylinder.dim.pos.z = (s16)(body->actor->world.pos.z + Math_CosS(gWolf.shapeYaw) * offset);
    gAttackCylinder.base.atFlags = AT_ON | AT_TYPE_PLAYER;
    CollisionCheck_SetAT(play, &play->colChkCtx, &gAttackCylinder.base);
}

bool DidAttackHit(void) {
    return gAttackReady && (gAttackCylinder.base.atFlags & AT_HIT);
}

bool DidAttackBounce(void) {
    return gAttackReady && (gAttackCylinder.base.atFlags & AT_BOUNCED);
}

void ResetCombo(void) {
    gWolf.comboCount = 0;
    gWolf.comboWindow = 0;
    gWolf.comboReserved = false;
}

static void ReserveCombo(const WolfInput* in) {
    if (in->bPress) {
        gWolf.comboReserved = true;
    }
}

static void StartWaitAttack(PlayState* play, WolfBody* body, WolfWaitAttack attack) {
    static const WolfAnim anims[] = { WANM_ATTACK_B_LEFT, WANM_ATTACK_B_FRONT, WANM_ATTACK_B_TAIL,
                                      WANM_ATTACK_B_RIGHT };
    const TpWaitAttack* hio = attack == ATTACK_TAIL ? &kAtWaTl : attack == ATTACK_SCRATCH ? &kAtWaSc : &kAtWaLr;
    bool finisher = gWolf.comboCount == COMBO_FINISHER;

    SwitchProc(PROC_WOLF_WAIT_ATTACK);
    gWolf.waitAttack = attack;
    SetAttackCollider(play, body, hio->radius, hio->height, hio->radiusOffset,
                      finisher ? WOLF_ATTACK_STRONG : WOLF_ATTACK_WEAK);
    gWolf.cancelFrame = finisher ? hio->anm.cancel : hio->comboMidCancel;
    gWolf.stopTimer = TpFrames(finisher ? hio->stopTime : hio->comboMidStopTime);
    SetAnim(anims[attack], hio->anm.speed, finisher ? hio->anm.start : hio->comboMidStart, hio->anm.end,
            hio->anm.interp);
    FaceLockOn(body);
    gWolf.judgeStart = hio->judgeStart;
    gWolf.judgeEnd = hio->judgeEnd;
    gWolf.speedAddFrame = hio->speedAddForward;
    gWolf.attackSpeed = hio->speed;
    gWolf.comboWindow = TpFrames(COMBO_DURATION);
    gWolf.attackActive = false;
    PlayVoice(finisher ? "WL_V_ATTACK_L" : "WL_V_ATTACK_S");
    PlayVoice(attack == ATTACK_TAIL ? "WOLFATTACK_WIND_TAIL" : "WOLFATTACK_WIND_S");
}

// Aims the lunge in TP units under TP's gravity, so it lands on the target as it would in TP.
static void AimLunge(WolfBody* body, WolfLunge lunge, f32* h, f32* v) {
    Actor* target = body->focus;
    if (target == NULL) {
        return;
    }
    FaceLockOn(body);
    f32 scale = RenderScale();
    f32 dy = (target->world.pos.y - body->actor->world.pos.y) / scale - LUNGE_TARGET_EYE;
    f32 t = dy > 0.0f ? sqrtf((2.0f * dy) / -TP_WOLF_GRAVITY) : 0.0f;
    f32 distance = Math_Vec3f_DistXZ(&body->actor->world.pos, &target->world.pos) / scale;
    if (t >= 1.0f) {
        *h = distance / t;
        *v = CLAMP(dy / t - 0.5f * TP_WOLF_GRAVITY * t, NJUMP_MIN_V, NJUMP_MAX_V);
    } else if (gWolf.comboCount == 1 && lunge != LUNGE_FOLLOW_UP) {
        *v = NJUMP_MIN_V;
        *h = (-TP_WOLF_GRAVITY * distance) / (2.0f * *v);
    }
}

static void StartLunge(PlayState* play, WolfBody* body, WolfLunge lunge) {
    bool finisher = gWolf.comboCount == COMBO_FINISHER;
    f32 h = NJUMP_INIT_SPEED;
    f32 v = NJUMP_MIN_V;

    SwitchProc(PROC_WOLF_JUMP_ATTACK);
    gWolf.lunge = lunge;
    gWolf.isTargetLunge = body->focus != NULL;
    gWolf.lungeHit = false;
    gWolf.aerialLoop = false;
    gWolf.airborne = false;
    SetAttackCollider(play, body, NJUMP_RADIUS, NJUMP_HEIGHT, NJUMP_RADIUS_OFFSET,
                      finisher ? WOLF_ATTACK_STRONG : WOLF_ATTACK_WEAK);
    SetAnimTp(WANM_ATTACK_A_START, &kNjumpAerialAnm);
    AimLunge(body, lunge, &h, &v);
    gWolf.speedF = CLAMP(h, NJUMP_MIN_H, NJUMP_MAX_H);
    body->actor->velocity.y = TpSpeed(v);
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
    gWolf.comboWindow = TpFrames(COMBO_DURATION);
    PlayVoice(finisher ? "WL_V_ATTACK_L" : "WL_V_ATTACK_S");
    PlayVoice(finisher ? "WOLFATTACK_WIND_SCREW" : "WOLFATTACK_WIND_S");
}

void StartLungeLand(PlayState* play, WolfBody* body, bool slide, bool back) {
    SwitchProc(PROC_WOLF_JUMP_AT_LAND);
    gWolf.slide = slide;
    if (slide) {
        const TpAnm* anm = back ? &kLandBackSlideAnm : &kLandFrontSlideAnm;
        SetAnimTp(back ? WANM_ATTACK_A_END_BACK : WANM_ATTACK_A_END_FRONT, anm);
        gWolf.cancelFrame = anm->cancel;
        gWolf.speedF *= 0.5f;
    } else {
        SetAnimTp(WANM_ATTACK_A_END, &kLandNormalAnm);
        gWolf.pendingEffects |= PENDING_SMALL_LAND_FRONT_PAWS;
        gWolf.cancelFrame = kLandNormalAnm.cancel;
        gWolf.speedF = 0.0f;
    }
    gWolf.comboWindow = TpFrames(COMBO_DURATION);
    Player_PlaySfx(body->actor, WOLF_SFX_LAND);
}

void StartSpin(PlayState* play, WolfBody* body, bool right) {
    SwitchProc(PROC_WOLF_ROLL_ATTACK);
    SetAnimTp(right ? WANM_CUT_TURN_RIGHT : WANM_CUT_TURN_LEFT, &kRollAnm);
    SetAttackCollider(play, body, ROLL_RADIUS * 0.5f, ROLL_HEIGHT, 0.0f, WOLF_ATTACK_STRONG);
    gWolf.attackActive = false;
    gWolf.speedF = 0.0f;
    PlayVoice("WL_V_ATTACK_SPIN");
    PlayVoice("WOLFATTACK_WIND_L");
}

void StartAttackReverse(WolfBody* body) {
    SwitchProc(PROC_WOLF_ATTACK_REVERSE);
    gWolf.pendingEffects |= PENDING_WALL_REBOUND;
    SetAnim(WANM_ATTACK_RECOIL_START, 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.speedF = -JUMP_BACK_SPEED_H;
    body->actor->velocity.y = TpSpeed(JUMP_BACK_SPEED_V);
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
    gWolf.airborne = true;
    ResetCombo();
    Player_PlaySfx(body->actor, NA_SE_IT_SHIELD_BOUND);
    PlayVoice("WL_V_DAMAGE");
}

void StartSideStep(WolfBody* body, WolfHop hop) {
    s16 facing = gWolf.shapeYaw;

    SwitchProc(PROC_WOLF_SIDESTEP);
    gWolf.hop = hop;
    gWolf.airborne = false;
    if (hop == HOP_BACK) {
        SetAnimTp(WANM_BACK_JUMP_START, &kBackJumpAnm);
        gWolf.speedF = BACK_JUMP_H;
        body->actor->velocity.y = TpSpeed(BACK_JUMP_V);
        gWolf.moveYaw = (s16)(facing + 0x8000);
    } else {
        SetAnimTp(hop == HOP_LEFT ? WANM_SIDE_JUMP_L_START : WANM_SIDE_JUMP_R_START, &kSideJumpAnm);
        gWolf.speedF = SIDE_JUMP_H;
        body->actor->velocity.y = TpSpeed(SIDE_JUMP_V);
        gWolf.moveYaw = (s16)(facing + (hop == HOP_LEFT ? 0x4000 : -0x4000));
    }
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
    PlayVoice("WL_V_BREATH_JUMP");
}

static void StartSideStepLand(WolfBody* body) {
    const TpAnm* anm = gWolf.hop == HOP_BACK ? &kBackLandAnm : &kSideLandAnm;
    WolfAnim anim = gWolf.hop == HOP_BACK   ? WANM_BACK_JUMP_END
                    : gWolf.hop == HOP_LEFT ? WANM_SIDE_JUMP_L_END
                                            : WANM_SIDE_JUMP_R_END;

    SwitchProc(PROC_WOLF_SIDESTEP_LAND);
    gWolf.pendingEffects |= PENDING_SMALL_LAND_CENTER;
    SetAnimTp(anim, anm);
    gWolf.cancelFrame = anm->cancel;
    gWolf.speedF = 0.0f;
    Player_PlaySfx(body->actor, WOLF_SFX_LAND);
}

void UpdateWaitAttack(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, NOP_DECELERATION);
    ReserveCombo(in);
    if (gWolf.waitAttack != ATTACK_TAIL && DidAttackBounce()) {
        StartAttackReverse(body);
        return;
    }
    if (IsAnimDone()) {
        ResetCombo();
        if (gWolf.stopTimer <= 0) {
            gWolf.speedF = 0.0f;
            NextAction(play, body, in, false);
        } else if (!(gWolf.frame > gWolf.cancelFrame && NextAction(play, body, in, true))) {
            gWolf.stopTimer--;
        }
        return;
    }
    if (gWolf.frame > gWolf.cancelFrame) {
        if (!NextAction(play, body, in, true)) {
            ResetCombo();
        }
        return;
    }
    FaceLockOn(body);
    if (DidFramePass(gWolf.speedAddFrame)) {
        gWolf.speedF = gWolf.attackSpeed;
    }
    gWolf.attackActive = gWolf.frame >= gWolf.judgeStart && gWolf.frame < gWolf.judgeEnd;
}

void UpdateLunge(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (DidAttackHit()) {
        gWolf.lungeHit = true;
    }
    if (DidAttackBounce() && gWolf.airborne) {
        StartAttackReverse(body);
        return;
    }
    if (IsOnGround(body) && gWolf.airborne) {
        bool strong = gWolf.lunge == LUNGE_STRONG || gWolf.lunge == LUNGE_STRONG_FOLLOW_UP;
        bool slide = gWolf.comboCount == COMBO_FINISHER || strong;
        StartLungeLand(play, body, slide, gWolf.lunge == LUNGE_STRONG && gWolf.lungeHit);
        return;
    }
    gWolf.airborne = true;
    gWolf.comboWindow = TpFrames(COMBO_DURATION);
    if (IsAnimDone() && !gWolf.aerialLoop) {
        gWolf.aerialLoop = true;
        SetAnim(WANM_ATTACK_A, NJUMP_AERIAL_ANM_SPEED, 0.0f, -1.0f, kNjumpAerialAnm.interp);
    }
    gWolf.attackActive = true;
}

void UpdateLungeLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    ReserveCombo(in);
    if (!gWolf.slide) {
        ChaseF(&gWolf.speedF, 0.0f, NOP_DECELERATION);
        if (IsAnimDone()) {
            NextAction(play, body, in, false);
        } else if (gWolf.frame > gWolf.cancelFrame) {
            NextAction(play, body, in, true);
        }
        return;
    }
    ChaseF(&gWolf.speedF, 0.0f, LAND_SLIDE_DECEL);
    if (IsAnimDone()) {
        if (fabsf(gWolf.speedF) < LAND_SLIDE_STOP_SPEED) {
            NextAction(play, body, in, false);
        }
    } else if (gWolf.frame > gWolf.cancelFrame && gWolf.speedF <= LAND_SLIDE_CANCEL_SPEED) {
        NextAction(play, body, in, true);
    }
}

void UpdateSpin(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, NOP_DECELERATION);
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
        return;
    }
    if (gWolf.frame > kRollAnm.cancel) {
        NextAction(play, body, in, true);
        return;
    }
    gWolf.attackActive = gWolf.frame >= ROLL_ACTIVE_START && gWolf.frame < ROLL_ACTIVE_END;
    if (!gWolf.attackActive) {
        return;
    }
    if (!DidAttackHit()) {
        gWolf.speedF = ROLL_SPEED;
    }
    f32 radius = gAttackCylinder.dim.radius;
    Math_StepToF(&radius, TpLength(ROLL_RADIUS), TpLength(ROLL_RADIUS_STEP) * TpTicks());
    gAttackCylinder.dim.radius = (s16)radius;
}

void UpdateAttackReverse(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (gWolf.airborne) {
        if (IsOnGround(body) && body->actor->velocity.y <= 0.0f) {
            gWolf.airborne = false;
            gWolf.speedF = 0.0f;
            SetAnimTp(WANM_ATTACK_RECOIL_END, &kJumpBackLandAnm);
        }
        return;
    }
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kJumpBackLandAnm.cancel && (IsInputOn(in) || in->aPress || in->bPress)) {
        NextAction(play, body, in, true);
    }
}

void UpdateSideStep(PlayState* play, WolfBody* body, const WolfInput* in) {
    TurnShapeToLockOn(body);
    if (IsOnGround(body) && gWolf.airborne) {
        StartSideStepLand(body);
        return;
    }
    gWolf.airborne = true;
}

void UpdateSideStepLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    TurnShapeToLockOn(body);
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > gWolf.cancelFrame) {
        NextAction(play, body, in, true);
    }
}

bool TryAttack(PlayState* play, WolfBody* body, const WolfInput* in) {
    static const WolfWaitAttack secondHit[] = { ATTACK_BITE_RIGHT, ATTACK_BITE_RIGHT, ATTACK_BITE_RIGHT,
                                                ATTACK_BITE_LEFT, ATTACK_BITE_LEFT };
    static const WolfWaitAttack otherHit[] = { ATTACK_BITE_LEFT, ATTACK_BITE_LEFT, ATTACK_BITE_LEFT, ATTACK_BITE_RIGHT,
                                               ATTACK_BITE_RIGHT };

    if (gWolf.comboCount == COMBO_FINISHER) {
        ResetCombo();
    }
    gWolf.comboCount++;
    gWolf.comboReserved = false;
    WolfDir dir = GetCutDirection(in);
    bool hasTarget = body->focus != NULL;

    if (IsDashMode()) {
        gWolf.comboCount = COMBO_FINISHER;
        StartLunge(play, body, LUNGE_NORMAL);
    } else if (gWolf.comboCount == COMBO_FINISHER && !hasTarget) {
        if (dir == DIR_LEFT || dir == DIR_NONE) {
            StartWaitAttack(play, body, ATTACK_TAIL);
        } else {
            StartLunge(play, body, LUNGE_NORMAL);
        }
    } else if (gWolf.comboCount == COMBO_FINISHER) {
        if (dir == DIR_LEFT || dir == DIR_RIGHT) {
            StartSpin(play, body, dir == DIR_RIGHT);
        } else {
            StartLunge(play, body, dir == DIR_FORWARD ? LUNGE_NORMAL : LUNGE_STRONG);
        }
    } else if (gWolf.comboCount == 2) {
        StartWaitAttack(play, body, secondHit[dir]);
    } else if (gWolf.comboCount == 1 && dir == DIR_FORWARD) {
        StartLunge(play, body, LUNGE_NORMAL);
    } else {
        StartWaitAttack(play, body, otherHit[dir]);
    }
    return true;
}
