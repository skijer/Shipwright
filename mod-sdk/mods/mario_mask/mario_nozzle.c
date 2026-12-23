#include "mario_nozzle.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_aim.h"
#include "mario_body.h"
#include "mario_modes.h"
#include "mario_sounds.h"
#include "mario_spray.h"
#include "mario_strike.h"
#include "mario_surfaces.h"
#include "mario_wheel.h"

#define TANK_CAPACITY 4.0f
// Per game frame, or per launch.
#define SQUIRT_COST 0.00125f
#define HOVER_COST 0.004f
#define TURBO_COST 0.0015f
#define ROCKET_COST 0.25f
#define REFILL_RATE 0.2f
#define SQUIRT_SPEED 27.0f
#define SPRAY_GRAVITY 0.9f
#define JET_SPEED 13.0f
#define HOVER_FRAMES 40
#define HOVER_LIFT 8.0f
#define HOVER_HOLD 1.0f
#define ROCKET_CHARGE_FRAMES 14
#define ROCKET_SPEED 100.0f
#define TURBO_SPEED 72.0f
#define PROPELLER_IDLE_SPIN 0x300
#define PROPELLER_FULL_SPIN 0x3000

static const Vec3f kNozzleTips[MARIO_NOZZLE_COUNT] = {
    [MARIO_NOZZLE_SQUIRT] = { 0.0f, 42.0f, 1.0f },
    [MARIO_NOZZLE_HOVER] = { 12.2f, 30.5f, -12.0f },
    [MARIO_NOZZLE_ROCKET] = { 0.0f, 27.0f, -17.0f },
    [MARIO_NOZZLE_TURBO] = { 0.0f, MARIO_PROPELLER_HEIGHT, -23.0f },
};

static const MarioBlow kTurboBlow = { MARIO_DMG_PUNCH, 1, 26, 40 };

static MarioNozzle sWorn;
static float sWater = TANK_CAPACITY;
static int16_t sHoverFrames;
static int16_t sRocketCharge;
static bool sIsRocketSpent;
static MarioStrike sTurboStrike;
static int16_t sPropellerSpin;

void MarioNozzle_Wear(MarioNozzle nozzle) {
    sWorn = (sWorn == nozzle) ? MARIO_NOZZLE_NONE : nozzle;
    sRocketCharge = 0;
    MarioAim_Stop();
    MARIO_PLAY_SM64(MARIO_SOUND_CLICK);
}

MarioNozzle MarioNozzle_GetWorn(void) {
    return (MarioModes_Get() == MARIO_MODE_SUNSHINE) ? sWorn : MARIO_NOZZLE_NONE;
}

float MarioNozzle_GetWater(void) {
    return sWater / TANK_CAPACITY;
}

bool MarioNozzle_IsAiming(void) {
    return MarioAim_IsOn();
}

static bool Spend(float amount) {
    if (sWater < amount) {
        return false;
    }
    sWater -= amount;
    return true;
}

static Vec3f ToWorld(const Player* player, Vec3f local) {
    Vec3f world = player->actor.world.pos;
    MtxF back;

    if (!MarioBody_GetBack(&back)) {
        return world;
    }
    world.x = back.mf[0][0] * local.x + back.mf[1][0] * local.y + back.mf[2][0] * local.z + back.mf[3][0];
    world.y = back.mf[0][1] * local.x + back.mf[1][1] * local.y + back.mf[2][1] * local.z + back.mf[3][1];
    world.z = back.mf[0][2] * local.x + back.mf[1][2] * local.y + back.mf[2][2] * local.z + back.mf[3][2];
    return world;
}

// The bell's mouth goes up and down with the head.
static Vec3f GetSquirtTip(const Player* player) {
    const Vec3f* level = &kNozzleTips[MARIO_NOZZLE_SQUIRT];
    const float sine = Math_SinS(MarioAim_GetPitch());
    const float cosine = Math_CosS(MarioAim_GetPitch());
    const float up = level->y - MARIO_SQUIRT_HEAD_HEIGHT;
    const float ahead = level->z - MARIO_PUMP_BACK;

    return ToWorld(player, (Vec3f){ level->x, MARIO_SQUIRT_HEAD_HEIGHT + up * cosine - ahead * sine,
                                    MARIO_PUMP_BACK + up * sine + ahead * cosine });
}

static bool IsSwimming(void) {
    return (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING) != 0;
}

// Thrown a little high, so the arc falls on the target.
static Vec3f AimVelocity(Vec3f from, Vec3f target) {
    const Vec3f to = { target.x - from.x, target.y - from.y, target.z - from.z };
    const float distance = fmaxf(sqrtf(SQ(to.x) + SQ(to.y) + SQ(to.z)), 1.0f);
    const float frames = distance / SQUIRT_SPEED;

    return (Vec3f){ to.x / frames, to.y / frames + SPRAY_GRAVITY * (frames + 1.0f) * 0.5f, to.z / frames };
}

static void Squirt(PlayState* play, Player* player) {
    const int16_t yaw = player->actor.shape.rot.y;
    const Vec3f ahead = { Math_SinS(yaw) * SQUIRT_SPEED, 0.0f, Math_CosS(yaw) * SQUIRT_SPEED };

    if (!MarioBody_IsAirborne() && !IsSwimming()) {
        MarioAim_Start(player);
        MarioBody_SetForwardSpeed(0.0f);
    }

    const Vec3f tip = GetSquirtTip(player);

    if (!Spend(SQUIRT_COST)) {
        return;
    }
    MarioSpray_Emit(play, player, 0, tip, MarioAim_IsOn() ? AimVelocity(tip, MarioAim_GetTarget(play)) : ahead, true);
    MARIO_PLAYER_SFX(player, NA_SE_EV_WATER_WALL - SFX_FLAG);
}

static void Hover(PlayState* play, Player* player) {
    const float* velocity = MarioBody_GetState()->velocity;
    const Vec3f down = { 0.0f, -JET_SPEED, 0.0f };
    Vec3f tip = kNozzleTips[MARIO_NOZZLE_HOVER];

    if (IsSwimming() || sHoverFrames >= HOVER_FRAMES || !Spend(HOVER_COST)) {
        return;
    }
    if (!MarioBody_IsAirborne()) {
        MarioBody_SetAction(SM64_ACT_FREEFALL);
    }

    // He climbs at first and then only holds his height.
    const float lift = HOVER_LIFT + (HOVER_HOLD - HOVER_LIFT) * sHoverFrames / HOVER_FRAMES;

    sHoverFrames++;
    MarioBody_SetVelocity((Vec3f){ velocity[0], lift, velocity[2] });
    MarioSpray_Emit(play, player, 0, ToWorld(player, tip), down, false);
    tip.x = -tip.x;
    MarioSpray_Emit(play, player, 1, ToWorld(player, tip), down, false);
    MARIO_PLAYER_SFX(player, NA_SE_EV_WATER_WALL - SFX_FLAG);
}

static void ChargeRocket(PlayState* play, Player* player) {
    const float* velocity = MarioBody_GetState()->velocity;

    if (IsSwimming() || sIsRocketSpent || ++sRocketCharge < ROCKET_CHARGE_FRAMES) {
        return;
    }
    sRocketCharge = 0;
    sIsRocketSpent = true;
    if (!Spend(ROCKET_COST)) {
        MARIO_PLAY_SM64(MARIO_SOUND_BUZZ);
        return;
    }
    MarioBody_SetAction(SM64_ACT_FREEFALL);
    MarioBody_SetVelocity((Vec3f){ velocity[0], ROCKET_SPEED, velocity[2] });
    MARIO_PLAY_SM64(MARIO_SOUND_LAUNCH);
    MARIO_PLAY_SM64(MARIO_SOUND_YAHOO);
}

static void Turbo(PlayState* play, Player* player) {
    const int16_t yaw = player->actor.shape.rot.y;
    const Vec3f back = { -Math_SinS(yaw) * JET_SPEED, 1.0f, -Math_CosS(yaw) * JET_SPEED };

    if (!Spend(TURBO_COST)) {
        return;
    }
    if (!MarioBody_IsAirborne() && !IsSwimming()) {
        MarioBody_SetAction(SM64_ACT_WALKING);
    }
    sPropellerSpin += PROPELLER_FULL_SPIN;
    MarioBody_SetForwardSpeed(TURBO_SPEED);
    MarioSpray_Emit(play, player, 0, ToWorld(player, kNozzleTips[MARIO_NOZZLE_TURBO]), back, false);
    MarioStrike_Set(play, player, &sTurboStrike, &kTurboBlow, player->actor.world.pos);
    MARIO_PLAYER_SFX(player, NA_SE_EV_WATER_WALL - SFX_FLAG);
}

static void Use(PlayState* play, Player* player) {
    switch (MarioNozzle_GetWorn()) {
        case MARIO_NOZZLE_SQUIRT:
            Squirt(play, player);
            break;
        case MARIO_NOZZLE_HOVER:
            Hover(play, player);
            break;
        case MARIO_NOZZLE_ROCKET:
            ChargeRocket(play, player);
            break;
        case MARIO_NOZZLE_TURBO:
            Turbo(play, player);
            break;
        default:
            break;
    }
}

static void TrailRocket(PlayState* play, Player* player) {
    if (sIsRocketSpent && MarioBody_IsAirborne() && MarioBody_GetState()->velocity[1] > 0.0f) {
        MarioSpray_Emit(play, player, 0, ToWorld(player, kNozzleTips[MARIO_NOZZLE_ROCKET]),
                        (Vec3f){ 0.0f, -JET_SPEED, 0.0f }, false);
    }
}

// Wading is enough.
static void RefillInWater(PlayState* play, const Player* player) {
    const Vec3f* mario = &player->actor.world.pos;

    if (MarioSurfaces_GetWaterLevel(play, mario->x, mario->z) > mario->y) {
        sWater = fminf(sWater + REFILL_RATE, TANK_CAPACITY);
    }
}

static void Rest(bool isHeld) {
    if (!MarioBody_IsAirborne()) {
        sHoverFrames = 0;
    }
    if (!isHeld) {
        MarioAim_Stop();
        sRocketCharge = 0;
        if (!MarioBody_IsAirborne()) {
            sIsRocketSpent = false;
        }
    }
}

void MarioNozzle_Update(PlayState* play, Player* player) {
    const bool isHeld = MarioBody_IsDriven() && !MarioWheel_IsOpen() && MarioNozzle_GetWorn() != MARIO_NOZZLE_NONE &&
                        (play->state.input[0].cur.button & BTN_R) != 0;

    sPropellerSpin += PROPELLER_IDLE_SPIN;
    Rest(isHeld);
    if (MarioNozzle_GetWorn() != MARIO_NOZZLE_NONE) {
        RefillInWater(play, player);
    }
    if (isHeld) {
        Use(play, player);
    }
    if (MarioNozzle_GetWorn() == MARIO_NOZZLE_ROCKET) {
        TrailRocket(play, player);
    }
    MarioAim_Update(play, player);
    MarioSpray_Update(play);
}

void MarioNozzle_Draw(PlayState* play, Player* player) {
    const MarioNozzle worn = MarioNozzle_GetWorn();
    MtxF back;

    MarioSpray_Draw(play);
    if (worn == MARIO_NOZZLE_NONE || !MarioBody_GetBack(&back)) {
        return;
    }
    Matrix_Push();
    Matrix_Put(&back);
    MarioGear_DrawPump(play, &(MarioPumpLook){ worn, MarioNozzle_GetWater(), sPropellerSpin, MarioAim_GetPitch() },
                       NULL);
    Matrix_Pop();
    MarioAim_DrawReticle(play);
}

void MarioNozzle_Reset(void) {
    MarioAim_Reset();
    MarioSpray_Reset();
    sRocketCharge = 0;
    sHoverFrames = 0;
    sIsRocketSpent = false;
}

void MarioNozzle_Register(const SOHModApi* api) {
    MarioAim_Register(api);
}
