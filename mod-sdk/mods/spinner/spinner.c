#include <math.h>
#include <string.h>

#include "z64items.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "overlays/actors/ovl_En_Ishi/z_en_ishi.h"

#define SPINNER_KEY "nei.spinner"
#define SPINNER_BUTTON_COUNT 8
#define SPINNER_CHARGE_MAX 60
#define SPINNER_SPEED_MIN 12.0f
#define SPINNER_SPEED_MAX 25.0f
#define SPINNER_SPEED_HOMING 30.0f
#define SPINNER_HOVER_HEIGHT 17.0f
#define SPINNER_RIDE_FRAMES 120
#define SPINNER_RIDE_FRAMES_MIN 25
#define SPINNER_ATTACK_FRAMES 20
#define SPINNER_RECOIL_FRAMES 15
#define SPINNER_HOMING_WINDUP_FRAMES 10
#define SPINNER_HOMING_AIM_FRAMES 5
#define SPINNER_HOMING_FLIGHT_FRAMES 30
#define SPINNER_HOMING_BACK_PITCH (-0x2800)
#define SPINNER_HOMING_FORWARD_PITCH 0x2400
#define SPINNER_HOMING_FLIGHT_PITCH 0x1000
#define SPINNER_ATTACK_RADIUS 30
#define SPINNER_COLLIDER_HEIGHT 16
#define SPINNER_ATTACK_DAMAGE 2
#define SPINNER_HOMING_DAMAGE 4
#define SPINNER_ROCK_REACH 40.0f
#define SPINNER_INVERT_CVAR "gMods.Spinner.InvertSteering"
#define SPINNER_METER_CVAR "gMods.Spinner.ChargeMeter"
#define SPINNER_BAR_WIDTH 32
#define SPINNER_BAR_HEIGHT 3
#define SPINNER_BAR_BELOW_FEET 6
#define SPINNER_MODEL_SCALE 0.2f
#define SPINNER_TIP_DEPTH (138.0f * SPINNER_MODEL_SCALE)
#define SPINNER_GIVE_SCALE 0.3f
#define SPINNER_PLAYER_GRAVITY -1.2f

typedef enum {
    SPINNER_STOWED,
    SPINNER_IN_HAND,
    SPINNER_CHARGING,
    SPINNER_RIDING,
    SPINNER_ATTACKING,
    SPINNER_HOMING_WINDUP,
    SPINNER_HOMING_AIM,
    SPINNER_HOMING_LAUNCH,
    SPINNER_RECOIL,
} SpinnerPhase;

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__textures/icon_item_custom/gItemIconSpinnerTex";
static const ALIGN_ASSET(2) char sNameTex[] = "__OTR__textures/item_name_custom/gSpinnerNameTex";
static const ALIGN_ASSET(2) char sSpinnerDL[] = "__OTR__objects/object_nei_spinner_tp/spinner_dl";
static const ALIGN_ASSET(2) char sSpinPose[] = "__OTR__objects/gameplay_keep/gPlayerAnim_link_fighter_Lpower_kiru_wait";

static const u16 sItemButtons[SPINNER_BUTTON_COUNT] = { BTN_B,   BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT,
                                                        BTN_DUP, BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT };

static ColliderCylinderInit sAttackColliderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK2,
      { DMG_HAMMER_SWING | DMG_SLASH_MASTER, 0x00, SPINNER_ATTACK_DAMAGE },
      { 0, 0, 0 },
      TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_NONE,
      OCELEM_NONE },
    { SPINNER_ATTACK_RADIUS, SPINNER_COLLIDER_HEIGHT, 0, { 0, 0, 0 } },
};

static const char* const sRequiredHooks[] = {
    "OnGameFrameUpdate",   "OnPlayerUpdate", "OnActorDrawEnd",
    "OnPlayerFilterInput", "OnSceneInit",    "OnPlayerResolveItemActionInit", "OnInterfaceDrawEnd"
};
static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const SOHModApi* sApi;

#define REMOTE_VISUAL_INTERVAL 5u

typedef struct {
    int16_t scene;
    uint8_t active;
    uint8_t adult;
    uint8_t flags[8];
    float values[12];
} RemoteVisualState;

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual);
static void InitRemoteVisuals(void);

static ColliderCylinder sAttackCollider;
static bool sIsColliderReady;
static bool sIsMountPending;
static u8 sPhase;
static s16 sCharge;
static s16 sTimer;
static s16 sRideFrames = SPINNER_RIDE_FRAMES;
static s16 sAngle;
static f32 sSpeed;
static Actor* sTarget;
static u8 sTargetCategory;
static s16 sHomingPitch;
static Vec3f sHomingOffset;

void Player_PlayVoiceSfx(Player* player, u16 sfxId);
int Player_IsZTargeting(Player* player);
s32 Player_UpperAction_ChangeHeldItem(Player* player, PlayState* play);
void Player_ZeroSpeedXZ(Player* player);
void Player_AnimPlayLoop(PlayState* play, Player* player, LinkAnimationHeader* anim);
LinkAnimationHeader* Player_GetIdleAnim(Player* player);

static void PlaySfxAt(u16 sfxId, Vec3f* pos) {
    Audio_PlaySfxGeneral(sfxId, pos, 4, &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
}

static void SpawnFloorShockwave(Actor* actor, PlayState* play) {
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Vec3f pos = { actor->world.pos.x, actor->floorHeight + 2.0f, actor->world.pos.z };

    EffectSsBlast_SpawnWhiteCustomScale(play, &pos, &zero, &zero, 60, 150, 8);
}

static bool IsRiding(void) {
    return sPhase >= SPINNER_CHARGING;
}

static u16 FindEquippedButtonMask(void) {
    for (u8 button = 0; button < SPINNER_BUTTON_COUNT; button++) {
        const char* equipped = sApi->GetEquippedCustomItem(button);
        if (equipped != NULL && strcmp(equipped, SPINNER_KEY) == 0) {
            return sItemButtons[button];
        }
    }
    return 0;
}

static bool IsButtonHeld(PlayState* play) {
    return (play->state.input[0].cur.button & FindEquippedButtonMask()) != 0;
}

static void SilenceSpinner(void) {
    Audio_StopSfxById(NA_SE_EV_ROCK_SLIDE);
    Audio_StopSfxById(NA_SE_IT_SHIELD_BOUND);
    Audio_StopSfxById(NA_SE_IT_SWORD_SWING);
    Audio_StopSfxById(NA_SE_IT_HAMMER_SWING);
}

static void HoldRidingFlags(Player* player) {
    player->stateFlags1 |= PLAYER_STATE1_CHARGING_SPIN_ATTACK;
    player->stateFlags2 |= PLAYER_STATE2_DISABLE_ROTATION_Z_TARGET;
}

static void RestoreIdleAnimation(Player* player, PlayState* play) {
    player->skelAnime.playSpeed = 1.0f;
    Player_AnimPlayLoop(play, player, Player_GetIdleAnim(player));
}

static void ClearHomingPose(Player* player) {
    if (sHomingPitch == 0) {
        return;
    }
    player->actor.world.pos.x -= sHomingOffset.x;
    player->actor.world.pos.y -= sHomingOffset.y;
    player->actor.world.pos.z -= sHomingOffset.z;
    player->actor.shape.rot.x = 0;
    sHomingPitch = 0;
}

static void PoseOverSpinnerTip(Player* player, s16 pitch) {
    // The mesh's tip is 138 model units below Link's feet.
    f32 lean = SPINNER_TIP_DEPTH * Math_SinS(pitch);
    sHomingOffset.x = lean * Math_SinS(sAngle);
    sHomingOffset.y = SPINNER_TIP_DEPTH * (Math_CosS(pitch) - 1.0f);
    sHomingOffset.z = lean * Math_CosS(sAngle);
    player->actor.world.pos.x += sHomingOffset.x;
    player->actor.world.pos.y += sHomingOffset.y;
    player->actor.world.pos.z += sHomingOffset.z;
    player->yaw = player->actor.world.rot.y = player->actor.shape.rot.y = sAngle;
    player->actor.shape.rot.x = sHomingPitch = pitch;
}

static void Dismount(Player* player, PlayState* play) {
    ClearHomingPose(player);
    RestoreIdleAnimation(player, play);
    sPhase = SPINNER_IN_HAND;
    sTarget = NULL;
    sAttackCollider.base.atFlags &= ~(AT_ON | AT_HIT);
    player->actor.gravity = SPINNER_PLAYER_GRAVITY;
    player->actor.shape.rot.x = 0;
    player->actor.shape.rot.z = 0;
    player->stateFlags1 &= ~PLAYER_STATE1_CHARGING_SPIN_ATTACK;
    player->stateFlags2 &= ~PLAYER_STATE2_DISABLE_ROTATION_Z_TARGET;
    SilenceSpinner();
    PlaySfxAt(NA_SE_PL_LAND, &player->actor.world.pos);
}

// Riding hovers off the floor, so the ground check only guards mounting: without this the engine would
// reject the second press and the spin attack would never fire.
static bool CanUseSpinner(Player* player, PlayState* play) {
    if (IsRiding()) {
        return true;
    }
    return (player->actor.bgCheckFlags & 1) && player->meleeWeaponState == 0 &&
           !(player->stateFlags1 & (PLAYER_STATE1_IN_WATER | PLAYER_STATE1_FIRST_PERSON));
}

static void Mount(Player* player, PlayState* play) {
    if (IsRiding() || !CanUseSpinner(player, play)) {
        return;
    }
    Collider_SetCylinder(play, &sAttackCollider, &player->actor, &sAttackColliderInit);
    sAttackCollider.base.atFlags &= ~AT_ON;
    sPhase = SPINNER_CHARGING;
    sCharge = 0;
    player->actor.velocity.y = 8.0f;
    PlaySfxAt(NA_SE_IT_SWORD_SWING, &player->actor.world.pos);
}

static void PlaySpinPose(Player* player, PlayState* play, f32 speed) {
    LinkAnimationHeader* pose = (LinkAnimationHeader*)sSpinPose;

    if (player->skelAnime.animation != pose) {
        LinkAnimation_Change(play, &player->skelAnime, pose, speed, 0.0f, Animation_GetLastFrame(pose), ANIMMODE_LOOP,
                             -4.0f);
    }
    player->skelAnime.playSpeed = speed;
}

static void HoverAboveFloor(Player* player, f32 lift) {
    Math_StepToF(&player->actor.world.pos.y, player->actor.floorHeight + SPINNER_HOVER_HEIGHT + lift, 4.0f);
    player->actor.velocity.y = 0.0f;
    player->actor.gravity = 0.0f;
}

static void MoveAlong(Player* player, s16 angle, f32 speed) {
    player->actor.world.pos.x += Math_SinS(angle) * speed;
    player->actor.world.pos.z += Math_CosS(angle) * speed;
}

static void BounceOffWalls(Player* player) {
    if (player->actor.bgCheckFlags & 8) {
        sAngle += 0x8000;
        PlaySfxAt(NA_SE_IT_SHIELD_BOUND, &player->actor.world.pos);
    }
}

// Pushing right turns left unless the steering is set back to normal.
static void SteerWithStick(PlayState* play, f32 deadZone, f32 rate) {
    f32 stickX = play->state.input[0].rel.stick_x;
    f32 direction = CVarGetInteger(SPINNER_INVERT_CVAR, 1) ? 1.0f : -1.0f;

    if (fabsf(stickX) > deadZone) {
        sAngle += (s16)(stickX * rate * direction);
    }
}

static void LeaveSpinnerAt(Player* player, PlayState* play, Actor* cucco) {
    s16 awayYaw = Math_Vec3f_Yaw(&cucco->world.pos, &player->actor.world.pos);

    Dismount(player, play);
    MoveAlong(player, awayYaw, 50.0f);
    player->actor.velocity.y = 8.0f;
    Audio_PlayActorSound2(&player->actor, NA_SE_PL_DAMAGE);
    Audio_PlayActorSound2(cucco, NA_SE_EV_CHICKEN_CRY_M);
}

static bool IsWithinXZ(Actor* actor, Player* player, f32 radius) {
    f32 dx = actor->world.pos.x - player->actor.world.pos.x;
    f32 dz = actor->world.pos.z - player->actor.world.pos.z;

    return SQ(dx) + SQ(dz) < SQ(radius);
}

static bool KnockedOffByCucco(Player* player, PlayState* play) {
    static const u8 sCuccoCategories[] = { ACTORCAT_PROP, ACTORCAT_ENEMY };

    for (u32 i = 0; i < ARRAY_COUNT(sCuccoCategories); i++) {
        for (Actor* actor = play->actorCtx.actorLists[sCuccoCategories[i]].head; actor != NULL; actor = actor->next) {
            if (actor->update != NULL && (actor->id == ACTOR_EN_NIW || actor->id == ACTOR_EN_ATTACK_NIW) &&
                IsWithinXZ(actor, player, SPINNER_ATTACK_RADIUS + 30.0f)) {
                LeaveSpinnerAt(player, play, actor);
                return true;
            }
        }
    }
    return false;
}

#ifdef _WIN32
// Compare the engine's function address, not this DLL's import trampoline.
__declspec(dllimport) void EnIshi_Wait(EnIshi* rock, PlayState* play);
#else
void EnIshi_Wait(EnIshi* rock, PlayState* play);
#endif
void EnIshi_DropCollectible(EnIshi* rock, PlayState* play);
void EnIshi_SpawnFragmentsLarge(EnIshi* rock, PlayState* play);
void EnIshi_SpawnDustLarge(EnIshi* rock, PlayState* play);

static void ShatterLargeSilverRocks(Player* player, PlayState* play) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head; actor != NULL;) {
        Actor* next = actor->next;
        if (actor->update != NULL && actor->id == ACTOR_EN_ISHI && (actor->params & 1) == ROCK_LARGE &&
            actor->parent == NULL) {
            EnIshi* rock = (EnIshi*)actor;
            f32 bottom = actor->world.pos.y + rock->collider.dim.yShift;
            f32 attackBottom = sAttackCollider.dim.pos.y;
            if (rock->actionFunc == EnIshi_Wait &&
                IsWithinXZ(actor, player, sAttackCollider.dim.radius + rock->collider.dim.radius) &&
                attackBottom + sAttackCollider.dim.height >= bottom &&
                attackBottom <= bottom + rock->collider.dim.height) {
                EnIshi_DropCollectible(rock, play);
                Flags_SetSwitch(play, ((actor->params >> 0xA) & 0x3C) | ((actor->params >> 6) & 3));
                EnIshi_SpawnFragmentsLarge(rock, play);
                EnIshi_SpawnDustLarge(rock, play);
                SoundSource_PlaySfxAtFixedWorldPos(play, &actor->world.pos, 40, NA_SE_EV_WALL_BROKEN);
                Actor_Kill(actor);
            }
        }
        actor = next;
    }
}

static void ShatterRollingBoulders(Player* player, PlayState* play) {
    Actor* next;

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head; actor != NULL; actor = next) {
        next = actor->next;
        if (actor->update == NULL || actor->id != ACTOR_EN_GOROIWA ||
            !IsWithinXZ(actor, player, SPINNER_ATTACK_RADIUS + SPINNER_ROCK_REACH)) {
            continue;
        }
        func_80033480(play, &actor->world.pos, 140.0f, 6, 180, 90, 1);
        func_80033480(play, &actor->world.pos, 140.0f, 12, 80, 90, 1);
        SoundSource_PlaySfxAtFixedWorldPos(play, &actor->world.pos, 40, NA_SE_EV_WALL_BROKEN);
        Actor_Kill(actor);
    }
}

static bool StrikeAround(Player* player, PlayState* play, Vec3f* center, u8 damage) {
    sAttackCollider.dim.pos.x = (s16)center->x;
    sAttackCollider.dim.pos.y = (s16)(center->y - 25.0f + SPINNER_HOVER_HEIGHT);
    sAttackCollider.dim.pos.z = (s16)center->z;
    sAttackCollider.info.toucher.damage = damage;
    sAttackCollider.base.atFlags |= AT_ON | AT_TYPE_PLAYER;
    if (sAttackCollider.base.atFlags & AT_HIT) {
        sAttackCollider.base.atFlags &= ~AT_HIT;
        PlaySfxAt(NA_SE_IT_HAMMER_HIT, &player->actor.world.pos);
    }
    CollisionCheck_SetAT(play, &play->colChkCtx, &sAttackCollider.base);
    ShatterLargeSilverRocks(player, play);
    ShatterRollingBoulders(player, play);
    return KnockedOffByCucco(player, play);
}

static void Launch(Player* player) {
    f32 charge = (f32)sCharge / SPINNER_CHARGE_MAX;

    sRideFrames = (s16)(SPINNER_RIDE_FRAMES_MIN + (SPINNER_RIDE_FRAMES - SPINNER_RIDE_FRAMES_MIN) * charge);
    sSpeed = SPINNER_SPEED_MIN + (SPINNER_SPEED_MAX - SPINNER_SPEED_MIN) * charge;
    player->actor.velocity.y = 6.0f;
    Actor* focus = player->focusActor;
    if (Player_IsZTargeting(player) && focus != NULL && focus->update != NULL && (focus->flags & ACTOR_FLAG_HOSTILE)) {
        sTarget = focus;
        sTargetCategory = focus->category;
        sAngle = Math_Vec3f_Yaw(&player->actor.world.pos, &sTarget->world.pos);
        sTimer = 0;
        sPhase = SPINNER_HOMING_WINDUP;
        PlaySfxAt(NA_SE_IT_SWORD_PUTAWAY, &player->actor.world.pos);
        return;
    }
    sAngle = player->actor.shape.rot.y;
    sTimer = sRideFrames;
    sPhase = SPINNER_RIDING;
    PlaySfxAt(NA_SE_IT_HAMMER_SWING, &player->actor.world.pos);
}

static void UpdateCharging(Player* player, PlayState* play) {
    if (IsButtonHeld(play)) {
        sCharge = MIN(sCharge + 1, SPINNER_CHARGE_MAX);
    }
    HoverAboveFloor(player, 0.0f);
    PlaySpinPose(player, play, 1.0f);
    if ((play->gameplayFrames % 20) == 0) {
        PlaySfxAt(NA_SE_IT_SHIELD_BOUND, &player->actor.world.pos);
    }
    if (!IsButtonHeld(play)) {
        Launch(player);
    }
}

static void StartAttack(Player* player, PlayState* play) {
    sPhase = SPINNER_ATTACKING;
    sTimer = SPINNER_ATTACK_FRAMES;
    Player_PlayVoiceSfx(player, NA_SE_VO_LI_MAGIC_ATTACK);
    PlaySfxAt(NA_SE_IT_HAMMER_SWING, &player->actor.world.pos);
    SpawnFloorShockwave(&player->actor, play);
}

static void UpdateRiding(Player* player, PlayState* play) {
    PlaySpinPose(player, play, 1.0f);
    SteerWithStick(play, 10.0f, 6.0f);
    BounceOffWalls(player);
    MoveAlong(player, sAngle, sSpeed);
    player->yaw = player->actor.world.rot.y = player->actor.shape.rot.y = sAngle;
    HoverAboveFloor(player, 0.0f);
    if ((play->gameplayFrames % 20) == 0) {
        PlaySfxAt(NA_SE_EV_ROCK_SLIDE, &player->actor.world.pos);
    }
    if (--sTimer <= 0) {
        Dismount(player, play);
    }
}

static void UpdateAttacking(Player* player, PlayState* play) {
    if (--sTimer <= 0) {
        sAttackCollider.base.atFlags &= ~AT_ON;
        sTimer = sRideFrames;
        sPhase = SPINNER_RIDING;
        return;
    }
    PlaySpinPose(player, play, 3.0f);
    SteerWithStick(play, 15.0f, 3.0f);
    BounceOffWalls(player);
    MoveAlong(player, sAngle, sSpeed * 1.3f);
    player->yaw = player->actor.world.rot.y = player->actor.shape.rot.y = sAngle;
    HoverAboveFloor(player, 10.0f);
    if ((play->gameplayFrames % 8) == 0) {
        PlaySfxAt(NA_SE_IT_SWORD_SWING, &player->actor.world.pos);
    }
    StrikeAround(player, play, &player->actor.world.pos, SPINNER_ATTACK_DAMAGE);
}

static bool TrackTarget(Player* player, PlayState* play) {
    for (Actor* actor = play->actorCtx.actorLists[sTargetCategory].head; actor != NULL; actor = actor->next) {
        if (actor == sTarget && actor->update != NULL) {
            sAngle = Math_Vec3f_Yaw(&player->actor.world.pos, &actor->world.pos);
            return true;
        }
    }
    return false;
}

static void StartRecoil(void) {
    sTarget = NULL;
    sTimer = SPINNER_RECOIL_FRAMES;
    sPhase = SPINNER_RECOIL;
}

static void UpdateHomingWindup(Player* player, PlayState* play) {
    if (!TrackTarget(player, play)) {
        StartRecoil();
        return;
    }
    f32 weight = Math_SinS((s16)(++sTimer * 0x4000 / SPINNER_HOMING_WINDUP_FRAMES));
    HoverAboveFloor(player, (SPINNER_TIP_DEPTH - SPINNER_HOVER_HEIGHT + 2.0f) * weight);
    PlaySpinPose(player, play, 1.0f);
    PoseOverSpinnerTip(player, (s16)(SPINNER_HOMING_BACK_PITCH * weight));
    if ((play->gameplayFrames % 8) == 0) {
        PlaySfxAt(NA_SE_IT_SHIELD_BOUND, &player->actor.world.pos);
    }
    if (sTimer >= SPINNER_HOMING_WINDUP_FRAMES) {
        sTimer = 0;
        sPhase = SPINNER_HOMING_AIM;
        PlaySfxAt(NA_SE_IT_SWORD_SWING_HARD, &player->actor.world.pos);
    }
}

static void UpdateHomingAim(Player* player, PlayState* play) {
    if (!TrackTarget(player, play)) {
        StartRecoil();
        return;
    }
    f32 weight = Math_SinS((s16)(++sTimer * 0x4000 / SPINNER_HOMING_AIM_FRAMES));
    HoverAboveFloor(player, SPINNER_TIP_DEPTH - SPINNER_HOVER_HEIGHT + 2.0f);
    PlaySpinPose(player, play, 2.0f);
    PoseOverSpinnerTip(player, (s16)(SPINNER_HOMING_BACK_PITCH +
                                   (SPINNER_HOMING_FORWARD_PITCH - SPINNER_HOMING_BACK_PITCH) * weight));
    if (sTimer >= SPINNER_HOMING_AIM_FRAMES) {
        sTimer = 0;
        sSpeed = SPINNER_SPEED_HOMING;
        sPhase = SPINNER_HOMING_LAUNCH;
        PlaySfxAt(NA_SE_IT_HAMMER_SWING, &player->actor.world.pos);
    }
}

static void UpdateHomingLaunch(Player* player, PlayState* play) {
    if (!TrackTarget(player, play) || ++sTimer > SPINNER_HOMING_FLIGHT_FRAMES) {
        StartRecoil();
        return;
    }
    Vec3f tip = player->actor.world.pos;
    tip.y -= SPINNER_TIP_DEPTH;
    Vec3f goal = sTarget->world.pos;
    goal.y += 8.0f;
    f32 distance = Math_Vec3f_DistXYZ(&tip, &goal);
    f32 step = distance > sSpeed ? sSpeed / distance : 1.0f;
    Vec3f next = { tip.x + (goal.x - tip.x) * step, tip.y + (goal.y - tip.y) * step,
                   tip.z + (goal.z - tip.z) * step };
    CollisionPoly* poly = NULL;
    s32 bgId;
    Vec3f hit;
    if (BgCheck_EntityLineTest1(&play->colCtx, &tip, &next, &hit, &poly, true, true, true, true, &bgId)) {
        StartRecoil();
        return;
    }
    player->actor.world.pos = next;
    player->actor.world.pos.y += SPINNER_TIP_DEPTH;
    player->actor.velocity.y = 0.0f;
    player->actor.gravity = 0.0f;
    PlaySpinPose(player, play, 3.0f);
    f32 lean = MIN(sTimer / 8.0f, 1.0f);
    PoseOverSpinnerTip(player, (s16)(SPINNER_HOMING_FORWARD_PITCH +
                                   (SPINNER_HOMING_FLIGHT_PITCH - SPINNER_HOMING_FORWARD_PITCH) * lean));
    if (StrikeAround(player, play, &next, SPINNER_HOMING_DAMAGE)) {
        return;
    }
    if (distance <= sSpeed) {
        SpawnFloorShockwave(sTarget, play);
        PlaySfxAt(NA_SE_IT_HAMMER_HIT, &sTarget->world.pos);
        StartRecoil();
        return;
    }
    if ((play->gameplayFrames % 6) == 0) {
        PlaySfxAt(NA_SE_EV_ROCK_SLIDE, &player->actor.world.pos);
    }
}

static void UpdateRecoil(Player* player, PlayState* play) {
    if (--sTimer <= 0) {
        Dismount(player, play);
        return;
    }
    sAttackCollider.base.atFlags &= ~AT_ON;
    PlaySpinPose(player, play, 0.5f);
    sSpeed *= 0.9f;
    MoveAlong(player, sAngle + 0x8000, sSpeed * 0.3f);
    HoverAboveFloor(player, 0.0f);
}

static bool IsRideInterrupted(Player* player) {
    return player->invincibilityTimer < 0 || (player->stateFlags1 & PLAYER_STATE1_IN_WATER) ||
           player->meleeWeaponState != 0;
}

static bool WasDismountPressed(PlayState* play) {
    return (play->state.input[0].press.button & (BTN_A | BTN_B)) != 0;
}

static int32_t UpdateSpinnerInHand(Player* player, PlayState* play) {
    if (!IsRiding()) {
        return 0;
    }
    ClearHomingPose(player);
    if (IsRideInterrupted(player) || WasDismountPressed(play)) {
        Dismount(player, play);
        return 1;
    }
    HoldRidingFlags(player);
    Player_ZeroSpeedXZ(player);
    switch (sPhase) {
        case SPINNER_CHARGING:
            UpdateCharging(player, play);
            break;
        case SPINNER_RIDING:
            UpdateRiding(player, play);
            break;
        case SPINNER_ATTACKING:
            UpdateAttacking(player, play);
            break;
        case SPINNER_HOMING_WINDUP:
            UpdateHomingWindup(player, play);
            break;
        case SPINNER_HOMING_AIM:
            UpdateHomingAim(player, play);
            break;
        case SPINNER_HOMING_LAUNCH:
            UpdateHomingLaunch(player, play);
            break;
        case SPINNER_RECOIL:
            UpdateRecoil(player, play);
            break;
        default:
            Dismount(player, play);
            break;
    }
    return 1;
}

static void TakeOutSpinner(PlayState* play, Player* player) {
    if (!sIsColliderReady) {
        Collider_InitCylinder(play, &sAttackCollider);
        sIsColliderReady = true;
    }
    sPhase = SPINNER_IN_HAND;
    sIsMountPending = true;
}

static void RideOrAttack(Player* player, PlayState* play) {
    if (sPhase == SPINNER_IN_HAND) {
        Mount(player, play);
        return;
    }
    if (sPhase == SPINNER_RIDING) {
        StartAttack(player, play);
    }
}

static void PutSpinnerAway(Player* player, PlayState* play) {
    if (IsRiding()) {
        Dismount(player, play);
    }
    sIsMountPending = false;
    sPhase = SPINNER_STOWED;
}

static bool IsChangingHeldItem(Player* player) {
    return (player->stateFlags1 & PLAYER_STATE1_START_CHANGING_HELD_ITEM) ||
           player->upperActionFunc == Player_UpperAction_ChangeHeldItem;
}

static void MountWhenReady(void) {
    PlayState* play = gPlayState;
    Player* player = gPlayState == NULL ? NULL : GET_PLAYER(gPlayState);

    if (play == NULL || player == NULL || !sIsMountPending || IsChangingHeldItem(player)) {
        return;
    }
    sIsMountPending = false;
    if (player->heldItemAction == PLAYER_IA_CUSTOM && sPhase == SPINNER_IN_HAND) {
        Mount(player, play);
    }
}

static void KeepRideButtons(Player* player, Input* input) {
    if (!IsRiding()) {
        return;
    }
    input->cur.button &= ~(BTN_A | BTN_B | BTN_R);
    input->press.button &= ~(BTN_A | BTN_B | BTN_R);
}

static void ForgetScene(int16_t sceneNum) {
    sIsMountPending = false;
    sTarget = NULL;
    sHomingPitch = 0;
    sPhase = SPINNER_STOWED;
}

static void DrawSpinner(Actor* actor, PlayState* play) {
    Player* player = (Player*)actor;

    RemoteVisualState visual;
    bool local = player == GET_PLAYER(play);
    bool riding = local ? IsRiding() : ReadRemoteVisual(player, &visual);
    if (!riding || (player->stateFlags2 & PLAYER_STATE2_DISABLE_DRAW)) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_Translate(player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z, MTXMODE_NEW);
    s16 pitch = local ? sHomingPitch : (s16)visual.values[0];
    s16 yaw = local ? sAngle : (s16)visual.values[1];
    if (pitch != 0) {
        Matrix_RotateY(BINANG_TO_RAD(yaw), MTXMODE_APPLY);
        Matrix_RotateX(BINANG_TO_RAD(pitch), MTXMODE_APPLY);
    }
    Matrix_RotateY(BINANG_TO_RAD((s16)(play->gameplayFrames * 0x800 - (pitch != 0 ? yaw : 0))), MTXMODE_APPLY);
    Matrix_Scale(SPINNER_MODEL_SCALE, SPINNER_MODEL_SCALE, SPINNER_MODEL_SCALE, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sSpinnerDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawGetItem(PlayState* play, GetItemEntry* getItemEntry) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_Scale(SPINNER_GIVE_SCALE, SPINNER_GIVE_SCALE, SPINNER_GIVE_SCALE, MTXMODE_APPLY);
    Matrix_RotateY((s16)(play->gameplayFrames * 2) * 0.01f, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sSpinnerDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static const SOHCustomItemRandomizer sRandomizerItem = {
    sizeof(SOHCustomItemRandomizer), 0, SOH_CUSTOM_ITEM_TYPE_ITEM, 0, 1, SPINNER_KEY, SPINNER_KEY, "",
};

static bool sRemoteVisualReady;
static bool sRemoteVisualSent;
static uint32_t sRemoteVisualFrame;
static RemoteVisualState sLastRemoteVisual;

static void ReceiveRemoteVisual(const SOHNetMessage* message) {
    (void)message;
}

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual) {
    if (!sRemoteVisualReady || gPlayState == NULL || player == GET_PLAYER(gPlayState)) {
        return false;
    }
    uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);
    if (peerId == 0 ||
        sApi->GetNetPeerState(peerId, "nei.spinner.visual", visual, sizeof(*visual)) != sizeof(*visual)) {
        return false;
    }
    if (visual->active != 1 || visual->adult > 1 || visual->scene != gPlayState->sceneNum ||
        visual->values[0] < -32768.0f || visual->values[0] > 32767.0f ||
        visual->values[1] < -32768.0f || visual->values[1] > 32767.0f ||
        (player->stateFlags2 & PLAYER_STATE2_DISABLE_DRAW)) {
        return false;
    }
    for (uint32_t i = 0; i < ARRAY_COUNT(visual->values); i++) {
        if (!isfinite(visual->values[i]) || fabsf(visual->values[i]) > 10000000.0f) {
            return false;
        }
    }
    return true;
}

static void PublishRemoteVisual(void) {
    if (!sRemoteVisualReady) {
        return;
    }
    RemoteVisualState visual = { 0 };
    PlayState* play = gPlayState;
    visual.scene = -1;
    if (play != NULL) {
        Player* player = GET_PLAYER(play);
        visual.scene = play->sceneNum;
        visual.adult = LINK_IS_ADULT;
        visual.active = (IsRiding());
        if (visual.active && sHomingPitch != 0) {
            visual.values[0] = sHomingPitch;
            visual.values[1] = sAngle;
        }
        if (sRemoteVisualSent && (uint32_t)(play->gameplayFrames - sRemoteVisualFrame) < REMOTE_VISUAL_INTERVAL) {
            return;
        }
    }
    if (!sRemoteVisualSent || memcmp(&visual, &sLastRemoteVisual, sizeof(visual)) != 0) {
        if (sApi->SetNetPeerState("nei.spinner.visual", &visual, sizeof(visual))) {
            sLastRemoteVisual = visual;
            sRemoteVisualSent = true;
            sRemoteVisualFrame = play != NULL ? play->gameplayFrames : 0;
        }
    }
}

static void DrawRemotePlayer(Actor* actor, PlayState* play) {
    if (actor->id == ACTOR_PLAYER || !sRemoteVisualReady || sApi->GetNetPeerIdForActor(actor) == 0) {
        return;
    }
    DrawSpinner(actor, play);
}

static void InitRemoteVisuals(void) {
    if (!SOH_MOD_API_HAS(sApi, RegisterNetChannel) || !SOH_MOD_API_HAS(sApi, SetNetPeerState) ||
        !SOH_MOD_API_HAS(sApi, GetNetPeerState) || !SOH_MOD_API_HAS(sApi, GetNetPeerIdForActor)) {
        return;
    }
    sRemoteVisualReady = sApi->RegisterNetChannel("nei.spinner.visual", 1, ReceiveRemoteVisual);
    if (sRemoteVisualReady) {
        SOH_REGISTER_HOOK(sApi, OnGameFrameUpdate, PublishRemoteVisual);
        SOH_REGISTER_HOOK(sApi, OnActorDrawEnd, DrawRemotePlayer);
    }
}

SOH_MOD_EXPORT void ModSetApi(const SOHModApi* api) {
    sApi = api;
}

// Wound up while the button is held, then the ride's remaining spin, which a spin attack tops back up.
static f32 GetSpinEnergy(void) {
    switch (sPhase) {
        case SPINNER_CHARGING:
            return (f32)sCharge / SPINNER_CHARGE_MAX;
        case SPINNER_RIDING:
            return (f32)sTimer / SPINNER_RIDE_FRAMES;
        case SPINNER_ATTACKING:
            return 1.0f;
        default:
            return -1.0f;
    }
}

static void DrawSpinEnergy(PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 energy = GetSpinEnergy();
    Vec3f projected;
    f32 inverseW;

    if (energy < 0.0f || !CVarGetInteger(SPINNER_METER_CVAR, 1)) {
        return;
    }
    Actor_ProjectPos(play, &player->actor.world.pos, &projected, &inverseW);
    if (projected.z <= 0.0f) {
        return;
    }
    s32 centerX = (s32)(SCREEN_WIDTH / 2 + (SCREEN_WIDTH / 2) * projected.x * inverseW);
    s32 top = (s32)(SCREEN_HEIGHT / 2 - (SCREEN_HEIGHT / 2) * projected.y * inverseW) + SPINNER_BAR_BELOW_FEET;
    s32 left = centerX - SPINNER_BAR_WIDTH / 2;
    s32 fillWidth = (s32)(CLAMP(energy, 0.0f, 1.0f) * SPINNER_BAR_WIDTH);
    u8 pulse = (u8)(200 + 55 * Math_SinS(play->gameplayFrames * 3000));
    bool isFull = sPhase == SPINNER_CHARGING && sCharge >= SPINNER_CHARGE_MAX;

    if (left < 0 || left + SPINNER_BAR_WIDTH >= SCREEN_WIDTH || top < 0 || top + SPINNER_BAR_HEIGHT >= SCREEN_HEIGHT) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 20, 20, 30, 200);
    gDPFillRectangle(OVERLAY_DISP++, left - 1, top - 1, left + SPINNER_BAR_WIDTH + 1, top + SPINNER_BAR_HEIGHT + 1);
    gDPPipeSync(OVERLAY_DISP++);
    if (isFull) {
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, pulse, pulse, 255, 255);
    } else {
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 60, 140, 255, 255);
    }
    if (fillWidth > 0) {
        gDPFillRectangle(OVERLAY_DISP++, left, top, left + fillWidth, top + SPINNER_BAR_HEIGHT);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static void RegisterOption(const char* label, const char* cvar, const char* tooltip) {
    SOHModMenuWidget widget = { 0 };

    widget.structSize = sizeof(widget);
    widget.section = "Mods";
    widget.sidebar = "Spinner";
    widget.type = SOH_MOD_MENU_CHECKBOX;
    widget.label = label;
    widget.cvar = cvar;
    widget.defaultInt = 1;
    widget.tooltip = tooltip;
    sApi->RegisterMenuWidget(&widget);
}

SOH_MOD_EXPORT const SOHModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

SOH_MOD_EXPORT void ModInit(void) {
    InitRemoteVisuals();
    if (!SOH_MOD_API_HAS(sApi, RegisterCustomItem)) {
        return;
    }

    SOHCustomItemDefinition spinner = Z64Items_Define(SPINNER_KEY, sIconTex, sNameTex);

    Z64Items_SetButtons(&spinner, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    Z64Items_SetPlacement(&spinner, 0, 1, 0);
    Z64Items_SetTextbox(&spinner, "You got the %rSpinner%w! An&ancient spinning top that rides&"
                                  "on its own grinding force.^Hold %y\xA1%w to wind it up, then let&"
                                  "go to ride. Press %y\xA1%w again to&%rspin attack%w.^"
                                  "Let go while %y\xA4%w-targeting and it&homes in on your foe.");
    Z64Items_SetPauseText(&spinner, "%rSpinner&%wHold %y\xA1%w to charge, release to ride.&Press %y\xA1%w to spin "
                                    "attack.");
    Z64Items_SetCanUse(&spinner, CanUseSpinner);
    Z64Items_SetAction(&spinner, TakeOutSpinner, UpdateSpinnerInHand);
    Z64Items_SetHeldCallbacks(&spinner, RideOrAttack, PutSpinnerAway, NULL);
    spinner.modelGroup = PLAYER_MODELGROUP_DEFAULT;
    spinner.getItemEntry.drawFunc = DrawGetItem;

    Z64Items_SetLogic(&spinner, &sRandomizerItem);
    if (!Z64Items_Register(sApi, &spinner)) {
        return;
    }
    SOH_REGISTER_HOOK(sApi, OnPlayerUpdate, MountWhenReady);
    SOH_REGISTER_HOOK(sApi, OnPlayerFilterInput, KeepRideButtons);
    SOH_REGISTER_HOOK(sApi, OnSceneInit, ForgetScene);
    SOH_REGISTER_HOOK_FOR_ID(sApi, OnActorDrawEnd, ACTOR_PLAYER, DrawSpinner);
    SOH_REGISTER_HOOK(sApi, OnInterfaceDrawEnd, DrawSpinEnergy);
    RegisterOption("Inverted Steering", SPINNER_INVERT_CVAR,
                   "Pushing the stick right turns the Spinner left. Turn it off to steer the way you push.");
    RegisterOption("Charge Meter", SPINNER_METER_CVAR, "A bar under Link: it fills while you wind the Spinner up and drains as the ride runs out.");
}
