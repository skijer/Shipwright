#include "wolf_damage.h"
#include "overlays/actors/ovl_En_Rd/z_en_rd.h"

typedef enum {
    DANM_DAM,
    DANM_DAM_LEFT,
    DANM_DAM_RIGHT,
    DANM_AIR_FRONT,
    DANM_AIR_BACK,
    DANM_AIR_LEFT,
    DANM_AIR_RIGHT,
    DANM_FRONT_GETUP,
    DANM_BACK_GETUP,
    DANM_LEFT_GETUP,
    DANM_RIGHT_GETUP,
    DANM_LAND_START,
    DANM_ELEC_GROUND,
    DANM_ELEC_AIR,
    DANM_STUNNED,
    DANM_MIDNA_SHOCK,
    DANM_DIE,
    DANM_SWIM_DIE,
    DANM_SWIM_DROWN,
    DANM_COUNT,
} DamageAnim;

typedef struct {
    TpAnm frontRise;
    TpAnm backRise;
    TpAnm leftRise;
    TpAnm rightRise;
    s16 rotationSpeed;
    f32 gravity;
    f32 interp;
    f32 speedH;
    f32 speedV;
    f32 bounce;
    f32 decel;
} TpLargeDamage;

typedef struct {
    s16 yaw;
    f32 speedH;
    f32 speedV;
    bool isHuge;
    bool isQuiet;
} WolfLaunch;

typedef struct {
    bool isFresh;
    bool hasAttacker;
    u8 knockbackType;
    f32 knockbackSpeed;
    f32 knockbackYVelocity;
    s16 blowYaw;
} WolfHit;

typedef struct {
    DamageAnim airAnim;
    DamageAnim wallGetup;
    bool isHuge;
    bool isTumbleX;
    s16 tumbleTarget;
} WolfFlight;

typedef struct {
    bool isBackRoll;
    bool isWakeup;
    bool isWaitingToWake;
    f32 cancel;
    f32 voiceFrame;
    const char* voice;
} WolfGetup;

typedef struct {
    bool isStarted;
    bool isInWater;
    bool isWaking;
} WolfDeath;

typedef enum {
    RESTART_VOID,
    RESTART_LAVA,
    RESTART_QUICKSAND,
} WolfRestart;

typedef enum {
    SINK_NONE,
    SINK_PENDING,
    SINK_SINKING,
    SINK_DONE,
} WolfSinkState;

static void UpdateFreeze(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateFlight(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateWallHit(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateGetup(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateFloorDamage(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateLandDamage(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateElecDamage(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateScreamWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateMidnaRideShock(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDeadFall(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSink(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kFreezeProc = { "wolf_freeze", UpdateFreeze, 0 };
static const WolfModuleProc kFlightProc = { "wolf_large_damage", UpdateFlight, 0 };
static const WolfModuleProc kWallHitProc = { "wolf_large_damage_wall", UpdateWallHit, 0 };
static const WolfModuleProc kGetupProc = { "wolf_large_damage_up", UpdateGetup, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kFloorDamageProc = { "wolf_poly_damage", UpdateFloorDamage, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kLandDamageProc = { "wolf_land_damage", UpdateLandDamage, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kElecProc = { "wolf_elec_damage", UpdateElecDamage, 0 };
static const WolfModuleProc kScreamProc = { "wolf_scream_wait", UpdateScreamWait, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kMidnaShockProc = { "wolf_midna_ride_shock", UpdateMidnaRideShock,
                                                WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kDeadFallProc = { "wolf_dead_fall", UpdateDeadFall, 0 };
static const WolfModuleProc kSinkProc = { "wolf_lava_return", UpdateSink, 0 };

static const char* const kDamageAnimNames[DANM_COUNT] = {
    "wl_dam",     "wl_daml",    "wl_damr",    "wl_damff",    "wl_damfb",      "wl_damfl", "wl_damfr",
    "wl_damffup", "wl_damfbup", "wl_damflup", "wl_damfrup",  "wl_landdamast", "wl_numba", "wl_numbb",
    "wl_waitf",   "wl_mdshock", "wl_die",     "wl_swimdiea", "wl_swimdiep",
};

// daAlinkHIO_wlDamLarge_c0 and daAlinkHIO_wlDamHuge_c0.
static const TpLargeDamage kLarge = {
    { 49, 1.0f, 0, 3, 40 },
    { 39, 1.0f, 0, 3, 35 },
    { 34, 1.1f, 0, 3, 32 },
    { 34, 1.1f, 0, 3, 32 },
    1300,
    -5.2f,
    3.0f,
    10.0f,
    15.0f,
    15.0f,
    0.5f,
};

static const TpLargeDamage kHuge = {
    { 49, 1.1f, 0, 3, 40 },
    { 39, 1.1f, 0, 3, 35 },
    { 34, 1.2f, 0, 3, 30 },
    { 34, 1.2f, 0, 3, 30 },
    2000,
    -7.5f,
    3.0f,
    85.0f,
    45.0f,
    15.0f,
    0.5f,
};

// daAlinkHIO_wlDamage_c0 and daAlinkHIO_wlDamFall_c0.
static const TpAnm kPolygonAnm = { 9, 1.1f, 0, 3, 7 };

static const TpAnm kLandingAnm = { 11, 1.0f, 0, 3, 12 };

static const TpAnm kLandRiseAnm = { 17, 0.8f, 0, 0, 12 };

#define RETURN_WAKEUP_ANM_SPEED 0.7f

#define WAKEUP_START_FRAME 16.0f

#define WAKEUP_VOICE_FRAME 24.0f

#define BACK_GETUP_VOICE_FRAME 20.0f

#define FRONT_GETUP_VOICE_FRAME 32.0f

#define LAND_RISE_VOICE_FRAME 4.0f

#define SCREAM_GETUP_START_FRAME 20.0f

#define MIDNA_SHOCK_CANCEL_FRAME 11.0f

#define ICE_DAMAGE_ANM_SPEED 0.25f

#define ICE_DAMAGE_END_FRAME 3.0f

#define FREEZE_TICKS 90.0f

#define FREEZE_DAMAGE_PERIOD 45.0f

#define FREEZE_ESCAPE_TICKS 2.0f

#define FREEZE_SPIN_INPUT 0x1000

#define ELEC_TICKS 45.0f

#define ELEC_SHOCK_TIMER 40

#define WALL_HIT_MAX_ANGLE 0x1555

#define WALL_BOUNCE_SHIFT 35.0f

#define WALL_HIT_ANM_START 2.0f

#define WALL_HIT_ANM_END 3.0f

#define SMALL_LAND_START_FRAME 3.0f

#define SMALL_LAND_STOP_TICKS 15.0f

#define BIG_LAND_STOP_TICKS 25.0f

#define BIG_LAND_DROP 800.0f

#define SWIM_DIE_GAME_OVER_FRAME 70.0f

#define DIE_BODY_DROP_FRAME 114.0f

#define DEATH_HOLD_FRAMES 2.0f

#define RUN_FLINCH_SPEED_RATE 0.7f

#define TP_DAMAGE_TO_HEALTH 4

#define REDEAD_SCREAM_ACTION 7

#define REDEAD_SCREAM_FRAMES 60

#define REDEAD_GAZE_FRAMES 40

#define BACKBONE2_JOINT 2

#define FLOOR_TYPE_LAVA_VOID 9

#define SUNK_HEAD_MARGIN 8.0f

static WolfAnim sAnims[DANM_COUNT];
static bool sAreAnimsCached;
static WolfHit sHit;
static WolfFlight sFlight;
static WolfGetup sGetup;
static WolfDeath sDeath;
static s16 sTumbleX;
static s16 sTumbleZ;
static bool sIsElecLarge;
static bool sIsElecAirborne;
static s16 sElecBlowYaw;
static f32 sFreezeElapsed;
static bool sIsLandRising;
static bool sIsLandChecked;
static s32 sScreamFrames;
static bool sIsScreamRecovering;
static bool sIsRideShockRequested;
static WolfSinkState sSinkState;
static WolfRestart sSinkKind;
static WolfRestart sLastRestart;
static bool sIsWakeupPending;
static bool sIsRestartVoiced;

static WolfAnim GetDamageAnim(DamageAnim id) {
    if (!sAreAnimsCached) {
        for (s32 i = 0; i < DANM_COUNT; i++) {
            sAnims[i] = FindWolfAnim(kDamageAnimNames[i]);
        }
        sAreAnimsCached = gAssetsLoaded;
    }
    return sAnims[id] == WANM_NONE ? WANM_DMG_BACK : sAnims[id];
}

// TP's getDirectionFromAngle.
static WolfDir GetDamageDirection(s16 angle) {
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

// The flinch faces where the blow came from: the blow pushes along blowYaw, so its source lies opposite.
WolfAnim GetFlinchAnim(s16 blowYaw) {
    switch (GetDamageDirection((s16)(blowYaw + 0x8000 - gWolf.shapeYaw))) {
        case DIR_FORWARD:
            return WANM_DMG_FRONT;
        case DIR_BACKWARD:
            return WANM_DMG_BACK;
        case DIR_LEFT:
            return GetDamageAnim(DANM_DAM_LEFT);
        case DIR_RIGHT:
            return GetDamageAnim(DANM_DAM_RIGHT);
        default:
            return WANM_DMG_BACK;
    }
}

static const TpLargeDamage* GetLargeParams(bool isHuge) {
    return isHuge ? &kHuge : &kLarge;
}

static bool IsInWater(WolfBody* body) {
    bool isPlayerInWater = body->player != NULL && (body->player->stateFlags1 & PLAYER_STATE1_IN_WATER);
    return isPlayerInWater || HasProcFlag(WOLF_PROC_FLAG_IN_WATER);
}

static void SpawnLandDust(PlayState* play, Actor* actor) {
    f32 scale = RenderScale() / DEFAULT_RENDER_SCALE;
    for (s32 paw = PAW_FRONT_LEFT; paw <= PAW_BACK_RIGHT; paw++) {
        Vec3f pos;
        if (GetPawWorldPos(actor, paw, &pos)) {
            WolfEffects_SpawnFoot(play, actor, &pos, WOLF_FOOT_LAND, scale);
        }
    }
}

static void PlayVoiceAtFrame(const char* voice, f32 frame) {
    if (voice != NULL && DidFramePass(frame)) {
        PlayVoice(voice);
    }
}

// TP's setDamagePoint in quarter hearts; OnPlayerHealthChange doubles it like damageMagnification.
static void InflictTpDamage(PlayState* play, WolfBody* body, s32 tpDamage) {
    if (body->player != NULL) {
        Health_ChangeBy(play, (s16)(-tpDamage * TP_DAMAGE_TO_HEALTH));
    }
}

void ApplyWolfDamageTumble(u32 bone, WolfJointPose* pose) {
    bool isFlying = IsModuleProc(&kFlightProc) || IsModuleProc(&kWallHitProc);
    if (!isFlying || gWolfModel.boneParent[bone] >= 0) {
        return;
    }
    f32 sx = Math_SinS((s16)(sTumbleX / 2));
    f32 cx = Math_CosS((s16)(sTumbleX / 2));
    f32 sz = Math_SinS((s16)(sTumbleZ / 2));
    f32 cz = Math_CosS((s16)(sTumbleZ / 2));
    f32 t[4] = { sx * cz, -sx * sz, cx * sz, cx * cz };
    f32 r[4];
    memcpy(r, pose->rotation, sizeof(r));
    pose->rotation[0] = t[3] * r[0] + t[0] * r[3] + t[1] * r[2] - t[2] * r[1];
    pose->rotation[1] = t[3] * r[1] - t[0] * r[2] + t[1] * r[3] + t[2] * r[0];
    pose->rotation[2] = t[3] * r[2] + t[0] * r[1] - t[1] * r[0] + t[2] * r[3];
    pose->rotation[3] = t[3] * r[3] - t[0] * r[0] - t[1] * r[1] - t[2] * r[2];
}

// TP's setWolfHeadDamage: an upper-body flinch that leaves the current proc running.
static void PlayHeadDamage(void) {
    PlayVoice("WL_V_DAMAGE");
}

static void StartSmallDamage(WolfBody* body) {
    body->actor->world.rot.y = sHit.blowYaw;
    StartDamage(body);
}

// TP's procWolfDamageInit ice branch: the flinch slowed to a stop three frames in, then frozen solid.
static void StartFreeze(PlayState* play, WolfBody* body) {
    SwitchModuleProc(&kFreezeProc);
    SetAnim(GetFlinchAnim(sHit.blowYaw), ICE_DAMAGE_ANM_SPEED, kFlinchAnm.start, ICE_DAMAGE_END_FRAME,
            kFlinchAnm.interp);
    SetRootOverride(1.0f);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.procValue = FREEZE_TICKS;
    sFreezeElapsed = 0.0f;
    PlayVoice("WL_V_DAMAGE_FREEZE");
}

// TP's freezeTimerDamage: the ice wears off with time, faster for every button press and stick spin.
static void UpdateFreezeTimer(PlayState* play, WolfBody* body, const WolfInput* in) {
    f32 ticks = TpTicks();
    f32 previousElapsed = sFreezeElapsed;
    gWolf.procValue -= ticks;
    sFreezeElapsed += ticks;
    if ((s32)(sFreezeElapsed / FREEZE_DAMAGE_PERIOD) > (s32)(previousElapsed / FREEZE_DAMAGE_PERIOD)) {
        InflictTpDamage(play, body, 1);
    }
    if (in->aPress || in->bPress) {
        gWolf.procValue -= FREEZE_ESCAPE_TICKS;
    }
    if (IsInputOn(in) && AngleDistance(in->stickYaw, gWolf.prevStickYaw) > FREEZE_SPIN_INPUT) {
        gWolf.procValue -= FREEZE_ESCAPE_TICKS;
    }
    gWolf.procValue = MAX(gWolf.procValue, 0.0f);
}

static void UpdateFreeze(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (body->player != NULL) {
        body->player->stateFlags2 |= PLAYER_STATE2_FROZEN;
    }
    UpdateFreezeTimer(play, body, in);
    if (!IsAnimDone() || gWolf.procValue > 0.0f) {
        return;
    }
    Vec3f center;
    if (!GetJointWorldPos(body->actor, BACKBONE2_JOINT, &center)) {
        center = body->actor->world.pos;
    }
    EffectSsIcePiece_SpawnBurst(play, &center, RenderScale() / DEFAULT_RENDER_SCALE);
    Player_PlaySfx(body->actor, NA_SE_PL_ICE_BROKEN);
    StartSpin(play, body, true);
    // procWolfRollAttackInit(1, 2) breaks out from mSpiderThreadEscapeStartF, frame 0.
    gWolf.frame = 0.0f;
    gWolf.prevFrame = 0.0f;
}

// TP's procCoLargeDamageInit body: the side the wolf flies to picks the tumble and the turned shape.
static void StartFlight(WolfBody* body, WolfDir dir, bool isHuge) {
    const TpLargeDamage* params = GetLargeParams(isHuge);
    s16 flightYaw = gWolf.moveYaw;

    SwitchModuleProc(&kFlightProc);
    gWolf.gravity = params->gravity;
    sFlight.isHuge = isHuge;
    switch (dir) {
        case DIR_FORWARD:
            sFlight.airAnim = DANM_AIR_BACK;
            sFlight.tumbleTarget = 0;
            sFlight.isTumbleX = true;
            gWolf.shapeYaw = flightYaw;
            break;
        case DIR_RIGHT:
            sFlight.airAnim = DANM_AIR_LEFT;
            sFlight.tumbleTarget = 0x2000;
            sFlight.isTumbleX = false;
            gWolf.shapeYaw = (s16)(flightYaw + 0x4000);
            break;
        case DIR_LEFT:
            sFlight.airAnim = DANM_AIR_RIGHT;
            sFlight.tumbleTarget = -0x2000;
            sFlight.isTumbleX = false;
            gWolf.shapeYaw = (s16)(flightYaw - 0x4000);
            break;
        default:
            sFlight.airAnim = DANM_AIR_FRONT;
            sFlight.tumbleTarget = -0x3FFF;
            sFlight.isTumbleX = true;
            gWolf.shapeYaw = (s16)(flightYaw + 0x8000);
            break;
    }
    SetAnim(GetDamageAnim(sFlight.airAnim), 1.0f, 0.0f, -1.0f, params->interp);
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
}

static void Launch(WolfBody* body, const WolfLaunch* launch) {
    ResetCombo();
    gWolf.dashModeTicks = 0.0f;
    gWolf.moveYaw = launch->yaw;
    sTumbleX = 0;
    sTumbleZ = 0;
    StartFlight(body, GetDamageDirection((s16)(launch->yaw - gWolf.shapeYaw)), launch->isHuge);
    gWolf.speedF = launch->speedH;
    body->actor->velocity.y = TpSpeed(launch->speedV);
    if (!launch->isQuiet) {
        PlayVoice("WL_V_DAMAGE");
    }
}

static void LaunchWithTpSpeeds(WolfBody* body, s16 yaw, bool isHuge, bool isQuiet) {
    const TpLargeDamage* params = GetLargeParams(isHuge);
    WolfLaunch launch = { yaw, params->speedH, params->speedV, isHuge, isQuiet };
    Launch(body, &launch);
}

// TP's procCoLargeDamageInit with a getup type: the wolf slides off the wall it splatted against.
static void FallOffWall(WolfBody* body) {
    static const WolfDir kGetupDirections[] = { DIR_FORWARD, DIR_BACKWARD, DIR_LEFT, DIR_RIGHT };
    WolfDir dir = kGetupDirections[sFlight.wallGetup - DANM_FRONT_GETUP];
    const TpLargeDamage* params = GetLargeParams(sFlight.isHuge);
    s16 tumbleX = sTumbleX;
    s16 tumbleZ = sTumbleZ;

    StartFlight(body, dir, sFlight.isHuge);
    sTumbleX = tumbleX;
    sTumbleZ = tumbleZ;
    gWolf.speedF = params->bounce;
    body->actor->world.pos.x += TpLength(WALL_BOUNCE_SHIFT) * Math_SinS(gWolf.moveYaw);
    body->actor->world.pos.z += TpLength(WALL_BOUNCE_SHIFT) * Math_CosS(gWolf.moveYaw);
    body->actor->velocity.y = 0.0f;
}

// TP's procCoLargeDamageWallInit: only a wall met head-on catches the wolf.
static bool TryWallHit(WolfBody* body) {
    const TpLargeDamage* params = GetLargeParams(sFlight.isHuge);
    Actor* actor = body->actor;
    bool isHeadOn = AngleDistance(actor->wallYaw, (s16)(gWolf.moveYaw + 0x8000)) <= WALL_HIT_MAX_ANGLE;
    if (!(actor->bgCheckFlags & BG_TOUCHING_WALL) || gWolf.speedF <= params->bounce || !isHeadOn) {
        return false;
    }
    DamageAnim airAnim = sFlight.airAnim;
    SwitchModuleProc(&kWallHitProc);
    gWolf.moveYaw = actor->wallYaw;
    switch (airAnim) {
        case DANM_AIR_BACK:
            sFlight.wallGetup = DANM_BACK_GETUP;
            SetAnim(GetDamageAnim(DANM_AIR_FRONT), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
            sTumbleX = 0;
            break;
        case DANM_AIR_LEFT:
            sFlight.wallGetup = DANM_LEFT_GETUP;
            SetAnim(GetDamageAnim(DANM_LEFT_GETUP), 1.0f, WALL_HIT_ANM_START, WALL_HIT_ANM_END, DAMAGE_INTERP);
            sTumbleZ = -0x4000;
            break;
        case DANM_AIR_RIGHT:
            sFlight.wallGetup = DANM_RIGHT_GETUP;
            SetAnim(GetDamageAnim(DANM_RIGHT_GETUP), 1.0f, WALL_HIT_ANM_START, WALL_HIT_ANM_END, DAMAGE_INTERP);
            sTumbleZ = 0x4000;
            break;
        default:
            sFlight.wallGetup = DANM_FRONT_GETUP;
            SetAnim(GetDamageAnim(DANM_AIR_BACK), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
            sTumbleX = 0;
            break;
    }
    gWolf.speedF = 0.0f;
    gWolf.gravity = 0.0f;
    actor->velocity.y = 0.0f;
    Player_PlaySfx(actor, NA_SE_PL_BODY_HIT);
    return true;
}

static void UpdateWallHit(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.gravity = 0.0f;
    body->actor->velocity.y = 0.0f;
    if (IsAnimDone()) {
        FallOffWall(body);
    }
}

static void StartGetup(PlayState* play, WolfBody* body) {
    const TpLargeDamage* params = GetLargeParams(sFlight.isHuge);
    const TpAnm* rise;
    DamageAnim getup;

    SwitchModuleProc(&kGetupProc);
    sGetup = (WolfGetup){ 0 };
    switch (sFlight.airAnim) {
        case DANM_AIR_BACK:
            getup = DANM_BACK_GETUP;
            rise = &params->backRise;
            sGetup.isBackRoll = true;
            sGetup.voice = "WL_V_NOSE";
            sGetup.voiceFrame = BACK_GETUP_VOICE_FRAME;
            break;
        case DANM_AIR_LEFT:
            getup = DANM_LEFT_GETUP;
            rise = &params->leftRise;
            break;
        case DANM_AIR_RIGHT:
            getup = DANM_RIGHT_GETUP;
            rise = &params->rightRise;
            break;
        default:
            getup = DANM_FRONT_GETUP;
            rise = &params->frontRise;
            sGetup.voice = "WL_V_FAILED";
            sGetup.voiceFrame = FRONT_GETUP_VOICE_FRAME;
            break;
    }
    SetAnimTp(GetDamageAnim(getup), rise);
    sGetup.cancel = rise->cancel;
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    Player_PlaySfx(body->actor, NA_SE_PL_BOUND);
    SpawnLandDust(play, body->actor);
}

// TP's procWolfLargeDamageUpInit(-2): the wake-up after a void-out, lava or quicksand restart.
static void StartRestartWakeup(void) {
    SwitchModuleProc(&kGetupProc);
    sGetup = (WolfGetup){ 0 };
    sGetup.isWakeup = true;
    sGetup.isWaitingToWake = true;
    sGetup.cancel = kLarge.frontRise.cancel;
    SetAnim(GetDamageAnim(DANM_FRONT_GETUP), 0.0f, WAKEUP_START_FRAME, kLarge.frontRise.end, 0.0f);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
}

// The back roll ends facing the other way: hand the turned shape over as TP's commonProcInit does.
static void FlipShape(void) {
    SkinnedModel_RotateRoot(&gWolfModel, (s16)-0x8000);
    gWolf.shapeYaw = (s16)(gWolf.shapeYaw + 0x8000);
    gWolf.moveYaw = gWolf.shapeYaw;
}

static void LeaveGetup(PlayState* play, WolfBody* body, const WolfInput* in, bool requireInput) {
    bool isBackRoll = sGetup.isBackRoll;
    if (isBackRoll) {
        FlipShape();
    }
    if (!NextAction(play, body, in, requireInput) && isBackRoll) {
        FlipShape();
    }
}

static void UpdateGetup(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sGetup.isWaitingToWake) {
        sGetup.isWaitingToWake = false;
        gWolf.rate = RETURN_WAKEUP_ANM_SPEED;
        return;
    }
    if (sGetup.isBackRoll) {
        SetRootOverride(2.0f * (0.5f - gWolf.frame / gWolf.end));
    }
    if (sGetup.isWakeup) {
        PlayVoiceAtFrame("WL_V_RESTART", WAKEUP_VOICE_FRAME);
    }
    PlayVoiceAtFrame(sGetup.voice, sGetup.voiceFrame);
    if (IsAnimDone()) {
        LeaveGetup(play, body, in, false);
    } else if (gWolf.frame > sGetup.cancel) {
        LeaveGetup(play, body, in, true);
    }
}

static void UpdateFlight(PlayState* play, WolfBody* body, const WolfInput* in) {
    const TpLargeDamage* params = GetLargeParams(sFlight.isHuge);
    s16* tumble = sFlight.isTumbleX ? &sTumbleX : &sTumbleZ;
    Math_StepToS(tumble, sFlight.tumbleTarget, (s16)(params->rotationSpeed * TpTicks()));
    ChaseF(&gWolf.speedF, 0.0f, params->decel);
    if (gWolf.procTimer == 0) {
        gWolf.procTimer = 1;
        return;
    }
    if (IsOnGround(body)) {
        StartGetup(play, body);
        return;
    }
    TryWallHit(body);
}

// TP's procCoPolyDamageInit: a burning or spiked floor.
static void StartFloorDamage(WolfBody* body) {
    SwitchModuleProc(&kFloorDamageProc);
    SetAnimTp(GetDamageAnim(DANM_DAM), &kPolygonAnm);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    PlayVoice("WL_V_DAMAGE");
}

static void UpdateFloorDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kPolygonAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

// TP's procWolfLandDamageInit; OoT already measured the drop and took the hearts.
static void StartLandDamage(PlayState* play, WolfBody* body, bool isBig) {
    SwitchModuleProc(&kLandDamageProc);
    SetAnim(WANM_FALL_LAND, kLandingAnm.speed, isBig ? kLandingAnm.start : SMALL_LAND_START_FRAME, kLandingAnm.end,
            -1.0f);
    gWolf.procValue = isBig ? BIG_LAND_STOP_TICKS : SMALL_LAND_STOP_TICKS;
    gWolf.speedF = 0.0f;
    sIsLandRising = false;
    PlayVoice("WL_V_LAND_DAMAGE");
    SpawnLandDust(play, body->actor);
}

static void UpdateLandDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sIsLandRising) {
        PlayVoiceAtFrame("WL_V_FAILED", LAND_RISE_VOICE_FRAME);
        if (IsAnimDone()) {
            NextAction(play, body, in, false);
        } else if (gWolf.frame > kLandRiseAnm.cancel) {
            NextAction(play, body, in, true);
        }
        return;
    }
    if (!IsAnimDone()) {
        return;
    }
    if (gWolf.procValue > 0.0f) {
        gWolf.procValue -= TpTicks();
        return;
    }
    SetAnimTp(GetDamageAnim(DANM_LAND_START), &kLandRiseAnm);
    sIsLandRising = true;
}

// StartLand plays OoT's hurt landing; TP's land damage proc takes it over before its first update.
static bool TryLandDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (gWolf.proc != PROC_WOLF_LAND || gWolf.anim != WANM_FALL_LAND) {
        sIsLandChecked = false;
        return false;
    }
    if (sIsLandChecked) {
        return false;
    }
    sIsLandChecked = true;
    f32 drop = gWolf.fallStartY - body->actor->world.pos.y;
    StartLandDamage(play, body, drop >= BIG_LAND_DROP);
    return true;
}

// TP's procCoElecDamageInit: numb on the ground, or hung in the air (and at the surface) for 45 frames.
static void StartElecDamage(WolfBody* body, bool isLarge) {
    sIsElecAirborne = !IsOnGround(body) || IsInWater(body);
    sIsElecLarge = isLarge;
    sElecBlowYaw = sHit.blowYaw;
    SwitchModuleProc(&kElecProc);
    SetAnim(GetDamageAnim(sIsElecAirborne ? DANM_ELEC_AIR : DANM_ELEC_GROUND), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.loop = true;
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.procValue = ELEC_TICKS;
    PlayVoice("WL_V_DAMAGE_ELEC");
}

static void UpdateElecDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sIsElecAirborne) {
        gWolf.gravity = 0.0f;
        body->actor->velocity.y = 0.0f;
    }
    if (body->player != NULL) {
        body->player->bodyShockTimer = ELEC_SHOCK_TIMER;
    }
    Audio_PlayActorSound2(body->actor, NA_SE_PL_SPARK - SFX_FLAG);
    gWolf.procValue -= TpTicks();
    if (gWolf.procValue > 0.0f) {
        return;
    }
    if ((sIsElecAirborne && !IsInWater(body)) || sIsElecLarge) {
        LaunchWithTpSpeeds(body, sElecBlowYaw, false, true);
        return;
    }
    NextAction(play, body, in, false);
}

// TP's procWolfScreamWaitInit: the wolf cowers while the scream lasts.
static void StartScreamWait(void) {
    SwitchModuleProc(&kScreamProc);
    SetAnim(GetDamageAnim(DANM_STUNNED), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.loop = true;
    SetRootOverride(1.0f);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    sIsScreamRecovering = false;
    PlayVoice("WL_V_TERRORED");
}

static void UpdateScreamWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sScreamFrames > 0) {
        sScreamFrames--;
        return;
    }
    if (!sIsScreamRecovering) {
        sIsScreamRecovering = true;
        SetAnim(GetDamageAnim(DANM_FRONT_GETUP), kLarge.frontRise.speed, SCREAM_GETUP_START_FRAME, kLarge.frontRise.end,
                kLarge.frontRise.interp);
        return;
    }
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kLarge.frontRise.cancel) {
        NextAction(play, body, in, true);
    }
}

void RequestWolfMidnaRideShock(void) {
    sIsRideShockRequested = true;
}

// TP's procWolfMidnaRideShockInit is only entered from rest or a stick-released move.
static bool TryMidnaRideShock(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!sIsRideShockRequested) {
        return false;
    }
    bool isAtRest = gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_ATN_MOVE ||
                    (gWolf.proc == PROC_WOLF_MOVE && !IsInputOn(in)) || HasProcFlag(WOLF_PROC_FLAG_FREE);
    if (!isAtRest) {
        return false;
    }
    sIsRideShockRequested = false;
    SwitchModuleProc(&kMidnaShockProc);
    SetAnim(GetDamageAnim(DANM_MIDNA_SHOCK), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    PlayVoice("WL_V_MD_SHOCK");
    return true;
}

static void UpdateMidnaRideShock(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > MIDNA_SHOCK_CANCEL_FRAME) {
        NextAction(play, body, in, true);
    }
}

// TP's checkDeadAction in the air: commonFallInit(1), the wolf dies where it lands.
static void StartDeadFall(void) {
    SwitchModuleProc(&kDeadFallProc);
    f32 last = GetClip(WANM_JUMP_ATTACK)->frameCount - 1.0f;
    SetAnim(WANM_JUMP_ATTACK, 0.0f, last, last, NORMAL_INTERP);
}

static void UpdateDeadFall(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, AIR_DRAG);
}

// TP's procCoLavaReturnInit: the wolf goes under before the restart; OoT's void-out waits for the anim.
static void StartSink(void) {
    SwitchModuleProc(&kSinkProc);
    SetAnim(GetDamageAnim(DANM_SWIM_DROWN), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    sSinkState = SINK_SINKING;
    bool isLava = sSinkKind == RESTART_LAVA;
    PlayVoice(isLava ? "WL_V_FALL_MAGMA" : "WL_V_FALL_QUICKSAND");
}

static void UpdateSink(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.gravity = 0.0f;
    body->actor->velocity.y = 0.0f;
    if (!IsAnimDone()) {
        return;
    }
    sSinkState = SINK_DONE;
    // Makes func_808382DC ask VB_TRIGGER_VOIDOUT again even when a one-shot exit site was the one held back.
    if (body->player != NULL) {
        body->player->stateFlags2 |= PLAYER_STATE2_FORCED_VOID_OUT;
    }
}

// TP's procCoDead: OoT's death action runs the game over and the fairy; the wolf only plays its part.
static void StartDeath(Player* player) {
    sDeath.isStarted = true;
    sDeath.isWaking = false;
    sDeath.isInWater = (player->stateFlags1 & PLAYER_STATE1_IN_WATER) != 0;
    SetAnim(GetDamageAnim(sDeath.isInWater ? DANM_SWIM_DIE : DANM_DIE), 1.0f, 0.0f, -1.0f, DAMAGE_INTERP);
    gWolf.speedF = 0.0f;
    PlayVoice(sDeath.isInWater ? "WL_V_DIE_WATER" : "WL_V_DIE");
}

// Link's death animation is shorter than the wolf's: OoT's game over and fairy wait until the wolf is down.
static void HoldVanillaDeath(Player* player) {
    f32 heldFrame = player->skelAnime.endFrame - DEATH_HOLD_FRAMES;
    player->skelAnime.curFrame = MIN(player->skelAnime.curFrame, heldFrame);
}

static void FollowDeath(PlayState* play, WolfBody* body) {
    Player* player = body->player;
    if (!sDeath.isStarted) {
        StartDeath(player);
    }
    bool isWolfDown = IsAnimDone() || (sDeath.isInWater && gWolf.frame > SWIM_DIE_GAME_OVER_FRAME);
    if (player->av2.actionVar2 == 0 && !isWolfDown) {
        HoldVanillaDeath(player);
    }
    if (!sDeath.isInWater && !sDeath.isWaking && DidFramePass(DIE_BODY_DROP_FRAME)) {
        SpawnLandDust(play, body->actor);
    }
    if (player->av2.actionVar2 < 0 && !sDeath.isWaking) {
        sDeath.isWaking = true;
        SetAnim(GetDamageAnim(DANM_FRONT_GETUP), RETURN_WAKEUP_ANM_SPEED, WAKEUP_START_FRAME, kLarge.frontRise.end,
                kLarge.frontRise.interp);
    }
    if (sDeath.isWaking) {
        PlayVoiceAtFrame("WL_V_RESTART", WAKEUP_VOICE_FRAME);
    }
}

static WolfDamageClaim ClaimKnockback(PlayState* play, WolfBody* body) {
    switch (sHit.knockbackType) {
        case PLAYER_KNOCKBACK_SMALL:
            StartSmallDamage(body);
            break;
        case PLAYER_KNOCKBACK_LARGE_ELECTRIFIED:
            StartElecDamage(body, true);
            break;
        case PLAYER_KNOCKBACK_LARGE: {
            // An actor-thrown blow: TP's setThrowDamage keeps the thrower's speeds.
            WolfLaunch launch = { sHit.blowYaw, ToTpSpeed(sHit.knockbackSpeed), ToTpSpeed(sHit.knockbackYVelocity),
                                  true, false };
            Launch(body, &launch);
            break;
        }
        default:
            LaunchWithTpSpeeds(body, sHit.blowYaw, false, false);
            break;
    }
    return WOLF_DAMAGE_TAKES_OVER;
}

// TP's checkDamageAction, read off the action OoT's hit response just installed.
static WolfDamageClaim ClaimHitResponse(PlayState* play, WolfBody* body, bool isNewHit) {
    PlayerActionFunc action = body->player->actionFunc;

    if (action == WOLF_ACTION_FROZEN) {
        StartFreeze(play, body);
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (action == WOLF_ACTION_ELECTRIFIED) {
        StartElecDamage(body, false);
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (action == WOLF_ACTION_LARGE_DAMAGE) {
        return ClaimKnockback(play, body);
    }
    if (action == WOLF_ACTION_SMALL_DAMAGE) {
        if (sHit.hasAttacker) {
            StartSmallDamage(body);
        } else {
            StartFloorDamage(body);
        }
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (action == WOLF_ACTION_SWIM_DAMAGE) {
        PlayHeadDamage();
        return gWolf.ownsPlayer ? WOLF_DAMAGE_TAKES_OVER : WOLF_DAMAGE_NONE;
    }
    if (!isNewHit || !gWolf.ownsPlayer) {
        return WOLF_DAMAGE_NONE;
    }
    // While the wolf owns Link, OoT's hit response keeps the wolf's action: a knockback arrives only as its type.
    if (sHit.knockbackType != PLAYER_KNOCKBACK_NONE) {
        return ClaimKnockback(play, body);
    }
    if (!sHit.hasAttacker) {
        return WOLF_DAMAGE_NONE;
    }
    // OoT kept the action: Link was running, which TP answers with the head flinch only at speed.
    if (gWolf.proc == PROC_WOLF_MOVE && gWolf.speedF > RUN_FLINCH_SPEED_RATE * gWolf.maxSpeed) {
        PlayHeadDamage();
        return WOLF_DAMAGE_NONE;
    }
    StartSmallDamage(body);
    return WOLF_DAMAGE_TAKES_OVER;
}

static WolfDamageClaim PickClaim(PlayState* play, WolfBody* body, const WolfInput* in, bool isNewHit) {
    Player* player = body->player;

    if (player->stateFlags1 & PLAYER_STATE1_DEAD) {
        FollowDeath(play, body);
        return WOLF_DAMAGE_FOLLOWS_GAME;
    }
    sDeath.isStarted = false;
    if (in->blocked) {
        return WOLF_DAMAGE_NONE;
    }
    if (sSinkState == SINK_PENDING) {
        StartSink();
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (sIsWakeupPending) {
        sIsWakeupPending = false;
        StartRestartWakeup();
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (WOLF_HEALTH <= 0) {
        if (player->actionFunc != WOLF_ACTION_MIDAIR || IsModuleProc(&kDeadFallProc)) {
            return WOLF_DAMAGE_NONE;
        }
        StartDeadFall();
        return WOLF_DAMAGE_TAKES_OVER;
    }
    if (sScreamFrames > 0 && gWolf.ownsPlayer && !IsModuleProc(&kScreamProc) && IsOnGround(body)) {
        StartScreamWait();
        return WOLF_DAMAGE_TAKES_OVER;
    }
    return ClaimHitResponse(play, body, isNewHit);
}

WolfDamageClaim ClaimWolfDamage(PlayState* play, WolfBody* body, const WolfInput* in) {
    Player* player = body->player;
    bool isInvincible = player->invincibilityTimer > 0;
    bool isNewHit = isInvincible && !gWolf.wasInvincible;

    gWolf.wasInvincible = isInvincible;
    if (!sHit.isFresh) {
        sHit = (WolfHit){ 0 };
        sHit.blowYaw = player->actor.world.rot.y;
    }
    WolfDamageClaim claim = PickClaim(play, body, in, isNewHit);
    sHit.isFresh = false;
    return claim;
}

static void RecordHit(Player* player) {
    Collider* cylinder = &player->cylinder.base;
    sHit.isFresh = true;
    sHit.hasAttacker = (cylinder->acFlags & AC_HIT) && cylinder->ac != NULL;
    sHit.knockbackType = WOLF_KNOCKBACK_TYPE(player);
    sHit.knockbackSpeed = WOLF_KNOCKBACK_SPEED(player);
    sHit.knockbackYVelocity = WOLF_KNOCKBACK_Y_VELOCITY(player);
    if (sHit.knockbackType != PLAYER_KNOCKBACK_NONE) {
        sHit.blowYaw = WOLF_KNOCKBACK_YAW(player);
    } else if (sHit.hasAttacker) {
        sHit.blowYaw = Actor_WorldYawTowardActor(cylinder->ac, &player->actor);
    } else {
        sHit.blowYaw = player->actor.shape.rot.y;
    }
}

// TP's damageMagnification: the wolf takes double, except the restart damage of a void-out.
static void DoubleWolfDamage(int16_t amount) {
    if (!gIsWolf || gPlayState == NULL) {
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (WOLF_IS_RESTART_DAMAGE(player)) {
        bool isLava = sLastRestart == RESTART_LAVA;
        sLastRestart = RESTART_VOID;
        sIsWakeupPending = true;
        if (isLava && amount < 0) {
            WOLF_HEALTH = MAX(0, WOLF_HEALTH + amount);
        }
        return;
    }
    RecordHit(player);
    if (amount < 0) {
        WOLF_HEALTH = MAX(0, WOLF_HEALTH + amount);
    }
}

static WolfRestart GetRestartKind(PlayState* play, Player* player) {
    Actor* actor = &player->actor;
    bool isForced =
        (actor->bgCheckFlags & BGCHECKFLAG_CRUSHED) || (player->stateFlags2 & PLAYER_STATE2_FORCED_VOID_OUT);
    if (isForced) {
        return RESTART_VOID;
    }
    if (actor->floorPoly != NULL &&
        SurfaceType_GetFloorType(&play->colCtx, actor->floorPoly, actor->floorBgId) == FLOOR_TYPE_LAVA_VOID) {
        return RESTART_LAVA;
    }
    bool isSunk = Player_GetHeight(player) - SUNK_HEAD_MARGIN < WOLF_SINK_DEPTH(player) * actor->scale.y;
    return isSunk ? RESTART_QUICKSAND : RESTART_VOID;
}

static void PlayRestartVoice(void) {
    if (!sIsRestartVoiced) {
        sIsRestartVoiced = true;
        PlayVoice("WL_V_FALL_TO_RESTART");
    }
}

#ifdef S2H_MOD
static bool sWasVoidingOut;

// MM's void-outs ask no VB, so lava and quicksand cannot wait for TP's sink: the wolf voices the fall as it starts.
static void VoiceVoidOut(void) {
    bool isVoidingOut = gPlayState != NULL && gPlayState->transitionTrigger == TRANS_TRIGGER_START &&
                        (gSaveContext.respawnFlag == 1 || gSaveContext.respawnFlag == -1);
    if (isVoidingOut && !sWasVoidingOut && gIsWolf) {
        sLastRestart = GetRestartKind(gPlayState, GET_PLAYER(gPlayState));
        PlayRestartVoice();
    }
    sWasVoidingOut = isVoidingOut;
}
#else
// Lava and quicksand restarts wait while the wolf sinks (TP's procCoLavaReturn); others voice the fall.
static void DelayRestartForSink(bool* should, va_list args) {
    if (!*should || !gIsWolf || gPlayState == NULL) {
        return;
    }
    Player* player = va_arg(args, Player*);
    bool isSinking = sSinkState == SINK_SINKING && IsModuleProc(&kSinkProc);
    if (sSinkState == SINK_DONE || (sSinkState == SINK_SINKING && !isSinking)) {
        sLastRestart = sSinkKind;
        sSinkState = SINK_NONE;
        return;
    }
    if (sSinkState != SINK_NONE) {
        *should = false;
        return;
    }
    WolfRestart kind = GetRestartKind(gPlayState, player);
    if (kind == RESTART_VOID || !gWolf.ownsPlayer) {
        sLastRestart = kind;
        PlayRestartVoice();
        return;
    }
    sSinkKind = kind;
    sSinkState = SINK_PENDING;
    *should = false;
}

static void VoiceSurfaceVoidOut(bool* should, va_list args) {
    if (*should && gIsWolf) {
        sLastRestart = RESTART_VOID;
        PlayRestartVoice();
    }
}
#endif

// A ReDead's scream stuns the wolf in TP's cowering proc instead of OoT's actor freeze.
static void TerrifyWithScream(bool* should, va_list args) {
    if (!*should || !gIsWolf || !gWolf.ownsPlayer || gPlayState == NULL) {
        return;
    }
    EnRd* redead = va_arg(args, EnRd*);
    *should = false;
    Player_SetAutoLockOnActor(gPlayState, &redead->actor);
    Rumble_Request(redead->actor.xzDistToPlayer, 0xFF, 0x14, 0x96);
    sScreamFrames = redead->action == REDEAD_SCREAM_ACTION ? REDEAD_SCREAM_FRAMES : REDEAD_GAZE_FRAMES;
}

static void ForgetDamageScene(WOLF_SCENE_INIT_PARAMS) {
    sIsRestartVoiced = false;
    sScreamFrames = 0;
    sSinkState = SINK_NONE;
    sDeath.isStarted = false;
    sTumbleX = 0;
    sTumbleZ = 0;
}

void InitWolfDamage(void) {
    RegisterWolfPreStepHook(TryLandDamage);
    RegisterWolfActionHook(TryMidnaRideShock);
    SOH_REGISTER_HOOK(gApi, OnPlayerHealthChange, DoubleWolfDamage);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ForgetDamageScene);
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(gApi, OnGameFrameUpdate, VoiceVoidOut);
#else
    gApi->RegisterVB(VB_TRIGGER_VOIDOUT, DelayRestartForSink);
    gApi->RegisterVB(VB_SET_VOIDOUT_FROM_SURFACE, VoiceSurfaceVoidOut);
#endif
    gApi->RegisterVB(VB_REDEAD_GIBDO_FREEZE_LINK, TerrifyWithScream);
}
