// Shared state, tuning and helpers of the wolf_link mod; each module owns one part of the wolf.
#ifndef WOLF_INTERNAL_H
#define WOLF_INTERNAL_H

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "z64items.h"
#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>
#include "soh/ResourceManagerHelpers.h"
#include "extract/wolf_blob_layout.h"
#include "extract/wolf_extract.h"
#include "skinned_model.h"
#include "wolf_dome.h"
#include "wolf_effects.h"
#include "partner_control.h"
#include "wolf_audio.h"

#define WOLF_CRYSTAL_KEY "nei.shadow_crystal"

#define WOLF_FORM_KEY "nei.wolf_link"

#define WOLF_CRYSTAL_PAGE 0

#define WOLF_CRYSTAL_SLOT 20

#define WOLF_CRYSTAL_WHEEL_PRIORITY (-2)

#define WOLF_BLOB_PATH "objects/forms/wolf_link/gWolfLinkData"

#define CRYSTAL_GET_ITEM_SCALE 0.35f

#define BG_ON_GROUND 1

#define BG_TOUCHING_WALL 8

#define EMERGE_MIN_SCALE 0.25f

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__textures/icon_item_custom/gItemIconShadowCrystalTex";

static const ALIGN_ASSET(2) char sNameTex[] = "__OTR__textures/item_name_custom/gShadowCrystalNameTex";

static const ALIGN_ASSET(2) char sCrystalDL[] = "__OTR__objects/object_nei_shadow_crystal/gNeiShadowCrystalDL";

static const char* const sRequiredHooks[] = {
    "OnPlayerActionHandler", "OnActorDraw",      "OnActorResolveGrayscale", "OnActorPlaySfx",
    "OnSceneInit",           "OnPlayerUpdate",   "OnPlayerFilterInput",     "OnPlayerHealthChange",
    "OnCameraResolveView",   "OnGameFrameUpdate"
};

void Player_SetupAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 flags);

void func_80839FFC(Player* player, PlayState* play);

s32 Player_TryTakeoverInteraction(PlayState* play, Player* player);

s32 Player_UpdateUpperBody(Player* player, PlayState* play);

s32 Player_IsDrivenByGame(PlayState* play, Player* player);
void Player_Action_SlideOnSlope(Player* player, PlayState* play);
void Player_SetTurnAroundCamera(PlayState* play, s32 camItemType);

s32 func_80843E64(PlayState* play, Player* player);

typedef enum {
    WANM_WAIT,
    WANM_WALK_A,
    WANM_WALK_B,
    WANM_DASH_A,
    WANM_DASH_B,
    WANM_DASH_START,
    WANM_JUMP_ATTACK_START,
    WANM_JUMP_ATTACK,
    WANM_JUMP_ATTACK_END,
    WANM_FALL_LAND,
    WANM_ATTACK_B_LEFT,
    WANM_ATTACK_B_RIGHT,
    WANM_ATTACK_B_FRONT,
    WANM_ATTACK_B_TAIL,
    WANM_ATTACK_A_START,
    WANM_ATTACK_A,
    WANM_ATTACK_A_END,
    WANM_ATTACK_A_END_FRONT,
    WANM_ATTACK_A_END_BACK,
    WANM_CUT_TURN_LEFT,
    WANM_CUT_TURN_RIGHT,
    WANM_ATTACK_RECOIL_START,
    WANM_ATTACK_RECOIL_END,
    WANM_DMG_FRONT,
    WANM_DMG_BACK,
    WANM_SIDE_JUMP_L_START,
    WANM_SIDE_JUMP_L_END,
    WANM_SIDE_JUMP_R_START,
    WANM_SIDE_JUMP_R_END,
    WANM_BACK_JUMP_START,
    WANM_BACK_JUMP_END,
    WANM_SLIP,
    WANM_TURN,
    WANM_ATN,
    WANM_ATN_WALK_FRONT,
    WANM_ATN_WALK_BACK,
    WANM_ATN_RUN,
    WANM_CUT_TURN_CHARGE,
    WANM_COUNT,
} WolfAnim;

typedef enum {
    PROC_WOLF_WAIT,
    PROC_WOLF_MOVE,
    PROC_WOLF_ATN_MOVE,
    PROC_WOLF_SLIP,
    PROC_WOLF_SLIP_TURN,
    PROC_WOLF_SLIP_TURN_LAND,
    PROC_WOLF_AUTO_JUMP,
    PROC_WOLF_FALL,
    PROC_WOLF_LAND,
    PROC_WOLF_DASH,
    PROC_WOLF_WAIT_ATTACK,
    PROC_WOLF_JUMP_ATTACK,
    PROC_WOLF_JUMP_AT_LAND,
    PROC_WOLF_ROLL_ATTACK,
    PROC_WOLF_ATTACK_REVERSE,
    PROC_WOLF_DAMAGE,
    PROC_WOLF_SIDESTEP,
    PROC_WOLF_SIDESTEP_LAND,
    PROC_WOLF_ROLL_CHARGE,
    PROC_WOLF_ROLL_CHARGE_MOVE,
    PROC_WOLF_LOCK_ATTACK,
    PROC_WOLF_LOCK_ATTACK_TURN,
    PROC_WOLF_GAME_DRIVEN,
    PROC_WOLF_MODULE,
} WolfProc;

#define WANM_NONE (-1)
#define MAX_NAMED_ANIMS 192
#define MAX_ACTION_HOOKS 16

typedef enum {
    WOLF_PROC_FLAG_GROUNDED = 1 << 0,
    WOLF_PROC_FLAG_FREE = 1 << 1,
    WOLF_PROC_FLAG_IN_WATER = 1 << 2,
    WOLF_PROC_FLAG_KEEPS_ATTACK = 1 << 3,
} WolfProcFlag;

typedef enum {
    CRYSTAL_TRANSFORMS,
    CRYSTAL_CALLS_PARTNER,
} CrystalMode;

typedef enum {
    MIDNA_RIDES,
    MIDNA_ABSENT,
} MidnaMode;

typedef enum {
    HOP_BACK,
    HOP_LEFT,
    HOP_RIGHT,
} WolfHop;

typedef enum {
    DIR_FORWARD,
    DIR_BACKWARD,
    DIR_LEFT,
    DIR_RIGHT,
    DIR_NONE,
} WolfDir;

typedef enum {
    ATTACK_BITE_LEFT,
    ATTACK_SCRATCH,
    ATTACK_TAIL,
    ATTACK_BITE_RIGHT,
} WolfWaitAttack;

typedef enum {
    LUNGE_NORMAL,
    LUNGE_FOLLOW_UP,
    LUNGE_STRONG,
    LUNGE_STRONG_FOLLOW_UP,
} WolfLunge;

typedef struct {
    f32 end;
    f32 speed;
    f32 start;
    f32 interp;
    f32 cancel;
} TpAnm;

typedef struct {
    TpAnm anm;
    s16 stopTime;
    s16 comboMidStopTime;
    f32 speed;
    f32 speedAddForward;
    f32 judgeStart;
    f32 judgeEnd;
    f32 comboMidCancel;
    f32 comboMidStart;
    f32 radiusOffset;
    f32 radius;
    f32 height;
} TpWaitAttack;

// daAlinkHIO_wlMoveNoP_c0: the everyday walk and run.
#define NOP_TURN_MAX 9000

#define NOP_TURN_MIN 100

#define NOP_TURN_RATE 5

#define NOP_MAX_SPEED 25.0f

#define NOP_ACCELERATION 3.0f

#define NOP_DECELERATION 1.8f

#define NOP_IDLE_ANM_SPEED 1.0f

#define NOP_WALK_ANM_SPEED 0.8f

#define NOP_JOG_ANM_SPEED 2.2f

#define NOP_RUN_ANM_SPEED 1.1f

#define NOP_IDLE_TO_WALK 0.1f

#define NOP_WALK_TO_JOG 0.6f

#define NOP_WALK_RUN_INTERP 5.0f

#define NOP_REVERSE_SPEED 30.0f

#define DASH_TURN_MAX 9000

#define DASH_TURN_MIN 100

#define DASH_TURN_RATE 5

#define A_DASH_DURATION 90.0f

#define A_DASH_COOLDOWN 50.0f

#define DASH_DECELERATION 3.0f

#define DASH_IDLE_ANM_SPEED 1.6f

#define DASH_WALK_ANM_SPEED 1.1f

#define DASH_BRISK_ANM_SPEED 2.2f

#define DASH_RUN_ANM_SPEED 1.2f

#define DASH_IDLE_TO_WALK 0.1f

#define DASH_WALK_TO_BRISK 0.4f

#define DASH_STANDBY_TO_RUN 0.4f

#define DASH_RUN_TO_QUICK 0.5f

#define DASH_WALK_RUN_INTERP 5.0f

#define NORMAL_INTERP 5.0f

#define IDLE_INTERP 5.0f

#define SLIP_START_RATE 0.85f

#define SLIP_INIT_SPEED_RATE 0.9f

#define SLIP_DECELERATION 2.5f

#define DASH_REVERSE_SPEED 40.0f

#define REVERSE_END_FRAME 12.0f

#define REVERSE_LEAP_FRAME 4.5f

#define REVERSE_LAND_SPEED_RATE 0.25f

#define REVERSE_FALL_HEIGHT 100.0f

#define REVERSE_FALL_INTERP 10.0f

#define GAZE_MAX_SPEED 22.0f

#define GAZE_IDLE_ANM_SPEED 1.0f

#define A_DASH_MAX_SPEED 45.0f

#define A_DASH_QUICK_RUN_ANM_SPEED 1.3f

#define A_DASH_ACCELERATION 6.0f

#define A_DASH_INIT_SPEED 65.0f

#define A_DASH_STICK_RATE 0.75f

#define RUN_BREATH_FRAME 11.0f

// daAlinkHIO_wlAtnMove_c0: moving while Z-targeting.
#define ATN_TURN_MAX 9000

#define ATN_TURN_MIN 100

#define ATN_TURN_RATE 3

#define ATN_WALK_ANM_SPEED 0.8f

#define ATN_RUN_ANM_SPEED 1.8f

#define ATN_WALK_CHANGE_RATE 0.2f

#define ATN_RUN_CHANGE_RATE 0.6f

#define ATN_MAX_SPEED 18.0f

#define ATN_ACCELERATION 2.0f

#define ATN_DECELERATION 2.0f

#define ATN_REAR_WALK_ANM_SPEED 1.7f

#define ATN_REAR_WALK_CHANGE_RATE 0.4f

#define ATN_REAR_MAX_SPEED 12.0f

#define ATN_REAR_ACCELERATION 3.0f

#define ATN_REAR_DECELERATION 2.0f

#define ATN_TURN_TO_TARGET_RATE 2

#define ATN_TURN_TO_TARGET_MAX 0x2000

#define ATN_TURN_TO_TARGET_MIN 0x800

#define AUTO_JUMP_ANGLE 7500

#define WEAK_JUMP_ANGLE 8200

#define AUTO_JUMP_LIMIT_SPEED 10.0f

#define AUTO_JUMP_SPEED_RATE 1.1f

#define AUTO_JUMP_MAX_SPEED 38.0f

#define WEAK_JUMP_ANM_SPEED 1.2f

#define WEAK_JUMP_SPEED_RATE 1.02f

#define WEAK_JUMP_MAX_SPEED 31.0f

#define AUTO_JUMP_FACING_LIMIT 0x800

#define AUTO_WALK_HEIGHT 50.0f

#define NORMAL_FALL_INTERP 5.0f

#define AIR_ANM_TRANSITION_HEIGHT 100.0f

#define AIR_ANM_INTERP 15.0f

#define AIR_BRAKE_RATE 0.2f

#define AIR_DRAG 0.1f

#define TP_WOLF_GRAVITY (-3.6f)

#define TP_WOLF_MAX_FALL_SPEED (-100.0f)

// l_wolfBaseAnime: where TP pins the root bone while a turning animation would carry it away.
#define BASE_ROOT_X 1.0f

#define BASE_ROOT_Z (-28.497932f)

static const TpAnm kNjumpAerialAnm = { 6, 1.0f, 4, 3, 7 };

#define NJUMP_INIT_SPEED 30.0f

#define NJUMP_MAX_H 40.0f

#define NJUMP_MIN_H 10.0f

#define NJUMP_MAX_V 23.0f

#define NJUMP_MIN_V 17.0f

#define NJUMP_AERIAL_ANM_SPEED 0.8f

#define NJUMP_RADIUS_OFFSET 80.0f

#define NJUMP_RADIUS 60.0f

#define NJUMP_HEIGHT 120.0f

#define LAND_SLIDE_DECEL 2.0f

#define COMBO_DURATION 5

#define COMBO_FINISHER 4

#define JUMP_BACK_SPEED_H 10.0f

#define JUMP_BACK_SPEED_V 12.0f

#define SIDE_JUMP_H 33.0f

#define SIDE_JUMP_V 23.0f

#define BACK_JUMP_H 23.0f

#define BACK_JUMP_V 30.0f

#define ROLL_RADIUS 250.0f

#define ROLL_HEIGHT 155.0f

#define ROLL_SPEED 20.0f

#define ROLL_RADIUS_STEP 20.0f

#define ROLL_ACTIVE_START 4.0f

#define ROLL_ACTIVE_END 13.0f

// daAlinkHIO_wlAttack_c0 and its wlAtLock table: B held charges, and with Midna opens her binding dome.
#define CHARGE_READY_INTERP 5.0f

#define CHARGE_MORPH_SETTLED 0.1f

#define CHARGE_TIME 15.0f

#define CHARGE_HALF_STEP_FRAME 15.0f

#define PRONE_MOVE_RATE 8.0f

#define PRONE_MAX_ANM_SPEED 1.7f

#define PRONE_MIN_ANM_SPEED 0.7f

#define PRONE_STEP_PHASE 0.20943952f

#define LOCK_AUTO_RELEASE_TIME 120.0f

#define LOCK_START_RADIUS 100.0f

#define LOCK_MAX_RADIUS 550.0f

#define LOCK_RADIUS_ACCEL 25.0f

#define LOCK_MAX_TARGETS 10

#define LOCK_TARGET_MIN_EYE_DROP 50.0f

#define LOCK_ATTACK_SPEED 85.0f

#define LOCK_ATTACK_RADIUS_OFFSET 80.0f

#define LOCK_ATTACK_RADIUS 60.0f

#define LOCK_ATTACK_HEIGHT 120.0f

#define LOCK_GRAVITY (-8.0f)

#define LOCK_MIN_JUMP_HEIGHT 10.0f

#define LOCK_MAX_JUMP_HEIGHT 700.0f

#define LOCK_MAX_JUMP_DISTANCE 1000.0f

#define LOCK_GLIDE_SPEED 30.0f

#define STICK_RANGE 60.0f

#define INPUT_ON_VALUE 0.05f

#define FULL_STICK_VALUE 0.85f

#define ZERO_SPEED 0.001f

#define REVERSE_INPUT_ANGLE 0x7000

#define DAMAGE_INTERP 3.0f

#define LAND_SLIDE_CANCEL_SPEED 5.0f

#define LAND_SLIDE_STOP_SPEED 0.1f

#define LUNGE_TARGET_EYE 10.0f

#define BODY_HEIGHT 85.0f

#define BODY_CENTER 0.7f

#define HEAD_HEIGHT 110.0f

#define PAW_SHADOW_SCALE 0.75f

#define HIND_SHADOW_MAX_HEIGHT 20.0f

#define MIN_ATTACK_RADIUS 8.0f

#define MIN_ATTACK_HEIGHT 10.0f

#define DAMAGE_WEAK 2

#define DAMAGE_STRONG 4

#define PAW_FRONT_LEFT 0

#define PAW_FRONT_RIGHT 1

#define PAW_BACK_LEFT 2

#define PAW_BACK_RIGHT 3

#define NECK_BONE 3

#define TAIL_ROOT_BONE 37

#define DEFAULT_RENDER_SCALE 0.3f

#define SLIP_EFFECT_MIN_SPEED 2.5f

#define SLIP_EFFECT_START_FRAME 5.0f

#define SLIP_EFFECT_PAW_DROP 10.0f

#define SLIDE_EFFECT_MIN_SPEED 5.0f

#define SPIN_EFFECT_HEIGHT 80.0f

typedef enum {
    PENDING_LAND = 1 << 0,
    PENDING_SMALL_LAND_CENTER = 1 << 1,
    PENDING_SMALL_LAND_FRONT_LEFT = 1 << 2,
    PENDING_SMALL_LAND_FRONT_PAWS = 1 << 3,
    PENDING_LOCK_DASH = 1 << 4,
    PENDING_WALL_REBOUND = 1 << 5,
} PendingEffect;

typedef struct {
    f32 stickValue;
    s16 stickYaw;
    s16 moveYaw;
    bool aPress;
    bool bPress;
    bool bHeld;
    bool blocked;
} WolfInput;

// What the TP procs move: Link himself, or the partner wolf when player is NULL.
typedef struct {
    Actor* actor;
    Player* player;
    Actor* focus;
    bool isParallel;
    s16 parallelYaw;
} WolfBody;

// A proc added by a behaviour module: TP's procWolf*Init sets it up, update runs every frame it is current.
typedef struct WolfModuleProc {
    const char* name;
    void (*update)(PlayState* play, WolfBody* body, const WolfInput* in);
    u32 flags;
} WolfModuleProc;

// Returns true when it started a proc; checked in priority order before the ground moves pick one.
typedef bool (*WolfActionHook)(PlayState* play, WolfBody* body, const WolfInput* in);

typedef struct {
    s32 clipIndex[WANM_COUNT];
    WolfAnim anim;
    const WolfClip* clip;
    f32 frame;
    f32 prevFrame;
    f32 rate;
    f32 end;
    bool loop;
    WolfAnim blendAnim;
    const WolfClip* blendClip;
    f32 blendWeight;
    bool isDouble;
    f32 morphWeight;
    f32 morphStep;
    bool rootOverride;
    f32 rootX;
    f32 rootZ;

    WolfProc proc;
    const struct WolfModuleProc* moduleProc;
    s32 procTimer;
    f32 procValue;
    Vec3f procPoint;
    bool ownsPlayer;
    f32 speedF;
    f32 maxSpeed;
    s16 moveYaw;
    s16 shapeYaw;
    s16 prevShapeYaw;
    s16 prevStickYaw;
    WolfDir atnDir;
    bool isRunBlend;
    f32 dashModeTicks;
    f32 dashCooldownTicks;
    bool dashAttackQueued;
    bool isClimbRateSet;
    f32 reverseSpeed;
    bool isReverseLeaping;
    f32 reverseLeapY;
    s32 comboCount;
    s16 comboWindow;
    bool comboReserved;

    s16 stopTimer;
    f32 cancelFrame;
    f32 judgeStart;
    f32 judgeEnd;
    f32 speedAddFrame;
    f32 attackSpeed;
    f32 radiusOffset;
    WolfWaitAttack waitAttack;
    WolfLunge lunge;
    WolfHop hop;
    bool lungeHit;
    bool airborne;
    bool slide;
    bool aerialLoop;
    f32 fallStartY;
    bool wasInvincible;
    bool attackActive;
    f32 gravity;

    f32 chargeTicks;
    f32 autoReleaseTicks;
    bool hasDome;
    f32 domeRadius;
    f32 domeFrame;
    Actor* locks[LOCK_MAX_TARGETS];
    s32 lockCount;
    f32 lockFlightTicks;
    bool isLockTurnBack;
    u32 pendingEffects;
    bool isTargetLunge;
    bool wasAttackHit;
} WolfState;

#define MIDNA_JOINT 25

#define MIDNA_MORPH 5.0f

#define PARTNER_ACTOR_KEY "nei.wolf_link.partner"

#define PARTNER_SERVICE "nei.partner.register.v1"

#define PARTNER_RADIUS 20.0f

#define PLAYER_RADIUS 12.0f

#define PARTNER_FOLLOW_GAP 18.0f

#define PARTNER_RESUME_GAP 40.0f

#define PARTNER_BACK_OFF_GAP 10.0f

#define PARTNER_RUN_GAP 160.0f

#define PARTNER_DASH_GAP 320.0f

#define PARTNER_MIN_STICK 0.4f

#define PARTNER_YIELD_LOOKAHEAD 90.0f

#define PARTNER_YIELD_ANGLE 0x2000

#define PLAYER_WALKING_SPEED 1.5f

#define PARTNER_RECALL_DISTANCE 900.0f

#define PARTNER_RECALL_HEIGHT 250.0f

#define PARTNER_HUNT_RANGE 350.0f

#define PARTNER_HUNT_HEIGHT 120.0f

#define PARTNER_ATTACK_RANGE 230.0f

#define PARTNER_BITE_INTERVAL 12

#define PARTNER_SPAWN_DELAY 5

#define PARTNER_SPAWN_BEHIND 50.0f

#define PARTNER_EMERGE_STEP (1.0f / 12.0f)

#define PARTNER_SHADOW_SCALE 15.0f

#define PARTNER_WALL_HEIGHT 26.0f

#define PARTNER_CEILING_HEIGHT 50.0f

#define PARTNER_BGCHECK_FLAGS 5

typedef struct {
    Actor actor;
    bool isCommanded;
    Input command;
    s16 commandCameraYaw;
    bool isCatchingUp;
    s16 biteCooldown;
} WolfPartner;

extern const SOHModApi* gApi;
extern bool gAssetsLoaded;
extern ColliderCylinder gAttackCylinder;
extern bool gAttackReady;
extern f32 gEmerge;
extern bool gIsPartnerCalled;
extern bool gIsWolf;
extern WolfPartner* gPartner;
extern s16 gPartnerSpawnDelay;
extern WolfState gWolf;
extern SkinnedModel gWolfModel;

f32 RenderScale(void);
f32 TpTicks(void);
f32 TpLength(f32 tp);
f32 TpSpeed(f32 tp);
f32 TpAccel(f32 tp);
f32 ToTpSpeed(f32 speed);
s16 TpFrames(f32 tp);
bool LoadAssets(void);
void SampleAnimatedJoint(void* context, u32 bone, WolfJointPose* out);
void SetActorModelMatrix(Actor* actor);
void DrawWolfMesh(PlayState* play, Actor* actor);
void DrawDome(PlayState* play, Actor* actor);
bool GetJointWorldPos(Actor* actor, s32 joint, Vec3f* out);
bool GetPawWorldPos(Actor* actor, s32 paw, Vec3f* out);
void DrawWolfShadow(Actor* actor, Lights* lights, PlayState* play);
// The sounds that follow are heard from this actor's position until another is set; NULL hears them from the camera.
void SetVoiceEmitter(Actor* actor);
void PlayVoice(const char* name);
// Pitch and volume scale TP's own values for the sound, as a clip's embedded sounds and Z2's auxiliary moves do.
void PlayVoiceTuned(const char* name, f32 pitch, f32 volume);
void PlayVoiceLevel(const char* name);
// Pitch and volume scale TP's own values for the sound; a level keeps the last ones asked for this frame.
void PlayVoiceLevelTuned(const char* name, f32 pitch, f32 volume);
void UpdateVoiceLevels(void);
void MixWolfVoice(int16_t* samples, uint32_t frameCount);
const WolfClip* GetClip(WolfAnim anim);
void SetAnim(WolfAnim anim, f32 tpRate, f32 startFrame, f32 endFrame, f32 morph);
void SetAnimTp(WolfAnim anim, const TpAnm* params);
void SetDoubleAnim(f32 weight, f32 rateA, f32 rateB, WolfAnim animA, WolfAnim animB, f32 morph);
void SetRootOverride(f32 side);
bool IsAnimDone(void);
bool DidFramePass(f32 frame);
bool DidBlendFramePass(f32 blendFrame);
void AdvanceAnim(void);
bool IsOnGround(WolfBody* body);
bool IsDashMode(void);
bool IsInputOn(const WolfInput* in);
bool IsStopped(void);
s32 AngleDistance(s16 a, s16 b);
void ChaseF(f32* value, f32 target, f32 tpStep);
void AddCalcAngle(s16* angle, s16 target, s16 scale, s16 maxStep, s16 minStep);
WolfDir GetCutDirection(const WolfInput* in);
void FaceYaw(s16 yaw);
void FaceLockOn(WolfBody* body);
void TurnShapeToLockOn(WolfBody* body);
bool IsFreeProc(WolfProc proc);
void SwitchProc(WolfProc proc);
void SetAttackCollider(PlayState* play, WolfBody* body, f32 tpRadius, f32 tpHeight, f32 tpOffset, bool strong);
void SubmitAttackCollider(PlayState* play, WolfBody* body);
bool DidAttackHit(void);
bool DidAttackBounce(void);
void ResetCombo(void);
void UpdateAtnDirection(WolfBody* body, const WolfInput* in);
void UpdateSpeedAndAngleAtn(WolfBody* body, const WolfInput* in);
void SetBlendMoveAnim(WolfBody* body, f32 morph);
void StartLungeLand(PlayState* play, WolfBody* body, bool slide, bool back);
void StartSpin(PlayState* play, WolfBody* body, bool right);
void StartAttackReverse(WolfBody* body);
void StartSideStep(WolfBody* body, WolfHop hop);
void StartDamage(WolfBody* body);
bool NextAction(PlayState* play, WolfBody* body, const WolfInput* in, bool requireInput);
void UpdateWaitAttack(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateLunge(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateLungeLand(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateSpin(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateAttackReverse(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateSideStep(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateSideStepLand(PlayState* play, WolfBody* body, const WolfInput* in);
bool IsMidnaRiding(void);
void AddCalcF(f32* value, f32 target, f32 scale, f32 maxStep, f32 minStep);
bool IsLiveActor(PlayState* play, Actor* wanted);
void StartRollCharge(WolfBody* body);
void UpdateRollCharge(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateRollChargeMove(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateLockAttack(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateLockAttackTurn(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateMidna(void);
void DrawMidna(PlayState* play, Actor* wolf);
bool TryAttack(PlayState* play, WolfBody* body, const WolfInput* in);
void UpdateTimers(void);
void PlaceFeet(Actor* actor);
void StartFromCurrentPace(WolfBody* body);
void StepWolf(PlayState* play, WolfBody* body, const WolfInput* in);
void ApplyActorMotion(Actor* actor);
void SpawnWolfEffects(PlayState* play, Actor* actor);
void FinishWolfFrame(PlayState* play, WolfBody* body, const WolfInput* in);
void ResetWolfState(void);
CrystalMode GetCrystalMode(void);
void UpdatePartnerPresence(void);
void RegisterPartnerActor(void);
void TogglePartner(void);

void SwitchModuleProc(const WolfModuleProc* proc);
bool IsModuleProc(const WolfModuleProc* proc);
bool HasProcFlag(u32 flag);
WolfAnim FindWolfAnim(const char* name);
void RegisterWolfActionHook(WolfActionHook hook);
void RegisterWolfPreStepHook(WolfActionHook hook);
void InitWolfModules(void);
typedef void (*WolfFrameHook)(PlayState* play, WolfBody* body);
void RegisterWolfFrameHook(WolfFrameHook hook);
// Runs on each joint's local pose after the animation is sampled: look-at, tail physics, leg IK.
void AdjustWolfJoint(u32 bone, WolfJointPose* pose);
void InitWolfSwim(void);
bool IsWolfSwimming(void);
bool CanWolfSwim(void);
// The drawn body's bob while treading water (TP's field_0x2b98); collision stays on the surface.
f32 GetWolfSwimSway(void);
void LimitWolfWaterPlunge(Player* player);
void InitWolfLedge(void);
void InitWolfCarry(void);
void InitWolfInteract(void);
void InitWolfPosture(void);
void InitWolfHowl(void);
void SingWolfHowlNote(uint8_t note, float bend);
void InitWolfDamage(void);
void InitWolfBody(void);

#endif
