#include "mario_moves.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_cappy.h"
#include "mario_clouds.h"
#include "mario_controls.h"
#include "mario_fireballs.h"
#include "mario_masks.h"
#include "mario_modes.h"
#include "mario_particles.h"
#include "mario_powers.h"
#include "mario_strike.h"
#include "mario_throws.h"
#include "mario_timed.h"
#include "mario_wheel.h"

#define SPIN_FRAMES 9
#define SPIN_REST_FRAMES 4
#define SPIN_LIFT 34.0f
#define SPIN_SPARKLE_PERIOD 3

static const MarioBlow kSpin = { MARIO_DMG_PUNCH, 1, 40, 45 };

static MarioStrike sSpinStrike;
static int16_t sSpinFrame = SPIN_FRAMES + SPIN_REST_FRAMES;
static bool sHasSpunInAir;
static bool sIsPunchTaken;

static bool IsSpinning(void) {
    return sSpinFrame < SPIN_FRAMES;
}

// False without a flower that throws.
static bool GetThrownFlower(MarioFlower* outFlower) {
    switch (MarioTimed_GetActive()) {
        case MARIO_TIMED_FIRE:
            *outFlower = MARIO_FLOWER_FIRE;
            return true;
        case MARIO_TIMED_ICE:
            *outFlower = MARIO_FLOWER_ICE;
            return true;
        case MARIO_TIMED_GOLD:
            *outFlower = MARIO_FLOWER_GOLD;
            return true;
        default:
            return false;
    }
}

// The cloud comes right under his feet, and he goes on spinning on it.
static bool SpinOntoCloud(PlayState* play, Player* player) {
    if (MarioTimed_GetActive() != MARIO_TIMED_CLOUD || !MarioClouds_Place(play, player)) {
        return false;
    }
    MarioBody_SetVelocity((Vec3f){ 0.0f, 0.0f, 0.0f });
    MarioBody_SetForwardSpeed(0.0f);
    MarioBody_SetAction(SM64_ACT_SPIN_GROUND);
    return true;
}

// Off the ground it lifts him once per jump. The flowers that throw send a ball each way.
static void StartSpin(PlayState* play, Player* player) {
    const float* velocity = MarioBody_GetState()->velocity;
    const Vec3f speed = { velocity[0], velocity[1], velocity[2] };
    const bool isAirborne = MarioBody_IsAirborne();
    MarioFlower flower;

    if (sSpinFrame < SPIN_FRAMES + SPIN_REST_FRAMES) {
        return;
    }
    sSpinFrame = 0;
    MarioStrike_Clear(&sSpinStrike);
    if (GetThrownFlower(&flower)) {
        MarioFireballs_ThrowCross(play, player, flower);
    }
    if (isAirborne && SpinOntoCloud(play, player)) {
        return;
    }
    MarioBody_SetAction(isAirborne ? SM64_ACT_SPIN_AIR : SM64_ACT_SPIN_GROUND);
    if (isAirborne) {
        MarioBody_SetVelocity((Vec3f){ speed.x, sHasSpunInAir ? speed.y : fmaxf(speed.y, SPIN_LIFT), speed.z });
        sHasSpunInAir = true;
    }
}

static void UpdateSpin(PlayState* play, Player* player) {
    if (!MarioBody_IsAirborne()) {
        sHasSpunInAir = false;
    }
    if (IsSpinning()) {
        MarioStrike_Set(play, player, &sSpinStrike, &kSpin, player->actor.world.pos);
        if (sSpinFrame % SPIN_SPARKLE_PERIOD == 0) {
            MarioParticles_Emit(play, player, player->actor.world.pos, player->actor.shape.rot.y,
                                SM64_PARTICLE_SPARKLES);
        }
    }
    if (sSpinFrame < SPIN_FRAMES + SPIN_REST_FRAMES) {
        sSpinFrame++;
    }
}

// The white flower only spins; the others punch on the ground, throwing a ball with it, and spin in the air.
static bool UseGalaxyB(PlayState* play, Player* player, bool isPressed) {
    MarioFlower flower;
    const bool isSpinner = MarioBody_IsAirborne() || MarioTimed_GetActive() == MARIO_TIMED_CLOUD;

    if (isPressed && isSpinner) {
        StartSpin(play, player);
    } else if (isPressed && GetThrownFlower(&flower)) {
        MarioFireballs_Throw(play, player, flower);
    }
    return isSpinner;
}

static bool UseOdysseyB(PlayState* play, Player* player, bool isPressed, bool isCrouching) {
    const Input* input = &play->state.input[0];
    const uint32_t action = MarioBody_GetAction();
    const bool isPounding = action == SM64_ACT_GROUND_POUND_LAND;

    MarioThrows_ReadStick(input);
    if (!isPressed) {
        return true;
    }
    if (action == SM64_ACT_GROUND_POUND) {
        MarioBody_SetAction(SM64_ACT_DIVE);
        MarioBody_SetForwardSpeed(SM64_DIVE_SPEED);
    } else if (isCrouching && !isPounding && !MarioBody_IsAirborne() && MarioPowers_CanCrouch()) {
        MarioBody_SetAction(SM64_ACT_ROLL);
    } else if (MarioCappy_ThrowAs(play, player, isPounding ? MARIO_THROW_DOWN : MarioThrows_Choose(input)) &&
               !MarioBody_IsAirborne()) {
        MarioBody_SetAction(SM64_ACT_CAP_THROW);
    }
    return true;
}

void MarioMoves_Update(PlayState* play, Player* player) {
    const Input* input = &play->state.input[0];
    MarioBindings bindings;

    MarioControls_ReadBindings(&bindings);

    const bool isPressed = MarioPowers_CanPunch() && (input->press.button & bindings.buttons[MARIO_ACTION_PUNCH]) != 0;
    const bool isCrouching = (input->cur.button & bindings.buttons[MARIO_ACTION_CROUCH]) != 0;

    sIsPunchTaken = false;
    UpdateSpin(play, player);
    if (MarioWheel_IsOpen() || (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING)) {
        return;
    }
    if (MarioMasks_UseB(play, player, isPressed)) {
        sIsPunchTaken = true;
        return;
    }
    switch (MarioModes_Get()) {
        case MARIO_MODE_GALAXY:
            sIsPunchTaken = UseGalaxyB(play, player, isPressed);
            break;
        case MARIO_MODE_ODYSSEY:
            sIsPunchTaken = UseOdysseyB(play, player, isPressed, isCrouching);
            break;
        default:
            break;
    }
}

bool MarioMoves_IsPunchTaken(void) {
    return sIsPunchTaken;
}

void MarioMoves_Reset(void) {
    sSpinFrame = SPIN_FRAMES + SPIN_REST_FRAMES;
    sHasSpunInAir = false;
    sIsPunchTaken = false;
    MarioThrows_Reset();
}
