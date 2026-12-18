#include "rayman_carry.h"

#include <math.h>

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_enemy_trace.h"

// Rayman 2 states S151 lift, S99 idle carry, S100 carry walk, S115 B throw, S114 A throw, S152 catch, with their
// anims and ROM rates (out/states2/states.tsv).
#define ANIM_LIFT 223
#define ANIM_HOLD 199
#define ANIM_WALK 204
#define ANIM_THROW_FORWARD 206
#define ANIM_THROW_UP 208
#define ANIM_CATCH 224
#define LIFT_FRAMES 25.0f
#define FPS_LIFT 45.0f
#define FPS_HOLD 25.0f
#define FPS_WALK 30.0f
#define FPS_THROW_FORWARD 45.0f
#define FPS_THROW_UP 30.0f
#define FPS_CATCH 30.0f

// keg_carry.md §1: the lift (m10_w4, game clock 12325 to 12890) lasts 0.565 s, the throws and the catch their anims.
#define LIFT_SECONDS 0.565f
#define THROW_FORWARD_SECONDS (34.0f / FPS_THROW_FORWARD)
#define THROW_UP_SECONDS (25.0f / FPS_THROW_UP)
#define CATCH_SECONDS (11.0f / FPS_CATCH)
// The B throw lets go 0.5 s after the press (m10_t4), the A throw 0.33 s after it (m10_t2, clock 15832 to 16165).
#define THROW_FORWARD_RELEASE_SECONDS 0.5f
#define THROW_UP_RELEASE_SECONDS 0.33f
// Rayman 2 never sets a keg down; OoT's set-down is his lift played backwards, onto the floor a step ahead.
#define SET_DOWN_SECONDS LIFT_SECONDS
#define SET_DOWN_METRES 1.0f
#define SET_DOWN_WALL_MARGIN_METRES 0.3f
#define SET_DOWN_PROBE_METRES 0.5f
// The object's origin rides 1.58 m over his feet (m10_t2 keg) and 1.56 m (m10_p2 plum).
#define HANDS_METRES 1.57f
// keg_carry.md §1: lifted when he walks into it within 2.3-2.5 m, or lands within 2.3 m.
#define WALK_INTO_METRES 2.47f
#define LANDING_METRES 2.3f
#define IN_FRONT_BINANG 0x2AAA
#define SAME_FLOOR_METRES 0.6f
// m10_t2 caught the falling keg 4.26 m over his feet; the catch zone's width was not traced, the keg's own is used.
#define CATCH_TOP_METRES 4.3f
#define CATCH_BOTTOM_METRES 1.0f
#define CATCH_WIDTH_METRES 1.0f
// keg_carry.md §2: carry walk 4.8 m/s, reached in 0.6 s, stopped in 0.3 s.
#define WALK_SPEED 4.8f
#define WALK_ACCELERATION (WALK_SPEED / 0.6f)
#define WALK_DECELERATION (WALK_SPEED / 0.3f)
#define MOVING_SPEED 0.3f
// Rayman's own fall (rayman_body.c, ray_jh) and ground turn.
#define FALL_GRAVITY 34.7f
#define MAX_FALL_SPEED 24.0f
#define TURN_STEP 0x4000
#define STICK_RUN_MAGNITUDE 0.72f

#define SOUND_LIFT_GRUNT 82
#define SOUND_LIFT 20
#define SOUND_LIFT_END 157
#define SOUND_SWING 80
#define SOUND_THROW_FORWARD 22
#define SOUND_THROW_UP 140
#define SOUND_CATCH 130
#define SOUND_CATCH_VOICE 182
// m10_w4: the lift sounds come 0.155 s and 0.214 s in; m10_t2: the A swing 0.2 s after the press.
#define LIFT_SOUND_SECONDS 0.155f
#define LIFT_END_SOUND_SECONDS 0.214f
#define SWING_UP_SOUND_SECONDS 0.2f
// The aimed throw leads a moving target by its last frame's motion, refined over a few guesses at the flight time,
// and checks its arc for walls in this many straight pieces, the last one short of the target.
#define AIM_LEAD_PASSES 3
#define AIM_ARC_PIECES 12
#define AIM_ARC_CLEAR_SHARE 0.9f
#define AIM_MIN_HORIZONTAL 0.05f
// Faster than this (units a second) the target was put somewhere, not moved: it is not led.
#define AIM_MAX_LEAD_SPEED (20.0f * RAYMAN_GAME_UNITS_PER_METRE)

typedef enum CarryPhase {
    CARRY_NONE,
    CARRY_LIFT,
    CARRY_HOLD,
    CARRY_THROW_FORWARD,
    CARRY_THROW_UP,
    CARRY_CATCH,
    CARRY_SET_DOWN,
} CarryPhase;

typedef struct ThrowArc {
    Vec3f velocity;
    float seconds;
} ThrowArc;

typedef struct Carry {
    CarryPhase phase;
    float phaseSeconds;
    Actor* object;
    const RaymanCarryKind* kind;
    Vec3f liftFrom;
    Vec3f setDownAt;
    float speed;
    float verticalVelocity;
    int16_t facing;
    bool hasReleased;
    bool wasGrounded;
    uint32_t landedFrame;
} Carry;

static void UpdateCarry(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);
static bool IsAimed(const Player* player);

static const RaymanBodyMode kCarryMode = { "carry", UpdateCarry, NULL, false, RAYMAN_ACTION_THROW };
static Carry sCarry;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float GetDeltaSeconds(void) {
    return Rayman_GetDeltaSeconds();
}

static bool IsGrounded(const Player* player) {
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
}

static Vec3f GetHands(const Player* player) {
    if (sCarry.kind != NULL && sCarry.kind->getHoldPoint != NULL) {
        return sCarry.kind->getHoldPoint(player);
    }
    return (Vec3f){ player->actor.world.pos.x, player->actor.world.pos.y + ToUnits(HANDS_METRES),
                    player->actor.world.pos.z };
}

static bool HasCrossed(float seconds) {
    return sCarry.phaseSeconds >= seconds && sCarry.phaseSeconds - GetDeltaSeconds() < seconds;
}

static void EnterPhase(PlayState* play, CarryPhase phase) {
    static const uint16_t kAnims[] = { 0, ANIM_LIFT, ANIM_HOLD, ANIM_THROW_FORWARD, ANIM_THROW_UP, ANIM_CATCH };
    static const float kRates[] = { 0.0f, FPS_LIFT, FPS_HOLD, FPS_THROW_FORWARD, FPS_THROW_UP, FPS_CATCH };

    sCarry.phase = phase;
    sCarry.phaseSeconds = 0.0f;
    sCarry.hasReleased = false;
    if (phase != CARRY_NONE && phase < ARRAY_COUNT(kAnims)) {
        RaymanBody_PlayModeAnim(kAnims[phase], phase == CARRY_HOLD, kRates[phase]);
    }
    RaymanEnemyTrace_Log(play, "CARRY phase %d %s", phase, (sCarry.kind != NULL) ? sCarry.kind->name : "-");
}

static void Start(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind, CarryPhase phase) {
    sCarry.object = object;
    sCarry.kind = kind;
    sCarry.speed = 0.0f;
    sCarry.verticalVelocity = 0.0f;
    sCarry.facing = RaymanBody_GetFacing();
    RaymanBody_EnterMode(&kCarryMode);
    EnterPhase(context->play, phase);
}

static void Clear(void) {
    sCarry.phase = CARRY_NONE;
    sCarry.object = NULL;
    sCarry.kind = NULL;
}

static void Release(PlayState* play, Vec3f origin, Vec3f velocity) {
    sCarry.hasReleased = true;
    sCarry.kind->release(sCarry.object, play, origin, velocity);
    RaymanEnemyTrace_Log(play, "CARRY release %s at %.1f %.1f %.1f vel %.2f %.2f %.2f", sCarry.kind->name, origin.x,
                         origin.y, origin.z, velocity.x, velocity.y, velocity.z);
}

void RaymanCarry_Watch(const RaymanPowerupContext* context) {
    const bool isGrounded = IsGrounded(context->player);

    if (isGrounded && !sCarry.wasGrounded) {
        sCarry.landedFrame = context->play->gameplayFrames;
    }
    sCarry.wasGrounded = isGrounded;
    RaymanCarry_DropIfKnockedOut(context->play);
}

void RaymanCarry_DropIfKnockedOut(PlayState* play) {
    if (sCarry.phase == CARRY_NONE || RaymanBody_IsInMode(&kCarryMode)) {
        return;
    }
    if (!sCarry.hasReleased) {
        Release(play, GetHands(GET_PLAYER(play)), (Vec3f){ 0.0f, 0.0f, 0.0f });
    }
    RaymanEnemyTrace_Log(play, "CARRY knocked out of it");
    Clear();
}

bool RaymanCarry_Hold(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind) {
    if (sCarry.phase != CARRY_NONE || !context->isOnGround) {
        return false;
    }
    Start(context, object, kind, CARRY_HOLD);
    return true;
}

static bool IsInFront(const Player* player, const Actor* object) {
    const int16_t toObject = Math_Vec3f_Yaw((Vec3f*)&player->actor.world.pos, (Vec3f*)&object->world.pos);

    return ABS((int16_t)(toObject - RaymanBody_GetFacing())) < IN_FRONT_BINANG;
}

bool RaymanCarry_TryPickUp(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind) {
    Player* player = context->player;
    const float distance = Math_Vec3f_DistXZ(&player->actor.world.pos, &object->world.pos);
    const float rise = fabsf(object->world.pos.y - player->actor.world.pos.y);
    const bool hasJustLanded = sCarry.landedFrame == context->play->gameplayFrames;
    const bool isWalkingInto = player->linearVelocity > 0.0f && distance <= ToUnits(WALK_INTO_METRES) &&
                               IsInFront(player, object);

    if (sCarry.phase != CARRY_NONE || !context->isOnGround || rise > ToUnits(SAME_FLOOR_METRES)) {
        return false;
    }
    if (!isWalkingInto && !(hasJustLanded && distance <= ToUnits(LANDING_METRES))) {
        return false;
    }
    Start(context, object, kind, CARRY_LIFT);
    sCarry.liftFrom = object->world.pos;
    RaymanEnemyTrace_Log(context->play, "CARRY pick up %s at %.2f m landed %d", kind->name,
                         distance / RAYMAN_GAME_UNITS_PER_METRE, hasJustLanded);
    return true;
}

bool RaymanCarry_Lift(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind) {
    if (sCarry.phase != CARRY_NONE || !context->isOnGround) {
        return false;
    }
    Start(context, object, kind, CARRY_LIFT);
    sCarry.liftFrom = object->world.pos;
    RaymanEnemyTrace_Log(context->play, "CARRY lift %s", kind->name);
    return true;
}

bool RaymanCarry_TryCatch(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind,
                          Vec3f objectOrigin, bool isFalling) {
    Vec3f feet = context->player->actor.world.pos;
    const float height = (objectOrigin.y - feet.y) / RAYMAN_GAME_UNITS_PER_METRE;
    const float distance = Math_Vec3f_DistXZ(&feet, &objectOrigin) / RAYMAN_GAME_UNITS_PER_METRE;

    if (sCarry.phase != CARRY_NONE || !isFalling || !context->isOnGround) {
        return false;
    }
    if (distance > CATCH_WIDTH_METRES || height > CATCH_TOP_METRES || height < CATCH_BOTTOM_METRES) {
        return false;
    }
    Start(context, object, kind, CARRY_CATCH);
    RaymanAudio_PlayBankSound(SOUND_CATCH, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_CATCH_VOICE, 1.0f);
    RaymanEnemyTrace_Log(context->play, "CARRY catch %s at %.2f m over his feet", kind->name, height);
    return true;
}

bool RaymanCarry_IsHolding(const Actor* object) {
    return sCarry.phase != CARRY_NONE && sCarry.object == object && !sCarry.hasReleased;
}

bool RaymanCarry_IsBusy(void) {
    return sCarry.phase != CARRY_NONE;
}

bool RaymanCarry_IsStandingWith(const Actor* object) {
    const Player* player = (gPlayState != NULL) ? GET_PLAYER(gPlayState) : NULL;

    return RaymanCarry_IsHolding(object) && sCarry.phase == CARRY_HOLD && sCarry.speed < MOVING_SPEED &&
           player != NULL && IsGrounded(player);
}

void RaymanCarry_Forget(void) {
    Clear();
}

static void Walk(PlayState* play, float stickMagnitude, int16_t stickYaw) {
    const float target = fminf(stickMagnitude / STICK_RUN_MAGNITUDE, 1.0f) * WALK_SPEED;
    const float step = ((target > sCarry.speed) ? WALK_ACCELERATION : WALK_DECELERATION) * GetDeltaSeconds();

    if (stickMagnitude > 0.0f) {
        Math_ScaledStepToS(&sCarry.facing, stickYaw, TURN_STEP);
    }
    Math_StepToF(&sCarry.speed, target, step);
    RaymanBody_PlayModeAnim((sCarry.speed >= MOVING_SPEED) ? ANIM_WALK : ANIM_HOLD, true,
                            (sCarry.speed >= MOVING_SPEED) ? FPS_WALK : FPS_HOLD);
}

static void HoldObject(Player* player) {
    sCarry.kind->hold(sCarry.object, GetHands(player), sCarry.facing);
}

static Vec3f Lerp(Vec3f from, Vec3f to, float share) {
    return (Vec3f){ from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share,
                    from.z + (to.z - from.z) * share };
}

static void UpdateLift(PlayState* play, Player* player) {
    const float progress = fminf(sCarry.phaseSeconds / LIFT_SECONDS, 1.0f);

    sCarry.kind->hold(sCarry.object, Lerp(sCarry.liftFrom, GetHands(player), progress), sCarry.facing);
    if (HasCrossed(LIFT_SOUND_SECONDS)) {
        RaymanAudio_PlayBankSound(SOUND_LIFT_GRUNT, 1.0f);
        RaymanAudio_PlayBankSound(SOUND_LIFT, 1.0f);
    }
    if (HasCrossed(LIFT_END_SOUND_SECONDS)) {
        RaymanAudio_PlayBankSound(SOUND_LIFT_END, 1.0f);
    }
    if (sCarry.phaseSeconds >= LIFT_SECONDS) {
        EnterPhase(play, CARRY_HOLD);
    }
}

static bool CanSetDown(void) {
    return sCarry.speed < MOVING_SPEED && sCarry.kind->canSetDown != NULL && sCarry.kind->canSetDown(sCarry.object);
}

// A step ahead on his floor, short of any wall in the way.
static Vec3f GetSetDownSpot(PlayState* play, const Player* player) {
    const float yaw = sCarry.facing * (RAYMAN_PI / 32768.0f);
    const Vec3f feet = player->actor.world.pos;
    Vec3f from = { feet.x, feet.y + ToUnits(SET_DOWN_PROBE_METRES), feet.z };
    Vec3f to = { feet.x + sinf(yaw) * ToUnits(SET_DOWN_METRES), from.y, feet.z + cosf(yaw) * ToUnits(SET_DOWN_METRES) };
    CollisionPoly* poly;
    Vec3f wall;
    int32_t bgId;
    float reach = SET_DOWN_METRES;

    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &wall, &poly, true, false, false, true, &bgId)) {
        reach = fmaxf(Math_Vec3f_DistXZ(&from, &wall) / RAYMAN_GAME_UNITS_PER_METRE - SET_DOWN_WALL_MARGIN_METRES,
                      0.0f);
    }
    return (Vec3f){ feet.x + sinf(yaw) * ToUnits(reach), feet.y, feet.z + cosf(yaw) * ToUnits(reach) };
}

static void StartSetDown(PlayState* play, Player* player) {
    sCarry.speed = 0.0f;
    sCarry.setDownAt = GetSetDownSpot(play, player);
    EnterPhase(play, CARRY_SET_DOWN);
}

static void UpdateHold(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    const uint16_t pressed = play->state.input[0].press.button;

    HoldObject(player);
    if ((pressed & BTN_B) && CanSetDown()) {
        StartSetDown(play, player);
        return;
    }
    if (pressed & BTN_B) {
        if (IsAimed(player)) {
            sCarry.facing = Actor_WorldYawTowardActor(&player->actor, player->focusActor);
        }
        RaymanAudio_PlayBankSound(SOUND_SWING, 1.0f);
        sCarry.speed = 0.0f;
        EnterPhase(play, CARRY_THROW_FORWARD);
        return;
    }
    if (pressed & BTN_A) {
        sCarry.speed = 0.0f;
        EnterPhase(play, CARRY_THROW_UP);
        return;
    }
    Walk(play, stickMagnitude, stickYaw);
}

static void FinishThrow(PlayState* play, float throwSeconds) {
    if (sCarry.phaseSeconds < throwSeconds) {
        return;
    }
    RaymanEnemyTrace_Log(play, "CARRY throw over");
    Clear();
    RaymanBody_Stand();
}

static Vec3f GetReleasePoint(const Player* player) {
    if (sCarry.kind->getHoldPoint != NULL) {
        return sCarry.kind->getHoldPoint(player);
    }
    return (Vec3f){ player->actor.world.pos.x, player->actor.world.pos.y + ToUnits(sCarry.kind->releaseHeight),
                    player->actor.world.pos.z };
}

static bool IsAimed(const Player* player) {
    return sCarry.kind->aimGravity > 0.0f && player->focusActor != NULL;
}

// The arc at `speed` m/s from `from` through `to`: the low one, or the high one when `isHigh`; false out of reach.
static bool SolveArc(Vec3f from, Vec3f to, bool isHigh, ThrowArc* arc) {
    const float speed = sqrtf(SQ(sCarry.kind->forwardSpeed) + SQ(sCarry.kind->forwardRise));
    const float gravity = sCarry.kind->aimGravity;
    const float across = fmaxf(Math_Vec3f_DistXZ(&from, &to) / RAYMAN_GAME_UNITS_PER_METRE, AIM_MIN_HORIZONTAL);
    const float rise = (to.y - from.y) / RAYMAN_GAME_UNITS_PER_METRE;
    const float discriminant = SQ(SQ(speed)) - gravity * (gravity * SQ(across) + 2.0f * rise * SQ(speed));

    if (discriminant < 0.0f) {
        return false;
    }

    const float root = isHigh ? sqrtf(discriminant) : -sqrtf(discriminant);
    const float angle = atanf((SQ(speed) + root) / (gravity * across));
    const float yaw = Math_Vec3f_Yaw(&from, &to) * (RAYMAN_PI / 32768.0f);

    arc->velocity = (Vec3f){ sinf(yaw) * speed * cosf(angle), speed * sinf(angle), cosf(yaw) * speed * cosf(angle) };
    arc->seconds = across / (speed * cosf(angle));
    return true;
}

// Out of reach the throw goes as far as it can toward the target: the farthest angle from that height.
static ThrowArc GetFarthestArc(Vec3f from, Vec3f to) {
    const float speed = sqrtf(SQ(sCarry.kind->forwardSpeed) + SQ(sCarry.kind->forwardRise));
    const float gravity = sCarry.kind->aimGravity;
    const float drop = (from.y - to.y) / RAYMAN_GAME_UNITS_PER_METRE;
    const float level = SQ(speed) + 2.0f * gravity * drop;
    const float angle = (level > 0.0f) ? atanf(speed / sqrtf(level)) : RAYMAN_PI / 4.0f;
    const float yaw = Math_Vec3f_Yaw(&from, &to) * (RAYMAN_PI / 32768.0f);
    const float across = Math_Vec3f_DistXZ(&from, &to) / RAYMAN_GAME_UNITS_PER_METRE;

    return (ThrowArc){ { sinf(yaw) * speed * cosf(angle), speed * sinf(angle), cosf(yaw) * speed * cosf(angle) },
                       across / (speed * cosf(angle)) };
}

static Vec3f GetArcPoint(Vec3f from, const ThrowArc* arc, float seconds) {
    const float units = RAYMAN_GAME_UNITS_PER_METRE;
    const float fall = 0.5f * sCarry.kind->aimGravity * SQ(seconds);

    return (Vec3f){ from.x + arc->velocity.x * seconds * units,
                    from.y + (arc->velocity.y * seconds - fall) * units,
                    from.z + arc->velocity.z * seconds * units };
}

static bool IsArcClear(PlayState* play, Vec3f from, const ThrowArc* arc) {
    Vec3f start = from;

    for (int32_t piece = 1; piece <= AIM_ARC_PIECES; piece++) {
        Vec3f end = GetArcPoint(from, arc, arc->seconds * AIM_ARC_CLEAR_SHARE * piece / AIM_ARC_PIECES);
        CollisionPoly* poly;
        Vec3f hit;
        int32_t bgId;

        if (BgCheck_EntityLineTest1(&play->colCtx, &start, &end, &hit, &poly, true, true, true, true, &bgId)) {
            return false;
        }
        start = end;
    }
    return true;
}

// The low arc unless a wall or ceiling cuts it, then the high one; out of reach, the farthest throw toward it.
static ThrowArc ChooseArc(PlayState* play, Vec3f from, Vec3f to) {
    ThrowArc low;
    ThrowArc high;

    if (!SolveArc(from, to, false, &low)) {
        return GetFarthestArc(from, to);
    }
    if (IsArcClear(play, from, &low) || !SolveArc(from, to, true, &high) || !IsArcClear(play, from, &high)) {
        return low;
    }
    return high;
}

// Enemies update after the player, so their last move is still where they were against where they are.
static Vec3f GetTargetVelocity(const Actor* target) {
    const float perSecond = 1.0f / GetDeltaSeconds();
    const Vec3f velocity = { (target->world.pos.x - target->prevPos.x) * perSecond,
                             (target->world.pos.y - target->prevPos.y) * perSecond,
                             (target->world.pos.z - target->prevPos.z) * perSecond };

    if (sqrtf(SQ(velocity.x) + SQ(velocity.y) + SQ(velocity.z)) > AIM_MAX_LEAD_SPEED) {
        return (Vec3f){ 0.0f, 0.0f, 0.0f };
    }
    return velocity;
}

static ThrowArc AimAtTarget(PlayState* play, const Player* player) {
    const Actor* target = player->focusActor;
    const Vec3f from = GetReleasePoint(player);
    const Vec3f motion = GetTargetVelocity(target);
    Vec3f to = target->focus.pos;
    ThrowArc arc = ChooseArc(play, from, to);

    for (int32_t pass = 0; pass < AIM_LEAD_PASSES; pass++) {
        to = (Vec3f){ target->focus.pos.x + motion.x * arc.seconds, target->focus.pos.y + motion.y * arc.seconds,
                      target->focus.pos.z + motion.z * arc.seconds };
        arc = ChooseArc(play, from, to);
    }
    RaymanEnemyTrace_Log(play, "CARRY aim target %04X at %.1f %.1f %.1f lead %.1f %.1f %.1f flight %.2f s",
                         target->id, target->focus.pos.x, target->focus.pos.y, target->focus.pos.z, to.x, to.y, to.z,
                         arc.seconds);
    return arc;
}

static Vec3f GetPlainThrowVelocity(void) {
    const float yaw = sCarry.facing * (RAYMAN_PI / 32768.0f);

    return (Vec3f){ sinf(yaw) * sCarry.kind->forwardSpeed, sCarry.kind->forwardRise,
                    cosf(yaw) * sCarry.kind->forwardSpeed };
}

static void UpdateThrowForward(PlayState* play, Player* player) {
    if (sCarry.phaseSeconds < THROW_FORWARD_RELEASE_SECONDS) {
        HoldObject(player);
    } else if (!sCarry.hasReleased) {
        Vec3f velocity = GetPlainThrowVelocity();

        if (IsAimed(player)) {
            velocity = AimAtTarget(play, player).velocity;
            sCarry.facing = (int16_t)(atan2f(velocity.x, velocity.z) * RAYMAN_BINANG_PER_RADIAN);
        }
        RaymanAudio_PlayBankSound(SOUND_THROW_FORWARD, 1.0f);
        Release(play, GetReleasePoint(player), velocity);
    }
    FinishThrow(play, THROW_FORWARD_SECONDS);
}

static void UpdateThrowUp(PlayState* play, Player* player) {
    if (HasCrossed(SWING_UP_SOUND_SECONDS)) {
        RaymanAudio_PlayBankSound(SOUND_SWING, 1.0f);
    }
    if (sCarry.phaseSeconds < THROW_UP_RELEASE_SECONDS) {
        HoldObject(player);
    } else if (!sCarry.hasReleased) {
        RaymanAudio_PlayBankSound(SOUND_THROW_UP, 1.0f);
        Release(play, GetReleasePoint(player), (Vec3f){ 0.0f, sCarry.kind->upSpeed, 0.0f });
    }
    FinishThrow(play, THROW_UP_SECONDS);
}

static void UpdateCatch(PlayState* play, Player* player) {
    HoldObject(player);
    if (sCarry.phaseSeconds >= CATCH_SECONDS) {
        EnterPhase(play, CARRY_HOLD);
    }
}

static void UpdateSetDown(PlayState* play, Player* player) {
    const float progress = fminf(sCarry.phaseSeconds / SET_DOWN_SECONDS, 1.0f);

    RaymanBody_ShowModeAnimFrame(ANIM_LIFT, (1.0f - progress) * LIFT_FRAMES);
    if (progress < 1.0f) {
        sCarry.kind->hold(sCarry.object, Lerp(GetHands(player), sCarry.setDownAt, progress), sCarry.facing);
        return;
    }
    Release(play, sCarry.setDownAt, (Vec3f){ 0.0f, 0.0f, 0.0f });
    RaymanEnemyTrace_Log(play, "CARRY set down");
    Clear();
    RaymanBody_Stand();
}

static void StepPhase(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    switch (sCarry.phase) {
        case CARRY_LIFT:
            UpdateLift(play, player);
            break;
        case CARRY_HOLD:
            UpdateHold(play, player, stickMagnitude, stickYaw);
            break;
        case CARRY_THROW_FORWARD:
            UpdateThrowForward(play, player);
            break;
        case CARRY_THROW_UP:
            UpdateThrowUp(play, player);
            break;
        case CARRY_CATCH:
            UpdateCatch(play, player);
            break;
        case CARRY_SET_DOWN:
            UpdateSetDown(play, player);
            break;
        default:
            RaymanEnemyTrace_Log(play, "CARRY unexpected phase %d", sCarry.phase);
            Clear();
            RaymanBody_Stand();
            break;
    }
}

// Rayman keeps his own fall under the object: carrying never jumps, as A throws.
static void UpdateCarry(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    sCarry.phaseSeconds += GetDeltaSeconds();
    if (IsGrounded(player)) {
        sCarry.verticalVelocity = 0.0f;
    } else {
        sCarry.verticalVelocity = fmaxf(sCarry.verticalVelocity - FALL_GRAVITY * GetDeltaSeconds(), -MAX_FALL_SPEED);
    }
    StepPhase(play, player, stickMagnitude, stickYaw);
    if (!RaymanBody_IsInMode(&kCarryMode)) {
        return;
    }
    RaymanBody_SetModeMotion(METRES_PER_SECOND(sCarry.speed), sCarry.facing, sCarry.facing,
                             METRES_PER_SECOND(sCarry.verticalVelocity));
    if (sCarry.phase == CARRY_HOLD) {
        RaymanEnemyTrace_Log(play, "CARRY walk speed %.2f pos %.1f %.1f %.1f", sCarry.speed, player->actor.world.pos.x,
                             player->actor.world.pos.y, player->actor.world.pos.z);
    }
}
