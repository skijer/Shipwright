#include "wolf_internal.h"

static f32 GetEffectScale(void);
static void SpawnPawEffect(PlayState* play, Actor* actor, s32 paw, WolfFootEffect effect, f32 drop);
static void SpawnPawStrikes(PlayState* play, Actor* actor, const f32* frames, s32 count, s32 firstPaw);
static void SpawnStrideEffects(PlayState* play, Actor* actor);
static void SpawnSlideEffects(PlayState* play, Actor* actor);
static void SpawnPendingEffects(PlayState* play, Actor* actor);
static void SpawnHitEffects(PlayState* play);
static s32 FindTailTip(void);
static void ExtendTailTrail(PlayState* play, Actor* actor);
static void ExtendSpinTrail(PlayState* play, Actor* actor);
static void UpdateAttackEffects(PlayState* play, Actor* actor);

// l_wolfFootOnFrame[1] and procWolfDash's strike frames, in TP animation frames.
static const f32 kRunPawStrikeFrames[4] = { 10.0f, 12.0f, 7.0f, 3.0f };

static const f32 kDashBackPawFrames[2] = { 2.5f, 14.0f };

static const f32 kDashFrontPawFrames[2] = { 8.0f, 16.5f };

static f32 GetEffectScale(void) {
    return RenderScale() / DEFAULT_RENDER_SCALE;
}

static void SpawnPawEffect(PlayState* play, Actor* actor, s32 paw, WolfFootEffect effect, f32 drop) {
    Vec3f pos;
    if (GetPawWorldPos(actor, paw, &pos)) {
        pos.y -= drop;
        WolfEffects_SpawnFoot(play, actor, &pos, effect, GetEffectScale());
    }
}

static void SpawnPawStrikes(PlayState* play, Actor* actor, const f32* frames, s32 count, s32 firstPaw) {
    for (s32 i = 0; i < count; i++) {
        if (DidFramePass(frames[i])) {
            SpawnPawEffect(play, actor, firstPaw, WOLF_FOOT_RUN, 0.0f);
            SpawnPawEffect(play, actor, firstPaw + 1, WOLF_FOOT_RUN, 0.0f);
        }
    }
}

// setBlendWolfMoveAnime and procWolfDash: only a running gait and the A-dash raise dust, one puff per strike.
static void SpawnStrideEffects(PlayState* play, Actor* actor) {
    if (gWolf.proc == PROC_WOLF_DASH) {
        SpawnPawStrikes(play, actor, kDashBackPawFrames, ARRAY_COUNT(kDashBackPawFrames), PAW_BACK_LEFT);
        SpawnPawStrikes(play, actor, kDashFrontPawFrames, ARRAY_COUNT(kDashFrontPawFrames), PAW_FRONT_LEFT);
        return;
    }
    if (gWolf.proc != PROC_WOLF_MOVE || !gWolf.isRunBlend) {
        return;
    }
    for (s32 paw = 0; paw < 4; paw++) {
        if (DidFramePass(kRunPawStrikeFrames[paw])) {
            SpawnPawEffect(play, actor, paw, WOLF_FOOT_RUN, 0.0f);
        }
    }
}

static void SpawnSlideEffects(PlayState* play, Actor* actor) {
    bool isSkidding = gWolf.proc == PROC_WOLF_SLIP && fabsf(gWolf.speedF) > SLIP_EFFECT_MIN_SPEED &&
                      gWolf.frame >= SLIP_EFFECT_START_FRAME;
    bool isSliding = (gWolf.proc == PROC_WOLF_JUMP_AT_LAND && gWolf.slide) || gWolf.proc == PROC_WOLF_LOCK_ATTACK_TURN;
    f32 scale = GetEffectScale();
    if (isSkidding) {
        for (s32 paw = 0; paw < 4; paw++) {
            SpawnPawEffect(play, actor, paw, WOLF_FOOT_SLIP, TpLength(SLIP_EFFECT_PAW_DROP));
        }
    } else if (isSliding && fabsf(gWolf.speedF) > SLIDE_EFFECT_MIN_SPEED) {
        WolfEffects_SpawnFoot(play, actor, &actor->world.pos, WOLF_FOOT_SLIP, scale);
    }
}

static void SpawnPendingEffects(PlayState* play, Actor* actor) {
    u32 pending = gWolf.pendingEffects;
    f32 scale = GetEffectScale();
    gWolf.pendingEffects = 0;
    if (pending & PENDING_LAND) {
        WolfEffects_SpawnFoot(play, actor, &actor->world.pos, WOLF_FOOT_LAND, scale);
    }
    if (pending & PENDING_SMALL_LAND_CENTER) {
        WolfEffects_SpawnFoot(play, actor, &actor->world.pos, WOLF_FOOT_SMALL_LAND, scale);
    }
    if (pending & (PENDING_SMALL_LAND_FRONT_LEFT | PENDING_SMALL_LAND_FRONT_PAWS)) {
        SpawnPawEffect(play, actor, PAW_FRONT_LEFT, WOLF_FOOT_SMALL_LAND, 0.0f);
    }
    if (pending & PENDING_SMALL_LAND_FRONT_PAWS) {
        SpawnPawEffect(play, actor, PAW_FRONT_RIGHT, WOLF_FOOT_SMALL_LAND, 0.0f);
    }
    if (pending & PENDING_LOCK_DASH) {
        WolfEffects_SpawnLockDash(play, &actor->world.pos, scale);
    }
    if (pending & PENDING_WALL_REBOUND) {
        Vec3f contact = actor->focus.pos;
        contact.x += Math_SinS(gWolf.shapeYaw) * TpLength(gWolf.radiusOffset);
        contact.z += Math_CosS(gWolf.shapeYaw) * TpLength(gWolf.radiusOffset);
        WolfEffects_SpawnWallRebound(play, &contact);
    }
}

// Hit marks 1 come from OoT's collision; TP's strong hits (mark 3) add a bigger star and a burst.
static void SpawnHitEffects(PlayState* play) {
    bool isHit = DidAttackHit();
    bool isStrong = WOLF_AT_DAMAGE(gAttackCylinder).damage >= DAMAGE_STRONG / WOLF_HIT_DAMAGE_DIVISOR;
    Actor* struck = gAttackCylinder.base.at;
    if (isHit && !gWolf.wasAttackHit && isStrong && struck != NULL) {
        WolfEffects_SpawnStrongHit(play, &struck->focus.pos, GetEffectScale());
    }
    gWolf.wasAttackHit = isHit;
}

static s32 FindTailTip(void) {
    s32 tip = TAIL_ROOT_BONE;
    for (u32 bone = 0; bone < gWolfModel.boneCount; bone++) {
        if (gWolfModel.boneParent[bone] == tip) {
            tip = (s32)bone;
            bone = 0;
        }
    }
    return tip;
}

static void ExtendTailTrail(PlayState* play, Actor* actor) {
    Vec3f root;
    Vec3f tip;
    if (GetJointWorldPos(actor, TAIL_ROOT_BONE, &root) && GetJointWorldPos(actor, FindTailTip(), &tip)) {
        WolfEffects_ExtendTrail(play, &root, &tip);
    }
}

// setWolfRollAttackEffect's ring: two points sweep the spin's reach around the wolf.
static void ExtendSpinTrail(PlayState* play, Actor* actor) {
    f32 progress = (gWolf.frame - ROLL_ACTIVE_START) / (ROLL_ACTIVE_END - ROLL_ACTIVE_START);
    bool isRight = gWolf.anim == WANM_CUT_TURN_RIGHT;
    s16 angle = (s16)(gWolf.shapeYaw + (isRight ? -1.0f : 1.0f) * progress * 65536.0f);
    f32 outer = gAttackCylinder.dim.radius;
    f32 inner = outer * 0.4f;
    f32 height = actor->world.pos.y + TpLength(SPIN_EFFECT_HEIGHT);
    Vec3f from = { actor->world.pos.x + Math_SinS(angle) * inner, height,
                   actor->world.pos.z + Math_CosS(angle) * inner };
    Vec3f to = { actor->world.pos.x + Math_SinS(angle) * outer, height, actor->world.pos.z + Math_CosS(angle) * outer };
    WolfEffects_ExtendTrail(play, &from, &to);
}

static void UpdateAttackEffects(PlayState* play, Actor* actor) {
    bool isTargetLunge = gWolf.proc == PROC_WOLF_JUMP_ATTACK && gWolf.isTargetLunge;
    bool isLockAttack = gWolf.proc == PROC_WOLF_LOCK_ATTACK || gWolf.proc == PROC_WOLF_LOCK_ATTACK_TURN;
    Vec3f neck;
    if (isTargetLunge && GetJointWorldPos(actor, NECK_BONE, &neck)) {
        WolfEffects_SpawnLungeAura(play, &neck, GetEffectScale());
    }
    if (isTargetLunge || isLockAttack) {
        ExtendTailTrail(play, actor);
    } else if (gWolf.proc == PROC_WOLF_ROLL_ATTACK && gWolf.attackActive) {
        ExtendSpinTrail(play, actor);
    } else {
        WolfEffects_CutTrail();
    }
}

void SpawnWolfEffects(PlayState* play, Actor* actor) {
    SpawnPendingEffects(play, actor);
    SpawnStrideEffects(play, actor);
    SpawnSlideEffects(play, actor);
    SpawnHitEffects(play);
    UpdateAttackEffects(play, actor);
}
