#include "rayman_body.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_anim.h"
#include "rayman_audio.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist.h"
#include "rayman_fist_tier.h"
#include "rayman_hurt.h"
#include "rayman_item_get.h"
#include "rayman_items.h"
#include "rayman_lift.h"
#include "rayman_link_hands.h"
#include "rayman_mask.h"
#include "rayman_model.h"
#include "rayman_moves.h"
#include "rayman_net.h"
#include "rayman_peer.h"
#include "rayman_pose_blend.h"
#include "rayman_powerups.h"
#include "rayman_retarget.h"
#include "rayman_shell_ride.h"
#include "rayman_super_helicopter.h"

#define NO_ANIM 0xFFFF
#define NO_SCENE (-1)
// The game's relative stick (PadUtils_UpdateRelXY) tops out here on each axis.
#define STICK_FULL 60.0f
#define STICK_DEAD_ZONE 0.12f
// Link moved further than Rayman can in a frame: a void out, a respawn or a warp put him there.
#define TELEPORT_DISTANCE 60.0f

// Measured in Rayman 2 N64 (BizHawk traces in rayman2-spike/bizhawk/runs/ray, and the recomp before them).
#define RUN_SPEED METRES_PER_SECOND(10.0f)
// Stick sweep (ray_stick*): Rayman walks (A40) up to 5.4 m/s, jogs (A20) up to 7.4 m/s, runs (A60) above.
#define WALK_TO_JOG_SPEED METRES_PER_SECOND(5.4f)
#define JOG_TO_RUN_SPEED METRES_PER_SECOND(7.4f)
// Speed grows linearly with the stick up to full run at 48 of the N64 stick's raw range, which the game's relative
// stick reaches at this share of STICK_FULL.
#define STICK_RUN_MAGNITUDE 0.72f
#define GROUND_ACCELERATION METRES_PER_SECOND_SQUARED(64.0f)
#define GROUND_DECELERATION METRES_PER_SECOND_SQUARED(64.0f)
#define GROUND_TURN_STEP 0x4000
#define AIR_TURN_STEP 0x1400
#define STANDING_JUMP_SPEED METRES_PER_SECOND(2.4f)
// ray_jh*: the jump keeps its take-off speed for 0.07 s, up to 0.2 s while A is held, then falls under gravity; a tap
// peaks at 3.4 m after 0.47 s, a held jump at 4.9 m after 0.62 s, running or standing. 13.1 m/s fits that at 20 fps.
#define JUMP_VELOCITY METRES_PER_SECOND(13.1f)
#define JUMP_BOOST_MIN_FRAMES 1.4f
#define JUMP_BOOST_MAX_FRAMES 4.0f
#define GRAVITY_RISING METRES_PER_SECOND_SQUARED(-32.0f)
#define GRAVITY_FALLING METRES_PER_SECOND_SQUARED(-34.7f)
#define TERMINAL_VELOCITY METRES_PER_SECOND(-24.0f)
// ray_hang_side: about 0.55 s into a fall Rayman switches to his long fall, which drops at a steady 15.3 m/s.
#define LONG_FALL_TRIGGER_VELOCITY METRES_PER_SECOND(-19.2f)
#define LONG_FALL_VELOCITY METRES_PER_SECOND(-15.3f)
#define AIR_ACCELERATION METRES_PER_SECOND_SQUARED(16.0f)
// ray_runjump_*: a running jump covers its whole flight at 8.25 m/s.
#define AIR_MAX_SPEED METRES_PER_SECOND(8.25f)
// helicopter.md (m7_s4, timed on the game clock): the helicopter sinks at 4.0 m/s and drifts at 5 m/s. Both
// helicopters play A55 at 30 fps, its state's ROM rate (m7_s4 clocks 24 frames in 0.75-0.81 s).
#define HELICOPTER_FALL METRES_PER_SECOND(-4.0f)
#define HELICOPTER_FPS 30.0f
#define HELICOPTER_BRAKE METRES_PER_SECOND_SQUARED(12.8f)
#define HELICOPTER_SPEED METRES_PER_SECOND(5.0f)
#define HELICOPTER_ACCELERATION METRES_PER_SECOND_SQUARED(9.6f)
// super_helicopter.md (bizhawk/runs/m7/m7_s1, m7_s3): A held climbs at 10 m/s; let go, the climb slows by 6.8 m/s²
// into a steady 10 m/s descent; A again speeds it back up by 8.5 m/s².
#define SUPER_HELICOPTER_CLIMB METRES_PER_SECOND(10.0f)
#define SUPER_HELICOPTER_DESCENT METRES_PER_SECOND(-10.0f)
#define SUPER_HELICOPTER_RELEASE_DECAY METRES_PER_SECOND_SQUARED(6.8f)
#define SUPER_HELICOPTER_PRESS_ACCELERATION METRES_PER_SECOND_SQUARED(8.5f)
#define STRAFE_SPEED METRES_PER_SECOND(6.8f)
#define STRAFE_JUMP_VELOCITY METRES_PER_SECOND(13.6f)
#define STRAFE_JUMP_SPEED METRES_PER_SECOND(6.8f)
// ray_swim_*: swimming builds up to 9.5 m/s on the surface and 9 m/s underwater over about 1.3 s.
#define SWIM_SPEED METRES_PER_SECOND(9.5f)
#define SWIM_UNDER_SPEED METRES_PER_SECOND(9.0f)
#define SWIM_ACCELERATION METRES_PER_SECOND_SQUARED(7.0f)
#define SWIM_DECELERATION METRES_PER_SECOND_SQUARED(16.0f)
#define SWIM_VERTICAL_SPEED METRES_PER_SECOND(3.2f)
#define SWIM_VERTICAL_ACCELERATION METRES_PER_SECOND_SQUARED(9.6f)
#define SWIM_ENTER_DEPTH 40.0f
// Rayman treads water with his head out: his feet hang this far below the surface.
#define SWIM_FLOAT_DEPTH 32.0f
// runs/snd/snd_hs_*, snd_hm_*: hit, Rayman turns to face the attacker and slides along its push (rayman_hurt.c) for
// the whole hurt anim; in the air he pops up 0.75 m instead and does not slide.
#define HURT_LIFT_VELOCITY METRES_PER_SECOND(6.5f)
// runs/m1/m1_k, l, n, o: the ninja's touch holds him 0.52 s; runs/rb/rb_bite: a bite only plays this bank sound.
#define HURT_STUN_TICKS (0.52f * RAYMAN_GAME_FPS)
#define HURT_BLINK_SOUND 70
// runs/snd/snd_hs_blink: after the hurt anim he is drawn translucent and cannot be hurt for 3.17 s.
#define HURT_INVULNERABLE_FRAMES (int8_t)(3.17f * RAYMAN_GAME_FPS)
#define HURT_INVULNERABLE_ALPHA 0.55f
// charged_fist.md: B starts a 102 ms wind-up; held past it with the charge power, the charge loop counts to full at
// 2000 ms and throws by itself past 5000 ms. Fists leave 182 ms after a tap's press, 148 ms after a charge's release.
#define FIST_WIND_UP_MS 102.0f
#define FIST_TAP_SPAWN_MS 182.0f
#define FIST_RELEASE_SPAWN_MS 148.0f
#define FIST_FULL_CHARGE_MS 2000.0f
#define FIST_AUTO_RELEASE_MS 5000.0f
#define FIST_FIRE_INTERVAL_MS 225.0f
#define FIST_FORWARD 37.5f
#define FIST_HEIGHT 40.0f
// runs/cf: a still or strafing Rayman charges, otherwise moving or airborne B throws at once. Standing, he turns in two
// smoothed stages (cf_turn fit): each 33 ms tick the aim takes 33% of the turn left to the stick one tick old, the
// facing 34% of what is left to the aim.
#define STILL_SPEED 0.5f
#define CHARGE_AIM_SHARE 0.33f
#define CHARGE_FACING_SHARE 0.34f
#define CHARGE_TURN_TICK_MS 33.3f
// runs/cf/cf_charge_*: the glow sits on the fist Rayman holds back in the charge pose, object 4 of his table, whose
// mesh centre is this far from its pivot (ROM vertices).
#define CHARGE_HAND_OBJECT 4
#define CHARGE_HAND_CENTRE { 0.063f, -0.016f, 0.279f }
// Traced in glob_10 (runs/ray/ray_hang_*): hanging, his origin is 1.8 m under the ledge top; he catches a ledge 0.8 to
// 1.8 m above his origin while falling; the climb (A179) holds still to frame 16, then lifts him 1.8 m and carries him
// 1.47 m forward by frame 39.
#define LEDGE_HANG_DROP 45.0f
#define LEDGE_WALL_GAP 14.0f
#define LEDGE_REACH_MIN 20.0f
#define LEDGE_REACH_MAX 45.0f
#define LEDGE_NO_LEDGE 399.0f
#define LEDGE_CLIMB_FORWARD 37.0f
#define LEDGE_CLIMB_START_FRAME 16.0f
#define LEDGE_CLIMB_END_FRAME 39.0f
#define LEDGE_PUSH_MAGNITUDE 0.5f
#define LEDGE_TOWARD_WALL 0x2000
// Rayman 2 starts his waiting animations after 13.2 s standing still (runs/ray/ray_idle_*), then keeps picking one at
// random and playing it twice.
#define WAIT_FRAMES 264
// The run and the jog advance an animation frame every 0.176 m and 0.088 m; the walk plays at 62 frames a second
// plus 4.5 per m/s.
#define RUN_METRES_PER_ANIM_FRAME 0.176f
#define JOG_METRES_PER_ANIM_FRAME 0.088f
#define WALK_BASE_FPS 62.3f
#define WALK_FPS_PER_METRE_PER_SECOND 4.5f
#define FOOT_SPREAD 6.0f

typedef enum RaymanMove {
    MOVE_GROUND,
    MOVE_AIR,
    MOVE_HELICOPTER,
    MOVE_SUPER_HELICOPTER,
    MOVE_STRAFE,
    MOVE_SWIM_SURFACE,
    MOVE_SWIM_UNDER,
    MOVE_HURT,
    MOVE_LEDGE,
    MOVE_CLIMB_UP,
    MOVE_RIDE,
    MOVE_JUMP_OFF,
    MOVE_POWERUP_MODE,
} RaymanMove;

typedef enum FistPhase {
    FIST_READY,
    FIST_WIND_UP,
    FIST_CHARGE_LOOP,
    FIST_THROW,
} FistPhase;

typedef struct AnimTrack {
    uint16_t id;
    float frame;
    uint16_t frameCount;
    float framesPerTick;
    uint16_t next;
    bool loops;
    bool hasEnded;
} AnimTrack;

typedef struct StickInput {
    float magnitude;
    int16_t worldYaw;
} StickInput;

typedef struct RaymanBody {
    RaymanMove move;
    AnimTrack anim;
    float speed;
    float verticalVelocity;
    float jumpBoostEnd;
    int16_t facing;
    int16_t moveYaw;
    int16_t sceneId;
    int32_t moveFrames;
    int32_t stillFrames;
    FistPhase fistPhase;
    float fistPhaseMs;
    float fistSpawnMs;
    // Kept through an interrupted charge, so the next throw spends it; only a thrown fist resets it.
    float chargeMs;
    int16_t chargeAimYaw;
    // The stick's way one Rayman 2 tick ago, and the time banked toward his next tick.
    int16_t chargeStickYaw;
    float chargeTurnMs;
    float fireCooldownMs;
    bool hasRepeatedWait;
    bool isOverlayPlaying;
    Vec3f placedPosition;
    // Where Rayman last stood, which the super helicopter's height cap counts from.
    float groundY;
    Vec3f hangPosition;
    float ledgeY;
    RaymanHurtKind hurtKind;
    RaymanPose pose;
    bool hasPose;
    // The game drives Link through a move Rayman 2 has no animation for: Rayman's parts follow Link's limbs.
    bool isRetargeting;
    const RaymanBodyMode* mode;
} RaymanBody;

static const SOHModApi* sApi;
static RaymanBody sBody = { .sceneId = NO_SCENE };
static bool sHasPendingHurt;
static uint16_t sStaleButtons;
static bool sIsAppearing;

// Share of Rayman's height at each of Link's body parts, in PlayerBodyPart order.
static const float kBodyPartHeights[] = {
    0.45f, 0.35f, 0.2f, 0.0f, 0.35f, 0.2f, 0.0f, 0.75f, 0.85f, 0.6f, 0.5f, 0.45f, 0.6f, 0.5f, 0.45f, 0.45f, 0.55f, 0.6f,
};
_Static_assert(ARRAY_COUNT(kBodyPartHeights) == PLAYER_BODYPART_MAX, "one height per body part");

// What Rayman 2's state table plays once these animations end (their states' automatic next state).
static uint16_t GetAutoNext(uint16_t id) {
    switch (id) {
        case RAYMAN_ANIM_JUMP_STANDING:
            return RAYMAN_ANIM_JUMP_STANDING_RISE;
        case RAYMAN_ANIM_JUMP_RUNNING:
            return RAYMAN_ANIM_JUMP_RUNNING_RISE;
        case RAYMAN_ANIM_JUMP_STANDING_RISE:
        case RAYMAN_ANIM_JUMP_RUNNING_RISE:
            return RAYMAN_ANIM_FALL;
        case RAYMAN_ANIM_SHOOT_STANDING:
            return RAYMAN_ANIM_SHOOT_STANDING_END;
        case RAYMAN_ANIM_HELICOPTER_SHOOT:
            return RAYMAN_ANIM_HELICOPTER;
        case RAYMAN_ANIM_SWIM_UNDER_SHOOT:
            return RAYMAN_ANIM_SWIM_UNDER_SHOOT_END;
        case RAYMAN_ANIM_LONG_FALL_START:
            return RAYMAN_ANIM_LONG_FALL;
        default:
            return NO_ANIM;
    }
}

// Frame rates the game was measured playing these at, where they differ from the animation's own (BizHawk, runs/ray).
static float GetFramesPerSecond(uint16_t id) {
    switch (id) {
        case RAYMAN_ANIM_IDLE:
            return 24.5f;
        case RAYMAN_ANIM_HELICOPTER:
            return HELICOPTER_FPS;
        case RAYMAN_ANIM_FALL:
            return 28.0f;
        case RAYMAN_ANIM_SHOOT_STANDING_END:
            return 41.0f;
        case RAYMAN_ANIM_LEDGE_HANG:
            return 37.0f;
        case RAYMAN_ANIM_LEDGE_CLIMB:
            return 60.0f;
        case RAYMAN_ANIM_SWIM_SURFACE_IDLE:
            return 44.0f;
        default:
            return RaymanAnim_GetFramesPerSecond(id);
    }
}

typedef struct AnimSound {
    uint16_t anim;
    float frame;
    RaymanSound sound;
} AnimSound;

// The frames at which Rayman 2 requests a sound in these animations (BizHawk sound-request traces, runs/ray).
static const AnimSound kAnimSounds[] = {
    { RAYMAN_ANIM_WALK, 15.0f, RAYMAN_SOUND_WALK_STEP_LEFT },
    { RAYMAN_ANIM_WALK, 39.0f, RAYMAN_SOUND_WALK_STEP_RIGHT },
    { RAYMAN_ANIM_JOG, 12.0f, RAYMAN_SOUND_STEP_LEFT },
    { RAYMAN_ANIM_JOG, 31.0f, RAYMAN_SOUND_STEP_RIGHT },
    { RAYMAN_ANIM_RUN, 4.0f, RAYMAN_SOUND_STEP_LEFT },
    { RAYMAN_ANIM_RUN, 16.0f, RAYMAN_SOUND_STEP_RIGHT },
    { RAYMAN_ANIM_JUMP_RUNNING_RISE, 0.0f, RAYMAN_SOUND_RUNNING_JUMP_TURN },
    { RAYMAN_ANIM_LEDGE_CLIMB, 16.0f, RAYMAN_SOUND_CLIMB_PULL },
    { RAYMAN_ANIM_LEDGE_CLIMB, 17.0f, RAYMAN_SOUND_CLIMB_GRUNT },
    { RAYMAN_ANIM_LEDGE_CLIMB, 33.0f, RAYMAN_SOUND_CLIMB_STEP },
    { RAYMAN_ANIM_HURT_AIRBORNE, 3.0f, RAYMAN_SOUND_HURT_TUMBLE },
    { RAYMAN_ANIM_CHARGE, 0.0f, RAYMAN_SOUND_WALK_STEP_RIGHT },
    { RAYMAN_ANIM_CHARGE, 8.0f, RAYMAN_SOUND_WALK_STEP_LEFT },
    { RAYMAN_ANIM_SHOOT_STANDING_END, 10.0f, RAYMAN_SOUND_LAND },
};

static void PlayAnimSounds(uint16_t id, float after, float upTo) {
    for (int32_t index = 0; index < ARRAY_COUNT(kAnimSounds); index++) {
        const AnimSound* event = &kAnimSounds[index];

        if (event->anim == id && event->frame > after && event->frame <= upTo) {
            RaymanAudio_Play(event->sound);
        }
    }
}

static void PlayAnim(uint16_t id, bool loops, uint16_t next) {
    AnimTrack* track = &sBody.anim;

    if (next == NO_ANIM && !loops) {
        next = GetAutoNext(id);
    }

    if (track->id == id && !track->hasEnded) {
        track->loops = loops;
        track->next = next;
        return;
    }
    track->id = id;
    track->frame = 0.0f;
    track->frameCount = RaymanAnim_GetFrameCount(id);
    track->framesPerTick = GetFramesPerSecond(id) / RAYMAN_GAME_FPS;
    track->next = next;
    track->loops = loops;
    track->hasEnded = false;
    PlayAnimSounds(id, -1.0f, 0.0f);
}

static void RestartAnim(uint16_t id, bool loops, uint16_t next) {
    sBody.anim.hasEnded = true;
    sBody.anim.id = NO_ANIM;
    PlayAnim(id, loops, next);
}

static void AdvanceAnim(float framesThisTick) {
    AnimTrack* track = &sBody.anim;
    const float before = track->frame;

    if (track->frameCount == 0 || track->hasEnded) {
        return;
    }
    track->frame += framesThisTick;
    PlayAnimSounds(track->id, before, fminf(track->frame, track->frameCount));
    if (track->frame < track->frameCount) {
        return;
    }
    if (track->next != NO_ANIM) {
        const float leftover = track->frame - track->frameCount;
        const uint16_t following = GetAutoNext(track->next);
        // A chain ends in a held loop (falling, the helicopter), but R2's throw end goes back to standing (S193 -> S0).
        const bool isHeldLoop = following == NO_ANIM && track->next != RAYMAN_ANIM_SHOOT_STANDING_END;

        RestartAnim(track->next, isHeldLoop, following);
        track->frame = fminf(leftover, track->frameCount - 0.01f);
        PlayAnimSounds(track->id, 0.0f, track->frame);
    } else if (track->loops) {
        track->frame = fmodf(track->frame, (float)track->frameCount);
        PlayAnimSounds(track->id, -1.0f, track->frame);
    } else {
        track->frame = track->frameCount - 0.01f;
        track->hasEnded = true;
    }
}

static StickInput ReadStick(PlayState* play) {
    StickInput stick = { 0.0f, sBody.facing };
    float rawMagnitude;
    int16_t angle;

    func_80077D10(&rawMagnitude, &angle, &play->state.input[0]);

    const float magnitude = rawMagnitude / STICK_FULL;

    if (magnitude < STICK_DEAD_ZONE) {
        return stick;
    }
    stick.magnitude = (magnitude - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE);
    stick.worldYaw = (int16_t)(Camera_GetInputDirYaw(GET_ACTIVE_CAM(play)) + angle);
    return stick;
}

static uint16_t ReadFreshButtons(PlayState* play) {
    const uint16_t held = play->state.input[0].cur.button;

    sStaleButtons &= held;
    return held & ~sStaleButtons;
}

static bool IsPressed(PlayState* play, uint16_t button) {
    return (play->state.input[0].press.button & button) && !(sStaleButtons & button);
}

static bool IsHelicoptering(void) {
    return sBody.move == MOVE_HELICOPTER || sBody.move == MOVE_SUPER_HELICOPTER;
}

static bool IsGrounded(const Player* player) {
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
}

static bool IsStrafing(PlayState* play, const Player* player) {
    return player->focusActor != NULL || (ReadFreshButtons(play) & BTN_Z);
}

static void SetMove(RaymanMove move) {
    sBody.move = move;
    sBody.moveFrames = 0;
}

static void TurnTowards(int16_t yaw, int16_t step) {
    Math_ScaledStepToS(&sBody.facing, yaw, step);
}

static void SteerAirborne(const StickInput* stick, float maxSpeed, float acceleration) {
    const float target = stick->magnitude * maxSpeed;

    if (stick->magnitude > 0.0f) {
        TurnTowards(stick->worldYaw, AIR_TURN_STEP);
    }
    Math_StepToF(&sBody.speed, target, acceleration);
    sBody.moveYaw = sBody.facing;
}

// Every jump plays the jump sound with one of Rayman's two jump voices, picked at random.
static void PlayJumpSounds(void) {
    RaymanAudio_Play(RAYMAN_SOUND_JUMP);
    RaymanAudio_Play((Rand_ZeroOne() < 0.5f) ? RAYMAN_SOUND_JUMP_VOICE_HUP : RAYMAN_SOUND_JUMP_VOICE_HA);
}

static void StartJump(void) {
    PlayJumpSounds();
    sBody.verticalVelocity = JUMP_VELOCITY;
    sBody.jumpBoostEnd = JUMP_BOOST_MAX_FRAMES;
    sBody.isOverlayPlaying = false;
    RestartAnim(sBody.speed < STANDING_JUMP_SPEED ? RAYMAN_ANIM_JUMP_STANDING : RAYMAN_ANIM_JUMP_RUNNING, false,
                NO_ANIM);
    SetMove(MOVE_AIR);
}

static void StartFalling(void) {
    sBody.jumpBoostEnd = 0.0f;
    PlayAnim(RAYMAN_ANIM_FALL, true, NO_ANIM);
    SetMove(MOVE_AIR);
}

static RaymanSound GetLandingSound(void) {
    if (IsHelicoptering()) {
        return RAYMAN_SOUND_HELICOPTER_LAND;
    }
    return (sBody.speed >= WALK_TO_JOG_SPEED) ? RAYMAN_SOUND_LAND_RUNNING : RAYMAN_SOUND_LAND;
}

// Rayman 2 has no landing animation: he goes straight back to standing or running.
static void Land(void) {
    RaymanAudio_Play(GetLandingSound());
    sBody.verticalVelocity = 0.0f;
    sBody.isOverlayPlaying = false;
    SetMove(MOVE_GROUND);
}

static float GetDeltaMs(void) {
    return Rayman_GetDeltaSeconds() * 1000.0f;
}

static bool IsStandingOnGround(void) {
    return (sBody.move == MOVE_GROUND || sBody.move == MOVE_STRAFE) && sBody.speed < WALK_TO_JOG_SPEED;
}

static void PlayOverlay(uint16_t id, bool loops) {
    RestartAnim(id, loops, NO_ANIM);
    sBody.isOverlayPlaying = true;
}

static bool IsCharging(void) {
    return sBody.fistPhase == FIST_CHARGE_LOOP;
}

static void EnterFistPhase(FistPhase phase) {
    sBody.fistPhase = phase;
    sBody.fistPhaseMs = 0.0f;
}

// The looping charge pose never ends by itself, so whatever interrupts the charge also lifts it.
static void CancelFist(void) {
    if (IsCharging()) {
        sBody.isOverlayPlaying = false;
    }
    EnterFistPhase(FIST_READY);
}

// Rounds a measured time to the nearest 20 fps frame.
static bool HasFistPhaseLasted(float milliseconds) {
    return sBody.fistPhaseMs + GetDeltaMs() * 0.5f >= milliseconds;
}

static bool IsStandingStill(void) {
    return (sBody.move == MOVE_GROUND || sBody.move == MOVE_STRAFE) && sBody.speed < STILL_SPEED;
}

static bool IsStrafeWalking(void) {
    return sBody.move == MOVE_STRAFE && sBody.speed >= STILL_SPEED;
}

// By the stick's way from Rayman's facing: forward, back, left, right. runs/rb/rb_csz_*: charging while strafing,
// Rayman 2 walks at the strafe's speed in its own anims and throws in its own per way.
static const uint16_t kStrafeWalks[] = { RAYMAN_ANIM_STRAFE_FORWARD, RAYMAN_ANIM_STRAFE_BACK, RAYMAN_ANIM_STRAFE_LEFT,
                                         RAYMAN_ANIM_STRAFE_RIGHT };
static const uint16_t kStrafeChargeWalks[] = { RAYMAN_ANIM_STRAFE_CHARGE_FORWARD, RAYMAN_ANIM_STRAFE_CHARGE_BACK,
                                               RAYMAN_ANIM_STRAFE_CHARGE_LEFT, RAYMAN_ANIM_STRAFE_CHARGE_RIGHT };
static const uint16_t kStrafeThrows[] = { RAYMAN_ANIM_SHOOT_RUNNING, RAYMAN_ANIM_STRAFE_THROW_BACK,
                                          RAYMAN_ANIM_STRAFE_THROW_LEFT, RAYMAN_ANIM_STRAFE_THROW_RIGHT };

static uint16_t ChooseStrafeAnim(int16_t relativeYaw, const uint16_t* byDirection) {
    if (ABS(relativeYaw) < 0x2000) {
        return byDirection[0];
    }
    if (ABS(relativeYaw) > 0x6000) {
        return byDirection[1];
    }
    return (relativeYaw > 0) ? byDirection[2] : byDirection[3];
}

// runs/cf/cf_jump: rising, Rayman 2 loops the throw (A125) until the top of the jump, then falls as usual.
static void PlayAirThrowAnim(void) {
    const bool isRising = sBody.verticalVelocity > 0.0f;

    RestartAnim(RAYMAN_ANIM_SHOOT_AIR, isRising, isRising ? NO_ANIM : RAYMAN_ANIM_FALL);
}

// A standing tap needs nothing here: its wind-up animation chains into the throw by itself.
static void PlayThrowAnim(bool isFromChargeLoop) {
    if (IsHelicoptering()) {
        RestartAnim(RAYMAN_ANIM_HELICOPTER_SHOOT, false, NO_ANIM);
        return;
    }
    if (sBody.move == MOVE_SWIM_UNDER) {
        PlayOverlay(RAYMAN_ANIM_SWIM_UNDER_SHOOT, false);
        return;
    }
    if (sBody.move == MOVE_AIR) {
        PlayAirThrowAnim();
        return;
    }
    if (sBody.move != MOVE_GROUND && sBody.move != MOVE_STRAFE) {
        return;
    }
    if (isFromChargeLoop && IsStrafeWalking()) {
        PlayOverlay(ChooseStrafeAnim((int16_t)(sBody.moveYaw - sBody.facing), kStrafeThrows), false);
        return;
    }
    if (!IsStandingOnGround()) {
        PlayOverlay(RAYMAN_ANIM_SHOOT_RUNNING, false);
        return;
    }
    if (isFromChargeLoop) {
        PlayOverlay(RAYMAN_ANIM_SHOOT_STANDING_END, false);
    }
}

static void StartThrow(PlayState* play, float spawnDelayMs, bool isFromChargeLoop);

static void StartCharge(PlayState* play) {
    EnterFistPhase(FIST_CHARGE_LOOP);
    sBody.chargeAimYaw = sBody.facing;
    sBody.chargeStickYaw = sBody.facing;
    sBody.chargeTurnMs = 0.0f;
    RaymanEnemyTrace_Log(play, "FIST loop");
}

static void StartWindUp(PlayState* play) {
    sBody.fireCooldownMs += FIST_FIRE_INTERVAL_MS;
    RaymanEnemyTrace_Log(play, "FIST press");
    if (IsStrafeWalking() && RaymanFistTier_CanCharge()) {
        StartCharge(play);
        return;
    }
    if (!IsStandingStill()) {
        StartThrow(play, FIST_TAP_SPAWN_MS, false);
        return;
    }
    EnterFistPhase(FIST_WIND_UP);
    PlayOverlay(RAYMAN_ANIM_SHOOT_STANDING, false);
}

static void StartThrow(PlayState* play, float spawnDelayMs, bool isFromChargeLoop) {
    EnterFistPhase(FIST_THROW);
    sBody.fistSpawnMs = spawnDelayMs;
    RaymanAudio_Play(RAYMAN_SOUND_FIST_THROW);
    RaymanAudio_Play(RAYMAN_SOUND_FIST_WHOOSH);
    PlayThrowAnim(isFromChargeLoop);
    RaymanEnemyTrace_Log(play, "FIST throw charge %.0f", sBody.chargeMs);
}

static void SpawnFist(PlayState* play, Player* player) {
    const float yaw = sBody.facing * (RAYMAN_PI / 32768.0f);
    const float moveYaw = sBody.moveYaw * (RAYMAN_PI / 32768.0f);
    const float metresPerSecond = sBody.speed / METRES_PER_SECOND(1.0f);
    const bool isCharged = sBody.chargeMs >= FIST_FULL_CHARGE_MS;
    const RaymanFistThrow fistThrow = {
        .origin = { player->actor.world.pos.x + sinf(yaw) * FIST_FORWARD, player->actor.world.pos.y + FIST_HEIGHT,
                    player->actor.world.pos.z + cosf(yaw) * FIST_FORWARD },
        .yaw = sBody.facing,
        .throwerVelocity = { sinf(moveYaw) * metresPerSecond, 0.0f, cosf(moveYaw) * metresPerSecond },
        .target = player->focusActor,
        .power = RaymanFistTier_GetPower(isCharged),
        .isCharged = isCharged,
    };

    sBody.chargeMs = 0.0f;
    EnterFistPhase(FIST_READY);
    RaymanFist_Throw(play, &fistThrow);
    RaymanEnemyTrace_Log(play, "FIST spawn power %u", fistThrow.power);
}

// Released early, or held without the charge power, the wind-up turns into a throw.
static void UpdateWindUp(PlayState* play, bool isHeld) {
    if (isHeld && !HasFistPhaseLasted(FIST_WIND_UP_MS)) {
        return;
    }
    if (isHeld && RaymanFistTier_CanCharge()) {
        StartCharge(play);
        return;
    }
    StartThrow(play, FIST_TAP_SPAWN_MS - sBody.fistPhaseMs, false);
}

// Rayman 2 charges in place in anim 167; off the ground the air animations play instead.
static void PoseCharging(void) {
    const bool isChargePose = sBody.anim.id == RAYMAN_ANIM_CHARGE;

    if (sBody.move == MOVE_STRAFE) {
        return;
    }
    if (IsStandingOnGround() && !isChargePose) {
        PlayOverlay(RAYMAN_ANIM_CHARGE, true);
    } else if (!IsStandingOnGround() && isChargePose) {
        sBody.isOverlayPlaying = false;
    }
}

static void UpdateChargeLoop(PlayState* play, bool isHeld) {
    const float before = sBody.chargeMs;

    sBody.chargeMs += GetDeltaMs();
    PoseCharging();
    if (before < FIST_FULL_CHARGE_MS && sBody.chargeMs >= FIST_FULL_CHARGE_MS) {
        RaymanAudio_Play(RAYMAN_SOUND_CHARGE_FULL);
        RaymanEnemyTrace_Log(play, "FIST full");
    }
    if (isHeld && sBody.chargeMs <= FIST_AUTO_RELEASE_MS) {
        return;
    }
    sBody.chargeMs = MIN(sBody.chargeMs, FIST_FULL_CHARGE_MS);
    StartThrow(play, FIST_RELEASE_SPAWN_MS, true);
}

static void AdvanceFistPhase(PlayState* play, Player* player, bool isHeld) {
    switch (sBody.fistPhase) {
        case FIST_READY:
            break;
        case FIST_WIND_UP:
            UpdateWindUp(play, isHeld);
            break;
        case FIST_CHARGE_LOOP:
            UpdateChargeLoop(play, isHeld);
            break;
        case FIST_THROW:
            if (HasFistPhaseLasted(sBody.fistSpawnMs)) {
                SpawnFist(play, player);
            }
            break;
        default:
            EnterFistPhase(FIST_READY);
            break;
    }
}

static bool IsFistMove(void) {
    switch (sBody.move) {
        case MOVE_SWIM_SURFACE:
        case MOVE_HURT:
        case MOVE_RIDE:
        case MOVE_LEDGE:
        case MOVE_CLIMB_UP:
            return false;
        case MOVE_POWERUP_MODE:
            return sBody.mode->allowsFist;
        default:
            return true;
    }
}

// A textbox that does not stop Link (a sign's, a mod item's) still reads B to advance, and a cutscene owns the pad.
static bool IsGameReadingButtons(PlayState* play) {
    return play->msgCtx.msgMode != MSGMODE_NONE || Player_InCsMode(play);
}

static bool CanThrowFist(PlayState* play) {
    return IsFistMove() && !IsGameReadingButtons(play);
}

// Shops and houses grey B out so Link keeps his sword in; Rayman keeps his fist in there too.
static bool IsSwordRestrictedHere(PlayState* play) {
    return play->interfaceCtx.restrictions.bButton != 0;
}

// B winds up and throws; holding it charges once Rayman has the power, which Rayman 2 grants mid-game. Presses come
// through at most once per FIST_FIRE_INTERVAL_MS on average, the game's measured fire rate.
static void UpdateFist(PlayState* play, Player* player) {
    const bool isHeld = (ReadFreshButtons(play) & BTN_B) != 0;
    const float deltaMs = GetDeltaMs();

    sBody.fireCooldownMs = MAX(sBody.fireCooldownMs - deltaMs, -deltaMs);
    if (!CanThrowFist(play)) {
        CancelFist();
        return;
    }
    sBody.fistPhaseMs += deltaMs;
    AdvanceFistPhase(play, player, isHeld);
    if (sBody.fistPhase == FIST_READY && sBody.fireCooldownMs <= 0.0f && !IsSwordRestrictedHere(play) &&
        IsPressed(play, BTN_B)) {
        StartWindUp(play);
    }
}

static const uint16_t kWaitAnims[] = { RAYMAN_ANIM_WAIT_LOOK, RAYMAN_ANIM_WAIT_STRETCH, RAYMAN_ANIM_WAIT_YAWN,
                                       RAYMAN_ANIM_WAIT_SCRATCH, RAYMAN_ANIM_WAIT_JUGGLE };

static bool IsWaiting(void) {
    for (int32_t index = 0; index < ARRAY_COUNT(kWaitAnims); index++) {
        if (sBody.anim.id == kWaitAnims[index]) {
            return true;
        }
    }
    return false;
}

// Standing still Rayman 2 goes straight back to his idle, and plays its waiting animations after a long while.
static void PlayStandingAnim(void) {
    const bool isWaiting = IsWaiting();

    if (isWaiting && !sBody.anim.hasEnded) {
        return;
    }
    if (isWaiting && !sBody.hasRepeatedWait) {
        sBody.hasRepeatedWait = true;
        RestartAnim(sBody.anim.id, false, NO_ANIM);
        return;
    }
    sBody.hasRepeatedWait = false;
    if (isWaiting || ++sBody.stillFrames >= WAIT_FRAMES) {
        const int32_t pick = MIN((int32_t)(Rand_ZeroOne() * ARRAY_COUNT(kWaitAnims)), ARRAY_COUNT(kWaitAnims) - 1);

        RestartAnim(kWaitAnims[pick], false, NO_ANIM);
        return;
    }
    PlayAnim(RAYMAN_ANIM_IDLE, true, NO_ANIM);
}

// runs/snd3 (audio agent): stopping from a walk, Rayman 2 plays the floor's right walk step.
static void StopWalking(void) {
    if (sBody.anim.id == RAYMAN_ANIM_WALK) {
        RaymanAudio_Play(RAYMAN_SOUND_WALK_STEP_RIGHT);
    }
}

static void PlayGroundAnim(void) {
    if (sBody.isOverlayPlaying && !sBody.anim.hasEnded) {
        return;
    }
    sBody.isOverlayPlaying = false;
    if (sBody.speed < STILL_SPEED) {
        StopWalking();
        PlayStandingAnim();
        return;
    }
    sBody.stillFrames = 0;
    if (sBody.speed < WALK_TO_JOG_SPEED) {
        PlayAnim(RAYMAN_ANIM_WALK, true, NO_ANIM);
    } else if (sBody.speed < JOG_TO_RUN_SPEED) {
        PlayAnim(RAYMAN_ANIM_JOG, true, NO_ANIM);
    } else {
        PlayAnim(RAYMAN_ANIM_RUN, true, NO_ANIM);
    }
}

static float GetLocomotionFrames(void) {
    const float metresPerTick = sBody.speed / METRES_PER_SECOND(1.0f) / RAYMAN_GAME_FPS;

    switch (sBody.anim.id) {
        case RAYMAN_ANIM_RUN:
            return metresPerTick / RUN_METRES_PER_ANIM_FRAME;
        case RAYMAN_ANIM_JOG:
            return metresPerTick / JOG_METRES_PER_ANIM_FRAME;
        case RAYMAN_ANIM_WALK:
            return WALK_BASE_FPS / RAYMAN_GAME_FPS + WALK_FPS_PER_METRE_PER_SECOND * metresPerTick;
        default:
            return sBody.anim.framesPerTick;
    }
}

static int16_t StepShareOfTurn(int16_t from, int16_t to, float share) {
    return (int16_t)(from + (int16_t)(to - from) * share);
}

// Runs Rayman 2's own 30 Hz turn ticks inside this frame, each aiming at the stick of the tick before.
static void TurnWhileCharging(const StickInput* stick) {
    const int16_t stickYaw = (stick->magnitude > 0.0f) ? stick->worldYaw : sBody.chargeAimYaw;

    sBody.chargeTurnMs += GetDeltaMs();
    while (sBody.chargeTurnMs >= CHARGE_TURN_TICK_MS) {
        sBody.chargeTurnMs -= CHARGE_TURN_TICK_MS;
        sBody.chargeAimYaw = StepShareOfTurn(sBody.chargeAimYaw, sBody.chargeStickYaw, CHARGE_AIM_SHARE);
        sBody.facing = StepShareOfTurn(sBody.facing, sBody.chargeAimYaw, CHARGE_FACING_SHARE);
        sBody.chargeStickYaw = stickYaw;
    }
}

static void UpdateGround(PlayState* play, Player* player, const StickInput* stick) {
    const float target =
        MIN(stick->magnitude / STICK_RUN_MAGNITUDE, 1.0f) * RUN_SPEED * RaymanMask_GetRunFactor(player);

    if (!IsGrounded(player)) {
        StartFalling();
        return;
    }
    if (IsCharging()) {
        TurnWhileCharging(stick);
        Math_StepToF(&sBody.speed, 0.0f, GROUND_DECELERATION);
    } else if (stick->magnitude > 0.0f) {
        TurnTowards(stick->worldYaw, GROUND_TURN_STEP);
        Math_StepToF(&sBody.speed, target, GROUND_ACCELERATION);
    } else {
        Math_StepToF(&sBody.speed, 0.0f, GROUND_DECELERATION);
    }
    sBody.moveYaw = sBody.facing;
    sBody.verticalVelocity = 0.0f;
    if (IsPressed(play, BTN_A)) {
        StartJump();
        return;
    }
    if (IsStrafing(play, player)) {
        SetMove(MOVE_STRAFE);
        return;
    }
    PlayGroundAnim();
}

// The game ignores A for the helicopter until the jump's take-off animation is over.
static bool IsTakingOff(void) {
    return sBody.anim.id == RAYMAN_ANIM_JUMP_STANDING || sBody.anim.id == RAYMAN_ANIM_JUMP_RUNNING;
}

static bool CanGrabLedge(const Player* player) {
    return sBody.verticalVelocity < 0.0f && (player->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_WALL_INTERACT) &&
           player->yDistToLedge < LEDGE_NO_LEDGE && player->yDistToLedge >= LEDGE_REACH_MIN &&
           player->yDistToLedge <= LEDGE_REACH_MAX;
}

// Rayman 2 catches a ledge by himself when he falls past one at the height of his hands.
static void GrabLedge(Player* player) {
    const int16_t facing = (int16_t)(player->actor.wallYaw + 0x8000);
    const float angle = facing * (RAYMAN_PI / 32768.0f);
    const float closer = player->distToInteractWall - LEDGE_WALL_GAP;

    sBody.ledgeY = player->actor.world.pos.y + player->yDistToLedge;
    sBody.facing = facing;
    sBody.moveYaw = facing;
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
    sBody.hangPosition = (Vec3f){ player->actor.world.pos.x + sinf(angle) * closer, sBody.ledgeY - LEDGE_HANG_DROP,
                                  player->actor.world.pos.z + cosf(angle) * closer };
    RaymanAudio_Play(RAYMAN_SOUND_LEDGE_GRAB);
    RestartAnim(RAYMAN_ANIM_LEDGE_HANG, true, NO_ANIM);
    SetMove(MOVE_LEDGE);
}

static bool IsLongFalling(void) {
    return sBody.anim.id == RAYMAN_ANIM_LONG_FALL_START || sBody.anim.id == RAYMAN_ANIM_LONG_FALL;
}

static void StartLongFall(void) {
    RaymanAudio_Play(RAYMAN_SOUND_LONG_FALL);
    RaymanAudio_Play(RAYMAN_SOUND_LONG_FALL_SCREAM);
    RestartAnim(RAYMAN_ANIM_LONG_FALL_START, false, NO_ANIM);
}

// Releasing A ends the jump's steady climb early, though never before its first 0.07 s.
static void TrackJumpButton(PlayState* play) {
    if (ReadFreshButtons(play) & BTN_A) {
        return;
    }
    sBody.jumpBoostEnd = MIN(sBody.jumpBoostEnd, MAX((float)sBody.moveFrames, JUMP_BOOST_MIN_FRAMES));
}

static void UpdateAir(PlayState* play, Player* player, const StickInput* stick) {
    if (sBody.moveFrames > 0 && IsGrounded(player) && sBody.verticalVelocity <= 0.0f) {
        Land();
        return;
    }
    if (CanGrabLedge(player)) {
        GrabLedge(player);
        return;
    }
    TrackJumpButton(play);
    if (sBody.anim.id == RAYMAN_ANIM_SHOOT_AIR && sBody.anim.loops && sBody.verticalVelocity <= 0.0f) {
        PlayAnim(RAYMAN_ANIM_FALL, true, NO_ANIM);
    }
    if (sBody.verticalVelocity < LONG_FALL_TRIGGER_VELOCITY && !IsLongFalling()) {
        StartLongFall();
    }
    SteerAirborne(stick, AIR_MAX_SPEED, AIR_ACCELERATION);
    if (IsPressed(play, BTN_A) && !IsTakingOff()) {
        RestartAnim(RAYMAN_ANIM_HELICOPTER, true, NO_ANIM);
        SetMove(MOVE_HELICOPTER);
    }
}

// The hair spins him down slowly until A is pressed again or he lands.
static void UpdateHelicopter(PlayState* play, Player* player, const StickInput* stick) {
    if (IsGrounded(player) && sBody.moveFrames > 0) {
        Land();
        return;
    }
    SteerAirborne(stick, HELICOPTER_SPEED, HELICOPTER_ACCELERATION);
    Math_StepToF(&sBody.verticalVelocity, HELICOPTER_FALL, HELICOPTER_BRAKE);
    if (IsPressed(play, BTN_A)) {
        RestartAnim(RAYMAN_ANIM_FALL, true, NO_ANIM);
        SetMove(MOVE_AIR);
    }
}

// Rayman 2 caps the vertical speed at the climb as the super helicopter starts (dsgVar_21 = min(speed, 10)).
static void StartSuperHelicopter(PlayState* play) {
    sBody.verticalVelocity = CLAMP(sBody.verticalVelocity, SUPER_HELICOPTER_DESCENT, SUPER_HELICOPTER_CLIMB);
    sBody.jumpBoostEnd = 0.0f;
    SetMove(MOVE_SUPER_HELICOPTER);
    RestartAnim(RAYMAN_ANIM_HELICOPTER, true, NO_ANIM);
    RaymanEnemyTrace_Log(play, "SUPERHELI start v %.2f", sBody.verticalVelocity);
}

// In the air D-Up turns the hair to the super helicopter, and in it back to the plain one.
bool RaymanBody_ToggleSuperHelicopter(const RaymanPowerupContext* context) {
    if (sBody.move == MOVE_SUPER_HELICOPTER) {
        SetMove(MOVE_HELICOPTER);
        RestartAnim(RAYMAN_ANIM_HELICOPTER, true, NO_ANIM);
        RaymanEnemyTrace_Log(context->play, "SUPERHELI stop");
        return true;
    }
    if (!context->isAirborne) {
        return false;
    }
    StartSuperHelicopter(context->play);
    return true;
}

static float CapClimb(const Player* player, float velocity) {
    if (!RaymanSuperHelicopter_IsHeightCapped()) {
        return velocity;
    }

    // The game moves Rayman 1.5 times his velocity each 20 fps frame (see METRES_PER_SECOND).
    const float unitsPerFramePerVelocity = RAYMAN_GAME_UNITS_PER_METRE / (METRES_PER_SECOND(1.0f) * RAYMAN_GAME_FPS);
    const float capY = sBody.groundY + RAYMAN_SUPER_HELICOPTER_CAP_METRES * RAYMAN_GAME_UNITS_PER_METRE;
    const float reachingCap = (capY - player->actor.world.pos.y) / unitsPerFramePerVelocity;

    return MIN(velocity, MAX(reachingCap, SUPER_HELICOPTER_DESCENT));
}

static void UpdateSuperHelicopter(PlayState* play, Player* player, const StickInput* stick) {
    const bool isClimbing = (ReadFreshButtons(play) & BTN_A) != 0;

    if (IsGrounded(player) && sBody.moveFrames > 0 && sBody.verticalVelocity <= 0.0f) {
        Land();
        return;
    }
    SteerAirborne(stick, HELICOPTER_SPEED, HELICOPTER_ACCELERATION);
    if (isClimbing) {
        Math_StepToF(&sBody.verticalVelocity, SUPER_HELICOPTER_CLIMB, SUPER_HELICOPTER_PRESS_ACCELERATION);
    } else {
        Math_StepToF(&sBody.verticalVelocity, SUPER_HELICOPTER_DESCENT, SUPER_HELICOPTER_RELEASE_DECAY);
    }
    sBody.verticalVelocity = CapClimb(player, sBody.verticalVelocity);
    RaymanEnemyTrace_Log(play, "SUPERHELI y %.2f v %.3f ground %.2f climbing %d", player->actor.world.pos.y,
                         sBody.verticalVelocity, sBody.groundY, isClimbing);
}

static uint16_t ChooseStrafeStandAnim(void) {
    return IsCharging() ? RAYMAN_ANIM_CHARGE : RAYMAN_ANIM_IDLE;
}

static void UpdateStrafe(PlayState* play, Player* player, const StickInput* stick) {
    const uint16_t* walks = IsCharging() ? kStrafeChargeWalks : kStrafeWalks;
    const int16_t relativeYaw = (int16_t)(stick->worldYaw - sBody.facing);

    if (!IsGrounded(player)) {
        StartFalling();
        return;
    }
    if (!IsStrafing(play, player)) {
        SetMove(MOVE_GROUND);
        return;
    }
    if (player->focusActor != NULL) {
        TurnTowards(Actor_WorldYawTowardActor(&player->actor, player->focusActor), GROUND_TURN_STEP);
    }
    Math_StepToF(&sBody.speed, stick->magnitude * STRAFE_SPEED, GROUND_ACCELERATION);
    sBody.moveYaw = stick->worldYaw;
    if (IsPressed(play, BTN_A) && stick->magnitude > 0.0f) {
        sBody.speed = STRAFE_JUMP_SPEED;
        PlayJumpSounds();
        sBody.verticalVelocity = STRAFE_JUMP_VELOCITY;
        sBody.jumpBoostEnd = 0.0f;
        RestartAnim(RAYMAN_ANIM_JUMP_STANDING, false, NO_ANIM);
        SetMove(MOVE_AIR);
        return;
    }
    if (sBody.isOverlayPlaying && !sBody.anim.hasEnded) {
        return;
    }
    sBody.isOverlayPlaying = false;
    PlayAnim(stick->magnitude > 0.0f ? ChooseStrafeAnim(relativeYaw, walks) : ChooseStrafeStandAnim(), true, NO_ANIM);
}

static float GetWaterDepth(const Player* player) {
    return (player->actor.bgCheckFlags & BGCHECKFLAG_WATER) ? player->actor.yDistToWater : 0.0f;
}

static void StepSwimSpeed(float target) {
    Math_StepToF(&sBody.speed, target, (target > sBody.speed) ? SWIM_ACCELERATION : SWIM_DECELERATION);
}

static void UpdateSwimSurface(PlayState* play, Player* player, const StickInput* stick) {
    const float depth = GetWaterDepth(player);

    if (depth < SWIM_FLOAT_DEPTH * 0.5f) {
        SetMove(MOVE_GROUND);
        return;
    }
    if (stick->magnitude > 0.0f) {
        TurnTowards(stick->worldYaw, AIR_TURN_STEP);
    }
    StepSwimSpeed(stick->magnitude * SWIM_SPEED);
    sBody.moveYaw = sBody.facing;
    sBody.verticalVelocity = (depth - SWIM_FLOAT_DEPTH) * 0.5f;
    if (IsPressed(play, BTN_A)) {
        StartJump();
        return;
    }
    if (IsPressed(play, BTN_R)) {
        SetMove(MOVE_SWIM_UNDER);
        return;
    }
    PlayAnim(sBody.speed > 0.5f ? RAYMAN_ANIM_SWIM_SURFACE : RAYMAN_ANIM_SWIM_SURFACE_IDLE, true, NO_ANIM);
}

// Underwater A rises, R dives and B throws the fist; Rayman has all the air he needs. R, not Rayman 2's Z, dives so
// that Z stays OoT's lock-on.
static void UpdateSwimUnder(PlayState* play, Player* player, const StickInput* stick) {
    const uint16_t held = ReadFreshButtons(play);
    float vertical = 0.0f;

    player->underwaterTimer = 0;
    if (stick->magnitude > 0.0f) {
        TurnTowards(stick->worldYaw, AIR_TURN_STEP);
    }
    StepSwimSpeed(stick->magnitude * SWIM_UNDER_SPEED);
    sBody.moveYaw = sBody.facing;
    if (held & BTN_A) {
        vertical = SWIM_VERTICAL_SPEED;
    } else if (held & BTN_R) {
        vertical = -SWIM_VERTICAL_SPEED;
    }
    Math_StepToF(&sBody.verticalVelocity, vertical, SWIM_VERTICAL_ACCELERATION);
    if (GetWaterDepth(player) <= SWIM_FLOAT_DEPTH && vertical >= 0.0f) {
        SetMove(MOVE_SWIM_SURFACE);
        return;
    }
    if (sBody.isOverlayPlaying && !sBody.anim.hasEnded) {
        return;
    }
    sBody.isOverlayPlaying = false;
    PlayAnim((sBody.speed > 0.5f || vertical != 0.0f) ? RAYMAN_ANIM_SWIM_UNDER : RAYMAN_ANIM_SWIM_UNDER_IDLE, true,
             NO_ANIM);
}

// Rayman 2 ends the hurt when its anim ends (0.6 s ground, 0.77 s air) or the airborne one lands, without a landing
// sound; still in the air he falls on with the push he had.
static bool HasHurtEnded(bool isGrounded) {
    const bool hasLanded = sBody.anim.id == RAYMAN_ANIM_HURT_AIRBORNE && sBody.moveFrames > 0 && isGrounded &&
                           sBody.verticalVelocity <= 0.0f;

    if (sBody.hurtKind == RAYMAN_HURT_STUN && sBody.anim.id != RAYMAN_ANIM_HURT_AIRBORNE) {
        return sBody.moveFrames >= HURT_STUN_TICKS;
    }
    return sBody.anim.hasEnded || hasLanded;
}

// runs/m4/m4_wb2: the knockdown (1.6 s) ends in the ground hurt anim, without a slide; the stun loops until it ends.
static void ChainHurtAnim(void) {
    if (!sBody.anim.hasEnded) {
        return;
    }
    if (sBody.anim.id == RAYMAN_ANIM_KNOCKDOWN) {
        sBody.speed = 0.0f;
        RestartAnim(RAYMAN_ANIM_HURT, false, NO_ANIM);
    } else if (sBody.anim.id == RAYMAN_ANIM_STUN) {
        RestartAnim(RAYMAN_ANIM_STUN_LOOP, true, NO_ANIM);
    }
}

static void UpdateHurt(Player* player) {
    const bool isGrounded = IsGrounded(player);

    ChainHurtAnim();
    if (!HasHurtEnded(isGrounded)) {
        return;
    }
    player->invincibilityTimer = HURT_INVULNERABLE_FRAMES;
    if (isGrounded) {
        sBody.speed = 0.0f;
        SetMove(MOVE_GROUND);
        return;
    }
    RestartAnim(RAYMAN_ANIM_FALL, true, NO_ANIM);
    SetMove(MOVE_AIR);
}

static const RaymanSound kHurtVoices[] = { RAYMAN_SOUND_HURT, RAYMAN_SOUND_HURT_AIRBORNE, RAYMAN_SOUND_HURT_YELL };

// Link's damage code leaves the collider that hit him in his cylinder's AC on that frame; other damage has none.
static void FaceHurtSource(const Player* player) {
    const Actor* attacker = (player->cylinder.base.acFlags & AC_HIT) ? player->cylinder.base.ac : NULL;

    if (attacker == NULL) {
        sBody.moveYaw = sBody.facing;
        return;
    }
    sBody.moveYaw = Actor_WorldYawTowardActor(attacker, &player->actor);
    sBody.facing = sBody.moveYaw + 0x8000;
}

static uint16_t GetHurtAnim(RaymanHurtKind kind, bool isGrounded) {
    if (!isGrounded) {
        return (kind == RAYMAN_HURT_KNOCKDOWN) ? RAYMAN_ANIM_KNOCKDOWN : RAYMAN_ANIM_HURT_AIRBORNE;
    }
    switch (kind) {
        case RAYMAN_HURT_KNOCKDOWN:
            return RAYMAN_ANIM_KNOCKDOWN;
        case RAYMAN_HURT_STUN:
            return RAYMAN_ANIM_STUN;
        case RAYMAN_HURT_FLINCH:
            return RAYMAN_ANIM_HURT;
        default:
            assert(!"a blink has no hurt anim");
            return RAYMAN_ANIM_HURT;
    }
}

// runs/rb/rb_bite: Rayman keeps his move and is translucent at once; on the ground his idle starts over.
static void Blink(const Player* player, bool isGrounded) {
    RaymanAudio_PlayBankSound(HURT_BLINK_SOUND, 1.0f);
    if (!isGrounded || sBody.move != MOVE_GROUND) {
        return;
    }
    FaceHurtSource(player);
    sBody.speed = 0.0f;
    RestartAnim(RAYMAN_ANIM_IDLE, true, NO_ANIM);
}

static void StartHurt(Player* player) {
    const bool isGrounded = IsGrounded(player);
    const RaymanHurtReaction reaction = RaymanHurt_GetReaction(player);
    const bool isSliding = isGrounded && reaction.kind == RAYMAN_HURT_FLINCH;

    sHasPendingHurt = false;
    sBody.jumpBoostEnd = 0.0f;
    player->invincibilityTimer = HURT_INVULNERABLE_FRAMES;
    CancelFist();
    RaymanEnemyTrace_Log(gPlayState, "HURT kind %d push %.2f grounded %d", reaction.kind, reaction.pushMetresPerSecond,
                         isGrounded);
    if (reaction.kind == RAYMAN_HURT_BLINK) {
        Blink(player, isGrounded);
        return;
    }
    FaceHurtSource(player);
    sBody.speed = isSliding ? METRES_PER_SECOND(reaction.pushMetresPerSecond) : 0.0f;
    sBody.verticalVelocity = isGrounded ? 0.0f : HURT_LIFT_VELOCITY;
    sBody.hurtKind = reaction.kind;
    RaymanAudio_Play(kHurtVoices[(int32_t)(Rand_ZeroOne() * ARRAY_COUNT(kHurtVoices)) % ARRAY_COUNT(kHurtVoices)]);
    RestartAnim(GetHurtAnim(reaction.kind, isGrounded), false, NO_ANIM);
    SetMove(MOVE_HURT);
}

static void HoldAt(Player* player, Vec3f position) {
    player->actor.world.pos = position;
    player->actor.velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
}

// Hanging, A jumps straight up, the stick toward the wall climbs and any other way lets go.
static void UpdateLedge(PlayState* play, Player* player, const StickInput* stick) {
    const int16_t relativeYaw = (int16_t)(stick->worldYaw - sBody.facing);
    const bool isPushingIn = stick->magnitude > LEDGE_PUSH_MAGNITUDE && ABS(relativeYaw) < LEDGE_TOWARD_WALL;
    const bool isLettingGo = stick->magnitude > LEDGE_PUSH_MAGNITUDE && !isPushingIn;

    HoldAt(player, sBody.hangPosition);
    if (IsPressed(play, BTN_A)) {
        StartJump();
        return;
    }
    if (isPushingIn) {
        RestartAnim(RAYMAN_ANIM_LEDGE_CLIMB, false, NO_ANIM);
        SetMove(MOVE_CLIMB_UP);
        return;
    }
    if (isLettingGo) {
        StartFalling();
    }
}

// The climb animation keeps Rayman at his origin; the game lifts him onto the ledge as it plays, and so does this.
static void UpdateClimbUp(Player* player) {
    const float progress = CLAMP((sBody.anim.frame - LEDGE_CLIMB_START_FRAME) /
                                     (LEDGE_CLIMB_END_FRAME - LEDGE_CLIMB_START_FRAME),
                                 0.0f, 1.0f);
    const float angle = sBody.facing * (RAYMAN_PI / 32768.0f);
    const float forward = LEDGE_CLIMB_FORWARD * progress;
    const Vec3f position = { sBody.hangPosition.x + sinf(angle) * forward,
                             sBody.hangPosition.y + (sBody.ledgeY - sBody.hangPosition.y) * progress,
                             sBody.hangPosition.z + cosf(angle) * forward };

    HoldAt(player, position);
    if (sBody.anim.hasEnded) {
        HoldAt(player, (Vec3f){ position.x, sBody.ledgeY, position.z });
        RestartAnim(RAYMAN_ANIM_IDLE, true, NO_ANIM);
        SetMove(MOVE_GROUND);
    }
}

// Jumping off the shell (rayman2-spike/out/enemies/shell_riding.md, m6_rd_jump): 1.24 m up in 0.15 s, falling back
// in 0.26 s at Rayman's own fall gravity, 9.3 m/s along the shell's heading the whole 0.41 s.
#define JUMP_OFF_RISE_TICKS 3
#define JUMP_OFF_RISE_VELOCITY METRES_PER_SECOND(8.27f)
#define JUMP_OFF_SPEED METRES_PER_SECOND(9.3f)
#define JUMP_OFF_SOUND 140
#define JUMP_OFF_VOICE 70

static bool CanMountShell(void) {
    return sBody.move == MOVE_GROUND || sBody.move == MOVE_STRAFE || sBody.move == MOVE_AIR ||
           IsHelicoptering();
}

static void StartRide(void) {
    CancelFist();
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
    sBody.isOverlayPlaying = false;
    RestartAnim(RAYMAN_ANIM_RIDE_SHELL, true, NO_ANIM);
    SetMove(MOVE_RIDE);
}

static void StartJumpOff(int16_t yaw) {
    RaymanAudio_PlayBankSound(JUMP_OFF_SOUND, 1.0f);
    RaymanAudio_PlayBankSound(JUMP_OFF_VOICE, 1.0f);
    sBody.facing = yaw;
    sBody.moveYaw = yaw;
    sBody.speed = JUMP_OFF_SPEED;
    sBody.verticalVelocity = JUMP_OFF_RISE_VELOCITY;
    RestartAnim(RAYMAN_ANIM_JUMP_STANDING, false, NO_ANIM);
    SetMove(MOVE_JUMP_OFF);
}

// Rayman sits where the shell is; A jumps off once it runs, and he falls when it is gone.
static void UpdateRide(PlayState* play, Player* player) {
    Vec3f seat;
    int16_t yaw;

    if (!RaymanShellRide_GetSeat(play, &seat, &yaw)) {
        StartFalling();
        return;
    }
    HoldAt(player, seat);
    sBody.facing = yaw;
    sBody.moveYaw = yaw;
    if (IsPressed(play, BTN_A) && RaymanShellRide_JumpOff(play)) {
        StartJumpOff(yaw);
    }
}

static void UpdateJumpOff(Player* player) {
    if (sBody.moveFrames > JUMP_OFF_RISE_TICKS && IsGrounded(player)) {
        Land();
        return;
    }
    if (sBody.moveFrames == JUMP_OFF_RISE_TICKS) {
        sBody.verticalVelocity = 0.0f;
    }
}

void RaymanBody_EnterMode(const RaymanBodyMode* mode) {
    assert(mode != NULL && mode->update != NULL);
    CancelFist();
    sBody.mode = mode;
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
    sBody.jumpBoostEnd = 0.0f;
    sBody.isOverlayPlaying = false;
    SetMove(MOVE_POWERUP_MODE);
}

bool RaymanBody_IsInMode(const RaymanBodyMode* mode) {
    return sBody.move == MOVE_POWERUP_MODE && sBody.mode == mode;
}

void RaymanBody_PlayModeAnim(uint16_t anim, bool loops, float framesPerSecond) {
    const bool isHeldStill = sBody.anim.framesPerTick == 0.0f;
    const bool isNew = sBody.anim.id != anim || sBody.anim.hasEnded || isHeldStill;

    PlayAnim(anim, loops, NO_ANIM);
    if (isNew && framesPerSecond > 0.0f) {
        sBody.anim.framesPerTick = framesPerSecond / RAYMAN_GAME_FPS;
    }
}

void RaymanBody_ShowModeAnimFrame(uint16_t anim, float frame) {
    PlayAnim(anim, true, NO_ANIM);
    sBody.anim.framesPerTick = 0.0f;
    sBody.anim.frame = CLAMP(frame, 0.0f, sBody.anim.frameCount - 0.01f);
}

bool RaymanBody_HasAnimEnded(void) {
    return sBody.anim.hasEnded;
}

int16_t RaymanBody_GetFacing(void) {
    return sBody.facing;
}

void RaymanBody_Place(Player* player, Vec3f position, int16_t facing) {
    HoldAt(player, position);
    sBody.facing = facing;
    sBody.moveYaw = facing;
}

void RaymanBody_SetModeMotion(float speed, int16_t moveYaw, int16_t facing, float verticalVelocity) {
    sBody.speed = speed;
    sBody.moveYaw = moveYaw;
    sBody.facing = facing;
    sBody.verticalVelocity = verticalVelocity;
}

void RaymanBody_StartJump(float speed) {
    sBody.speed = speed;
    sBody.moveYaw = sBody.facing;
    StartJump();
}

void RaymanBody_Fall(void) {
    sBody.moveYaw = sBody.facing;
    StartFalling();
}

void RaymanBody_Stand(void) {
    sBody.moveYaw = sBody.facing;
    sBody.isOverlayPlaying = false;
    SetMove(MOVE_GROUND);
}

static bool IsHitTakenByMode(PlayState* play, Player* player) {
    return sBody.move == MOVE_POWERUP_MODE && sBody.mode->takeHit != NULL && sBody.mode->takeHit(play, player);
}

static bool ShouldSwim(const Player* player) {
    return sBody.move != MOVE_SWIM_SURFACE && sBody.move != MOVE_SWIM_UNDER &&
           GetWaterDepth(player) > SWIM_ENTER_DEPTH;
}

static void StepMove(PlayState* play, Player* player, const StickInput* stick) {
    switch (sBody.move) {
        case MOVE_GROUND:
            UpdateGround(play, player, stick);
            break;
        case MOVE_AIR:
            UpdateAir(play, player, stick);
            break;
        case MOVE_HELICOPTER:
            UpdateHelicopter(play, player, stick);
            break;
        case MOVE_SUPER_HELICOPTER:
            UpdateSuperHelicopter(play, player, stick);
            break;
        case MOVE_STRAFE:
            UpdateStrafe(play, player, stick);
            break;
        case MOVE_SWIM_SURFACE:
            UpdateSwimSurface(play, player, stick);
            break;
        case MOVE_SWIM_UNDER:
            UpdateSwimUnder(play, player, stick);
            break;
        case MOVE_HURT:
            UpdateHurt(player);
            break;
        case MOVE_LEDGE:
            UpdateLedge(play, player, stick);
            break;
        case MOVE_CLIMB_UP:
            UpdateClimbUp(player);
            break;
        case MOVE_RIDE:
            UpdateRide(play, player);
            break;
        case MOVE_JUMP_OFF:
            UpdateJumpOff(player);
            break;
        case MOVE_POWERUP_MODE:
            sBody.mode->update(play, player, stick->magnitude, stick->worldYaw);
            break;
        default:
            SetMove(MOVE_GROUND);
            break;
    }
}

static bool IsSwimming(void) {
    return sBody.move == MOVE_SWIM_SURFACE || sBody.move == MOVE_SWIM_UNDER;
}

// While A holds a jump up, gravity eases in over the frame its steady climb ends.
static float GetGravity(void) {
    const float baseGravity = (sBody.verticalVelocity > 0.0f) ? GRAVITY_RISING : GRAVITY_FALLING;

    if (sBody.move == MOVE_JUMP_OFF) {
        return (sBody.moveFrames <= JUMP_OFF_RISE_TICKS) ? 0.0f : GRAVITY_FALLING;
    }
    if (sBody.move != MOVE_AIR) {
        return baseGravity;
    }
    return baseGravity * CLAMP((float)sBody.moveFrames - sBody.jumpBoostEnd, 0.0f, 1.0f);
}

// Link carries Rayman's speeds; Player_UpdateCommon then moves him and runs the scene collision.
static void DriveLink(Player* player) {
    const bool isFloating = IsSwimming() || IsHelicoptering() || sBody.move == MOVE_LEDGE ||
                            sBody.move == MOVE_CLIMB_UP || sBody.move == MOVE_RIDE || sBody.move == MOVE_POWERUP_MODE;

    player->linearVelocity = sBody.speed;
    player->yaw = sBody.moveYaw;
    player->actor.world.rot.y = sBody.moveYaw;
    player->actor.shape.rot.y = sBody.facing;
    player->actor.velocity.y = sBody.verticalVelocity;
    player->actor.gravity = isFloating ? 0.0f : GetGravity();
    player->actor.minVelocityY = IsLongFalling() ? LONG_FALL_VELOCITY : TERMINAL_VELOCITY;
    sBody.placedPosition = player->actor.world.pos;
}

static void Respawn(PlayState* play, Player* player) {
    const bool isVoidOut = sBody.sceneId == play->sceneNum;

    sBody.move = MOVE_GROUND;
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
    sBody.facing = player->actor.shape.rot.y;
    sBody.moveYaw = sBody.facing;
    sBody.sceneId = play->sceneNum;
    CancelFist();
    sBody.isOverlayPlaying = false;
    sBody.placedPosition = player->actor.world.pos;
    sBody.groundY = player->actor.world.pos.y;
    sBody.jumpBoostEnd = 0.0f;
    sBody.stillFrames = 0;
    sBody.isRetargeting = false;
    RaymanPoseBlend_Reset();
    if (isVoidOut || sIsAppearing) {
        RestartAnim(RAYMAN_ANIM_REAPPEAR, false, NO_ANIM);
        sBody.isOverlayPlaying = true;
    } else {
        RestartAnim(RAYMAN_ANIM_IDLE, true, NO_ANIM);
    }
}

static bool HasLinkBeenMoved(Player* player) {
    return Math_Vec3f_DistXYZ(&player->actor.world.pos, &sBody.placedPosition) > TELEPORT_DISTANCE;
}

// While the game drives Link, Rayman's parts follow Link's limbs, except in the moves Rayman 2 animates himself: a
// ledge hang, a ledge climb and a ladder.
static void FollowLink(Player* player) {
    sBody.facing = player->actor.shape.rot.y;
    sBody.moveYaw = sBody.facing;
    sBody.speed = 0.0f;
    sBody.verticalVelocity = 0.0f;
    sBody.move = MOVE_GROUND;
    sBody.isRetargeting = false;
    CancelFist();
    if (player->stateFlags1 & PLAYER_STATE1_CLIMBING_LEDGE) {
        PlayAnim(RAYMAN_ANIM_LEDGE_CLIMB, false, NO_ANIM);
    } else if (player->stateFlags1 & PLAYER_STATE1_HANGING_OFF_LEDGE) {
        PlayAnim(RAYMAN_ANIM_LEDGE_HANG, true, NO_ANIM);
    } else if (player->stateFlags1 & PLAYER_STATE1_CLIMBING_LADDER) {
        PlayAnim(RAYMAN_ANIM_CLIMB, true, NO_ANIM);
    } else {
        sBody.isRetargeting = true;
        PlayAnim(RAYMAN_ANIM_IDLE, true, NO_ANIM);
    }
    sBody.placedPosition = player->actor.world.pos;
}

static bool IsGameDrivingLink(void) {
    return sApi->IsFormSuspended() || RaymanItems_IsLinkUsingItem();
}

static void QueueHurt(int16_t amount) {
    if (amount < 0 && gPlayState != NULL && sApi->IsFormActive(RAYMAN_FORM_KEY) && !IsGameDrivingLink()) {
        sHasPendingHurt = true;
    }
}

static void ForgetScene(int16_t sceneNum) {
    sBody.sceneId = NO_SCENE;
}

// Link's falling action still runs on the frames the game drives him, and would catch ledges Rayman passes.
static void LeaveLedgesToRayman(bool* should, va_list args) {
    if (sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        *should = false;
    }
}

void RaymanBody_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, QueueHurt);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetScene);
    if (SOH_MOD_API_HAS(api, RegisterVB)) {
        api->RegisterVB(VB_PLAYER_GRAB_LEDGE, LeaveLedgesToRayman);
    }
}

void RaymanBody_Reset(PlayState* play, Player* player) {
    sBody.sceneId = NO_SCENE;
    sBody.hasPose = false;
    sHasPendingHurt = false;
    RaymanNet_Withdraw();
}

void RaymanBody_Appear(void) {
    sIsAppearing = true;
}

// Player_UpdateCommon still runs Link's auto-jump (func_8083A4A8) when Rayman leaves the floor at speed; Rayman keeps
// the vertical speed he had instead of Link's hop.
static float ReadVerticalVelocity(Player* player) {
    if (!(player->stateFlags1 & PLAYER_STATE1_JUMPING)) {
        return player->actor.velocity.y;
    }
    player->stateFlags1 &= ~PLAYER_STATE1_JUMPING;
    return sBody.verticalVelocity + GetGravity();
}

static void UpdatePose(void) {
    sBody.hasPose = RaymanAnim_EvaluatePose(sBody.anim.id, sBody.anim.frame, &sBody.pose);
}

bool RaymanBody_CanUseItem(void) {
    return (sBody.move == MOVE_GROUND || sBody.move == MOVE_STRAFE) && sBody.fistPhase == FIST_READY;
}

static bool IsAirborne(void) {
    return sBody.move == MOVE_AIR || sBody.move == MOVE_JUMP_OFF || IsHelicoptering();
}

RaymanActionLabel RaymanBody_GetActionLabel(void) {
    switch (sBody.move) {
        case MOVE_GROUND:
        case MOVE_STRAFE:
        case MOVE_SWIM_SURFACE:
        case MOVE_LEDGE:
        case MOVE_RIDE:
            return RAYMAN_ACTION_JUMP;
        case MOVE_AIR:
            return RAYMAN_ACTION_GLIDE;
        case MOVE_HELICOPTER:
            return RAYMAN_ACTION_DROP;
        case MOVE_CLIMB_UP:
            return RAYMAN_ACTION_CLIMB;
        case MOVE_SUPER_HELICOPTER:
            return RAYMAN_ACTION_FLY;
        case MOVE_SWIM_UNDER:
            return RAYMAN_ACTION_SWIM_UP;
        case MOVE_POWERUP_MODE:
            return sBody.mode->actionLabel;
        default:
            return RAYMAN_ACTION_NOTHING;
    }
}

static void UpdatePowerups(PlayState* play, Player* player) {
    const bool isGrounded = IsGrounded(player);
    const RaymanPowerupContext context = {
        .play = play,
        .player = player,
        .isOnGround = (sBody.move == MOVE_GROUND || sBody.move == MOVE_STRAFE) && isGrounded,
        .isAirborne = IsAirborne(),
    };

    if (isGrounded) {
        sBody.groundY = player->actor.world.pos.y;
    }
    RaymanPowerups_Update(&context);
}

void RaymanBody_Update(PlayState* play, Player* player) {
    if (!RaymanModel_LoadOnce()) {
        return;
    }
    // A hookshot pull moves Link further in a frame than any teleport check allows; FollowLink tracks him then.
    if (sBody.sceneId != play->sceneNum || (!IsGameDrivingLink() && HasLinkBeenMoved(player))) {
        Respawn(play, player);
    }
    sIsAppearing = sIsAppearing && sBody.anim.id == RAYMAN_ANIM_REAPPEAR && !sBody.anim.hasEnded;
    if (IsGameDrivingLink()) {
        sStaleButtons = play->state.input[0].cur.button;
        if (!sIsAppearing) {
            FollowLink(player);
        }
        AdvanceAnim(sBody.anim.framesPerTick);
        UpdatePose();
        return;
    }

    const StickInput stick = ReadStick(play);

    sBody.isRetargeting = false;
    ReadFreshButtons(play);
    sBody.verticalVelocity = ReadVerticalVelocity(player);
    if (sHasPendingHurt && IsHitTakenByMode(play, player)) {
        sHasPendingHurt = false;
    } else if (sHasPendingHurt) {
        RaymanShellRide_ExplodeUnderRider(play);
        StartHurt(player);
    } else if (ShouldSwim(player)) {
        SetMove(MOVE_SWIM_SURFACE);
    } else if (CanMountShell() && RaymanShellRide_TryMount(play, player)) {
        StartRide();
    }
    UpdatePowerups(play, player);
    StepMove(play, player, &stick);
    if (IsHelicoptering()) {
        RaymanAudio_HoldLoop(RAYMAN_SOUND_HELICOPTER);
    }
    if (sBody.move != MOVE_RIDE) {
        UpdateFist(play, player);
    }
    sBody.moveFrames++;
    DriveLink(player);
    AdvanceAnim(GetLocomotionFrames());
    UpdatePose();
}

// Player_Draw sets these from Link's limbs and the takeover skips it, so Navi, the shadow and targeting
// would stay where Link transformed.
static void PlaceLinkBodyParts(Player* player) {
    const Vec3f base = player->actor.world.pos;
    const float yaw = player->actor.shape.rot.y * (RAYMAN_PI / 32768.0f);
    const float sideX = cosf(yaw) * FOOT_SPREAD;
    const float sideZ = -sinf(yaw) * FOOT_SPREAD;

    for (int32_t part = 0; part < PLAYER_BODYPART_MAX; part++) {
        player->bodyPartsPos[part] = (Vec3f){ base.x, base.y + RAYMAN_HEIGHT * kBodyPartHeights[part], base.z };
    }
    player->actor.shape.feetPos[FOOT_LEFT] = (Vec3f){ base.x + sideX, base.y, base.z + sideZ };
    player->actor.shape.feetPos[FOOT_RIGHT] = (Vec3f){ base.x - sideX, base.y, base.z - sideZ };
    player->actor.focus.pos = player->bodyPartsPos[PLAYER_BODYPART_HEAD];
}

static Vec3f GetChargeHandPosition(const Player* player) {
    for (uint32_t channel = 0; channel < sBody.pose.channelCount; channel++) {
        if (sBody.pose.objectIndex[channel] == CHARGE_HAND_OBJECT) {
            return RaymanModel_GetChannelPoint(&sBody.pose, channel, (Vec3f)CHARGE_HAND_CENTRE,
                                               player->actor.world.pos, sBody.facing);
        }
    }
    return player->actor.world.pos;
}

static void DrawChargeGlow(PlayState* play, Player* player) {
    if (!IsCharging()) {
        return;
    }
    RaymanFist_DrawChargeGlow(play, GetChargeHandPosition(player), sBody.chargeMs);
}

// Link's limbs are only animated for this frame once his action func has run, after Rayman's update.
static const RaymanShownPose* ChoosePose(PlayState* play, Player* player) {
    static RaymanShownPose sTarget;
    static RaymanShownPose sShown;
    const bool isRetargeted = sBody.isRetargeting && RaymanRetarget_BuildPose(play, player, &sTarget.pose);

    if (!isRetargeted) {
        sTarget.pose = sBody.pose;
    }
    // Link's action func may turn him after Rayman's update; his limbs are retargeted facing his yaw of this frame.
    sTarget.yaw = isRetargeted ? player->actor.shape.rot.y : sBody.facing;
    RaymanPoseBlend_Show(&sTarget, isRetargeted, &sShown);
    return &sShown;
}

static bool HasGoldenGloves(void) {
    return RaymanFistTier_Get() == RAYMAN_FIST_TIER_GOLDEN;
}

static void ShareAnim(void) {
    const RaymanNetAnim shown = { .anim = sBody.anim.id,
                                  .frame = sBody.anim.frame,
                                  .framesPerTick = sBody.anim.hasEnded ? 0.0f : GetLocomotionFrames(),
                                  .loops = sBody.anim.loops,
                                  .followsLink = sBody.isRetargeting,
                                  .hasGoldenGloves = HasGoldenGloves() };

    RaymanNet_Publish(&shown);
}

void RaymanBody_Draw(PlayState* play, Player* player) {
    if (player != GET_PLAYER(play)) {
        RaymanPeer_Draw(play, player);
        return;
    }
    PlaceLinkBodyParts(player);
    if (!sBody.hasPose || (player->stateFlags2 & PLAYER_STATE2_DISABLE_DRAW)) {
        return;
    }
    ShareAnim();

    Color_RGB8 color;
    const bool isTranslucent = player->invincibilityTimer > 0 && sBody.move != MOVE_HURT;
    const RaymanShownPose* shown = ChoosePose(play, player);

    const RaymanPose* drawnPose = RaymanItems_ChooseDrawnPose(player, &shown->pose);

    const RaymanLook look = { .alpha = isTranslucent ? HURT_INVULNERABLE_ALPHA : 1.0f,
                              .hasGoldenGloves = HasGoldenGloves(),
                              .chestColor = RaymanNet_GetPlayerColor(player, &color) ? &color : NULL };

    RaymanModel_DrawPose(play, drawnPose, player->actor.world.pos, shown->yaw, &look);
    RaymanMask_Draw(play, player, drawnPose, player->actor.world.pos, shown->yaw);
    RaymanLinkHands_Place(&shown->pose, player->actor.world.pos, shown->yaw);
    DrawChargeGlow(play, player);
    RaymanItemGet_DrawHeldItem(play, player, &shown->pose, shown->yaw);
    RaymanLift_PlaceHeldActor(player, &shown->pose, shown->yaw);
    RaymanLinkHands_DrawLinkItems(play, player);
}
