#include "rayman_rocket_ride.h"

#include <math.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_enemy_trace.h"
#include "rayman_menu.h"

#define LIMIT_CVAR "gMods.RaymanForm.RocketLimit"
// Rayman 2 has no ceiling; capped, Rayman's feet stay this high over the ground he took off from.
#define CAP_METRES 12.0f

// rocket_barrel.md §2 (m10_f1-f5): 14.5 m/s over the first 102 ms tick, then a steady 20 m/s in 3D.
#define LAUNCH_SPEED 14.5f
#define LAUNCH_SECONDS 0.102f
#define CRUISE_SPEED 20.0f
#define NEUTRAL_PITCH_DEGREES 2.1f
#define TURN_DEGREES_PER_SECOND 63.0f
#define TURN_RAMP_SECONDS 0.15f
#define PITCH_DEGREES_PER_SECOND 42.0f
#define DIVE_LIMIT_DEGREES (-24.6f)
#define CLIMB_LIMIT_DEGREES 27.2f
// §1: the keg rides 1.7 m over Rayman's feet and 0.2 m ahead of him.
#define HANG_METRES 1.7f
#define HANG_AHEAD_METRES 0.2f
// §3: the 10 s default fuse, with the warning under 1.5 s.
#define FUSE_SECONDS 10.0f
#define WARNING_SECONDS 1.5f
// m10_f5 f27-35: let go, Rayman drops at 9.6 m/s along the keg's heading until he lands.
#define LET_GO_SPEED 9.6f
// Rayman's feet touch ground or wall only once the keg leaves the take-off spot.
#define CRASH_GRACE_SECONDS 0.3f

// S102 / A201 ride, S154 / A225 fuse warning (out/states2/states.tsv).
#define ANIM_RIDE 201
#define ANIM_WARNING 225
#define FPS_RIDE 30.0f
#define SOUND_IGNITE_A 391
#define SOUND_IGNITE_B 392
#define SOUND_GO_VOICE 50
#define SOUND_WARNING 389

// rocket_barrel.md §5 (pwr4_r1, r2): at ignition the view cuts to behind the keg, then follows 10.3 m behind Rayman,
// aimed 2.3 m over his feet; its eye sits 0.87 m over them in level flight and drops 4.86 m per unit of pitch sine.
// Its yaw and height close in with a 0.19 s time constant, which also eases the view back to OoT's after the ride.
#define VIEW_BEHIND_METRES 10.3f
#define VIEW_AIM_METRES 2.3f
#define VIEW_LEVEL_METRES 0.87f
#define VIEW_DROP_PER_SINE 4.86f
#define VIEW_FOLLOW_SECONDS 0.19f
#define VIEW_RELEASED_WEIGHT 0.01f
#define VIEW_WALL_MARGIN 0.05f

#define STICK_FULL 60.0f
#define STICK_DEAD_ZONE 0.12f
#define DEGREES_TO_RADIANS (RAYMAN_PI / 180.0f)
#define DEGREES_TO_BINANG (65536.0f / 360.0f)
#define BGCHECK_WALL_CEILING_FLOOR ((1 << 0) | (1 << 1) | (1 << 2))
#define WALL_CHECK_RADIUS 16.0f
#define WALL_CHECK_HEIGHT 15.0f
#define CEILING_CHECK_HEIGHT 30.0f

static const char* const kLimitLabels[] = { "12 m above the take-off ground", "None, as in Rayman 2" };

static void UpdateRider(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);

typedef struct RocketView {
    float yaw;
    float height;
    // 1 while Rayman rides, easing to 0 after; the view is OoT's own at 0.
    float weight;
    // The cut keeps the height the game's camera had over Rayman.
    bool hasStartHeight;
} RocketView;

static const RaymanBodyMode kRocketMode = { "rocket", UpdateRider, NULL, false, RAYMAN_ACTION_LET_GO };
static RaymanRocket* sRidden;
static RocketView sView;

static bool IsHeightCapped(void) {
    return CVarGetInteger(LIMIT_CVAR, 0) == 0;
}

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float ReadStickAxis(int8_t raw) {
    const float axis = CLAMP(raw / STICK_FULL, -1.0f, 1.0f);
    const float magnitude = fabsf(axis);

    if (magnitude < STICK_DEAD_ZONE) {
        return 0.0f;
    }
    return copysignf((magnitude - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE), axis);
}

static Vec3f GetHeading(const RaymanRocket* rocket) {
    const float yaw = rocket->yaw * (RAYMAN_PI / 32768.0f);
    const float pitch = rocket->pitchDegrees * DEGREES_TO_RADIANS;

    return (Vec3f){ cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw) };
}

static Vec3f GetSeat(const RaymanRocket* rocket) {
    const Actor* keg = rocket->keg;
    const float yaw = rocket->yaw * (RAYMAN_PI / 32768.0f);
    const float behind = ToUnits(HANG_AHEAD_METRES);

    return (Vec3f){ keg->world.pos.x - sinf(yaw) * behind,
                    keg->world.pos.y + rocket->originHeight - ToUnits(HANG_METRES),
                    keg->world.pos.z - cosf(yaw) * behind };
}

void RaymanRocketRide_Ignite(PlayState* play, RaymanRocket* rocket, Actor* keg, float originHeight) {
    Player* player = GET_PLAYER(play);
    const int16_t facing = RaymanBody_GetFacing();
    const float yaw = facing * (RAYMAN_PI / 32768.0f);
    const float ahead = ToUnits(HANG_AHEAD_METRES);

    *rocket = (RaymanRocket){
        .keg = keg,
        .originHeight = originHeight,
        .yaw = facing,
        .pitchDegrees = NEUTRAL_PITCH_DEGREES,
        .fuseSeconds = FUSE_SECONDS,
        .takeoffY = player->actor.world.pos.y,
        .hasRider = true,
    };
    keg->world.pos = (Vec3f){ player->actor.world.pos.x + sinf(yaw) * ahead,
                              player->actor.world.pos.y + ToUnits(HANG_METRES) - originHeight,
                              player->actor.world.pos.z + cosf(yaw) * ahead };
    keg->shape.rot.y = facing;
    sRidden = rocket;
    sView = (RocketView){ .yaw = facing * (RAYMAN_PI / 32768.0f), .weight = 1.0f };
    RaymanAudio_PlayBankSound(SOUND_IGNITE_A, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_IGNITE_B, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_GO_VOICE, 1.0f);
    RaymanBody_EnterMode(&kRocketMode);
    RaymanBody_PlayModeAnim(ANIM_RIDE, true, FPS_RIDE);
    RaymanEnemyTrace_Log(play, "ROCKET ignite yaw %.1f takeoff %.1f", facing / DEGREES_TO_BINANG, rocket->takeoffY);
}

static void LetGo(PlayState* play, RaymanRocket* rocket) {
    rocket->hasRider = false;
    rocket->pitchDegrees = 0.0f;
    RaymanBody_SetModeMotion(METRES_PER_SECOND(LET_GO_SPEED), (int16_t)rocket->yaw, (int16_t)rocket->yaw, 0.0f);
    RaymanBody_Fall();
    RaymanEnemyTrace_Log(play, "ROCKET let go");
}

void RaymanRocketRide_Detach(PlayState* play, RaymanRocket* rocket) {
    if (sRidden == rocket) {
        sRidden = NULL;
    }
    if (!rocket->hasRider) {
        return;
    }
    rocket->hasRider = false;
    if (RaymanBody_IsInMode(&kRocketMode)) {
        RaymanBody_SetModeMotion(0.0f, (int16_t)rocket->yaw, (int16_t)rocket->yaw, 0.0f);
        RaymanBody_Fall();
    }
}

static void Steer(PlayState* play, RaymanRocket* rocket, float deltaSeconds) {
    const Input* input = &play->state.input[0];
    const float turn = ReadStickAxis(input->rel.stick_x);
    const float pitch = ReadStickAxis(input->rel.stick_y);
    const float targetRate = -turn * TURN_DEGREES_PER_SECOND;

    Math_StepToF(&rocket->yawRateDegrees, targetRate,
                 TURN_DEGREES_PER_SECOND / TURN_RAMP_SECONDS * deltaSeconds);
    rocket->yaw += rocket->yawRateDegrees * DEGREES_TO_BINANG * deltaSeconds;
    rocket->pitchDegrees = CLAMP(rocket->pitchDegrees - pitch * PITCH_DEGREES_PER_SECOND * deltaSeconds,
                                 DIVE_LIMIT_DEGREES, CLIMB_LIMIT_DEGREES);
}

static float CapRise(RaymanRocket* rocket, float rise) {
    const float feetY = rocket->keg->world.pos.y + rocket->originHeight - ToUnits(HANG_METRES);
    const float capY = rocket->takeoffY + ToUnits(CAP_METRES);

    if (!rocket->hasRider || !IsHeightCapped() || feetY + rise <= capY) {
        return rise;
    }
    rocket->pitchDegrees = fminf(rocket->pitchDegrees, 0.0f);
    return fmaxf(capY - feetY, 0.0f);
}

static void Move(PlayState* play, RaymanRocket* rocket, float deltaSeconds) {
    Actor* keg = rocket->keg;
    const float speed = (rocket->flightSeconds <= LAUNCH_SECONDS) ? LAUNCH_SPEED : CRUISE_SPEED;
    const Vec3f heading = GetHeading(rocket);
    const float step = ToUnits(speed) * deltaSeconds;

    keg->world.pos.x += heading.x * step;
    keg->world.pos.y += CapRise(rocket, heading.y * step);
    keg->world.pos.z += heading.z * step;
    keg->shape.rot.y = (int16_t)rocket->yaw;
    keg->world.rot.y = keg->shape.rot.y;
    Actor_UpdateBgCheckInfo(play, keg, WALL_CHECK_HEIGHT, WALL_CHECK_RADIUS, CEILING_CHECK_HEIGHT,
                            BGCHECK_WALL_CEILING_FLOOR);
}

static bool HasKegCrashed(const RaymanRocket* rocket) {
    return (rocket->keg->bgCheckFlags & (BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING | BGCHECKFLAG_GROUND)) != 0;
}

// The keg's 1.7 m of rope lets Rayman's feet skim the ground at take-off; a dive into it, or a wall, is a crash.
static bool HasRiderCrashed(const RaymanRocket* rocket, const Player* player) {
    const bool isPastTakeoff = rocket->flightSeconds > CRASH_GRACE_SECONDS;
    const bool isOnGround = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && rocket->pitchDegrees < 0.0f;
    const bool isOnWall = (player->actor.bgCheckFlags & BGCHECKFLAG_WALL) != 0;

    return rocket->hasRider && isPastTakeoff && (isOnGround || isOnWall);
}

static void UpdateFuse(PlayState* play, RaymanRocket* rocket, float deltaSeconds) {
    rocket->fuseSeconds -= deltaSeconds;
    if (rocket->isWarning || rocket->fuseSeconds >= WARNING_SECONDS) {
        return;
    }
    rocket->isWarning = true;
    RaymanAudio_PlayBankSound(SOUND_WARNING, 1.0f);
    RaymanEnemyTrace_Log(play, "ROCKET fuse warning %.2f s left", rocket->fuseSeconds);
}

bool RaymanRocketRide_Fly(PlayState* play, RaymanRocket* rocket) {
    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const Player* player = GET_PLAYER(play);
    Vec3f before = rocket->keg->world.pos;

    if (rocket->hasRider) {
        Steer(play, rocket, deltaSeconds);
    }
    rocket->flightSeconds += deltaSeconds;
    UpdateFuse(play, rocket, deltaSeconds);
    Move(play, rocket, deltaSeconds);

    const float metres = Math_Vec3f_DistXYZ(&before, &rocket->keg->world.pos) / RAYMAN_GAME_UNITS_PER_METRE;
    const bool hasCrashed = HasKegCrashed(rocket) || HasRiderCrashed(rocket, player);

    RaymanEnemyTrace_Log(play,
                         "ROCKET t %.3f pos %.1f %.1f %.1f speed %.2f yaw %.1f rate %.1f pitch %.2f fuse %.2f rider %d "
                         "feet %.2f m crash %d flags %04X",
                         rocket->flightSeconds, rocket->keg->world.pos.x, rocket->keg->world.pos.y,
                         rocket->keg->world.pos.z, metres / deltaSeconds, rocket->yaw / DEGREES_TO_BINANG,
                         rocket->yawRateDegrees, rocket->pitchDegrees, rocket->fuseSeconds, rocket->hasRider,
                         (player->actor.world.pos.y - rocket->takeoffY) / RAYMAN_GAME_UNITS_PER_METRE, hasCrashed,
                         rocket->keg->bgCheckFlags);
    return hasCrashed || rocket->fuseSeconds <= 0.0f;
}

static void UpdateRider(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    RaymanRocket* rocket = sRidden;

    if (rocket == NULL || !rocket->hasRider) {
        RaymanBody_Fall();
        return;
    }
    RaymanBody_Place(player, GetSeat(rocket), (int16_t)rocket->yaw);
    RaymanBody_PlayModeAnim(rocket->isWarning ? ANIM_WARNING : ANIM_RIDE, true, rocket->isWarning ? 0.0f : FPS_RIDE);
    if (play->state.input[0].press.button & BTN_A) {
        LetGo(play, rocket);
    }
}

static bool IsRiding(void) {
    return sRidden != NULL && sRidden->hasRider;
}

static float GetViewHeightGoal(void) {
    const float pitchSine = sinf(sRidden->pitchDegrees * DEGREES_TO_RADIANS);

    return ToUnits(VIEW_LEVEL_METRES - VIEW_DROP_PER_SINE * (pitchSine - sinf(NEUTRAL_PITCH_DEGREES * DEGREES_TO_RADIANS)));
}

static void FollowRider(float deltaSeconds) {
    const float closing = 1.0f - expf(-deltaSeconds / VIEW_FOLLOW_SECONDS);
    const float yawGoal = sRidden->yaw * (RAYMAN_PI / 32768.0f);

    sView.yaw += remainderf(yawGoal - sView.yaw, 2.0f * RAYMAN_PI) * closing;
    sView.height += (GetViewHeightGoal() - sView.height) * closing;
}

static Vec3f Mix(Vec3f from, Vec3f to, float weight) {
    return (Vec3f){ from.x + (to.x - from.x) * weight, from.y + (to.y - from.y) * weight,
                    from.z + (to.z - from.z) * weight };
}

// OoT's ground and walls stand where Rayman 2's open sky was: the eye stops in front of them.
static Vec3f KeepInSight(PlayState* play, Vec3f aim, Vec3f eye) {
    CollisionPoly* poly;
    Vec3f hit;
    s32 bgId;

    if (!BgCheck_CameraLineTest1(&play->colCtx, &aim, &eye, &hit, &poly, true, true, true, -1, &bgId)) {
        return eye;
    }
    return Mix(hit, aim, VIEW_WALL_MARGIN);
}

void RaymanRocketRide_ViewFromBehind(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    PlayState* play = camera->play;

    if (sView.weight <= 0.0f || play == NULL || camera != GET_ACTIVE_CAM(play)) {
        return;
    }

    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const Vec3f feet = GET_PLAYER(play)->actor.world.pos;
    const float behind = ToUnits(VIEW_BEHIND_METRES);

    if (!sView.hasStartHeight) {
        sView.height = eye->y - feet.y;
        sView.hasStartHeight = true;
    }
    if (IsRiding()) {
        FollowRider(deltaSeconds);
        RaymanEnemyTrace_Log(play, "ROCKET view lag %.1f deg height %.2f m",
                             remainderf(sRidden->yaw * (RAYMAN_PI / 32768.0f) - sView.yaw, 2.0f * RAYMAN_PI) *
                                 (180.0f / RAYMAN_PI),
                             sView.height / RAYMAN_GAME_UNITS_PER_METRE);
    } else {
        sView.weight *= expf(-deltaSeconds / VIEW_FOLLOW_SECONDS);
        sView.weight = (sView.weight < VIEW_RELEASED_WEIGHT) ? 0.0f : sView.weight;
    }
    const Vec3f aim = { feet.x, feet.y + ToUnits(VIEW_AIM_METRES), feet.z };
    const Vec3f chase = { feet.x - sinf(sView.yaw) * behind, feet.y + sView.height, feet.z - cosf(sView.yaw) * behind };

    *eye = Mix(*eye, KeepInSight(play, aim, chase), sView.weight);
    *at = Mix(*at, aim, sView.weight);
    *up = Mix(*up, (Vec3f){ 0.0f, 1.0f, 0.0f }, sView.weight);
}

void RaymanRocketRide_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget limit = RaymanMenu_MakeWidget(RAYMAN_MENU_CONFIG, SOH_MOD_MENU_COMBOBOX, "Rocket Limit");

    limit.cvar = LIMIT_CVAR;
    limit.values = kLimitLabels;
    limit.valueCount = ARRAY_COUNT(kLimitLabels);
    limit.tooltip = "Rayman 2's rocket barrel climbs as high as it is steered, which would fly over most of Hyrule's "
                    "walls. Capped, Rayman stays within 12 m of the ground he took off from.";
    api->RegisterMenuWidget(&limit);
}
