#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>

#include "port.h"
#include "../bk/bk.h"
#include "pose.h"
#include "fx.h"
#include "../decomp/include/abilities.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/bs/state.h"
#include "../decomp/include/ba/anim.h"
#include "../decomp/include/ba/key.h"
#include "../decomp/include/ba/yaw.h"
#include "../decomp/include/core2/1E78170.h"
#include "../decomp/include/core2/1EA0690.h"

#if defined(_MSC_VER)

#endif

#define ABILITY_COUNT (ABILITY_32_BREEGULL_BASH + 1)
#define VI_FRAMES_PER_SECOND 60.0f
#define MAX_VI_FRAMES_PER_STEP 15

void func_80098C48(PlayerState* self);
void func_800991B0(PlayerState* self);
void func_80098E64(PlayerState* self);
void func_800D8FA0(s32 viFrames);
void player_setCoords(PlayerState* self, f32* position);
void func_8009C0BC(PlayerState* self, f32* position);
void player_getCoords(PlayerState* self, f32* position);
TransformationId player_getTransformation(PlayerState* self);
s32 player_getCurrentHealth(PlayerState* self);
s32 player_getMaxHealth(PlayerState* self);
s32 player_isGrounded(PlayerState* self);
void bs_setState(PlayerState* self, BanjoStateId state);
BanjoStateId bs_getCurrentState(PlayerState* self);
BanjoStateId bs_getPreviousState(PlayerState* self);

static BtBanjo* controllerOwners[LIBBT_MAX_CONTROLLERS];

static bool ClaimControllerIndex(BtBanjo* banjo)
{
    for (u8 index = 0; index < LIBBT_MAX_CONTROLLERS; index++) {
        if (controllerOwners[index] == NULL) {
            controllerOwners[index] = banjo;
            banjo->controllerIndex = index;
            return true;
        }
    }
    return false;
}

BtBanjo* FindBanjo(const PlayerState* player)
{
    for (u8 index = 0; index < LIBBT_MAX_CONTROLLERS; index++) {
        if (controllerOwners[index] != NULL && controllerOwners[index]->player == player) {
            return controllerOwners[index];
        }
    }
    return NULL;
}

float GetPlayerBodyScale(const PlayerState* player)
{
    const BtBanjo* banjo = FindBanjo(player);
    return banjo != NULL && banjo->bodyScale > 0.0f ? banjo->bodyScale : 1.0f;
}

void bt_banjo_set_body_scale(BtBanjo* banjo, float scale)
{
    banjo->bodyScale = scale > 0.0f ? scale : 1.0f;
}

static s32 ConvertToViFrames(float deltaSeconds)
{
    s32 viFrames = (s32)lroundf(deltaSeconds * VI_FRAMES_PER_SECOND);
    if (viFrames < 1) {
        return 1;
    }
    return viFrames > MAX_VI_FRAMES_PER_STEP ? MAX_VI_FRAMES_PER_STEP : viFrames;
}

void bt_set_ability(BtAbility ability, bool isLearned)
{
    if (ability < 0 || ability >= ABILITY_COUNT) {
        LogMessage(BT_LOG_WARNING, "bt_set_ability: unknown ability %d", ability);
        return;
    }
    InitializeEngine();
    ability_setValue((AbilityId)ability, isLearned ? 1 : 0);
}

bool bt_has_ability(BtAbility ability)
{
    if (ability < 0 || ability >= ABILITY_COUNT) {
        return false;
    }
    InitializeEngine();
    return ability_getValue((AbilityId)ability) != 0;
}

void bt_set_all_abilities(bool isLearned)
{
    for (BtAbility ability = 0; ability < ABILITY_COUNT; ability++) {
        bt_set_ability(ability, isLearned);
    }
}

void func_800F44DC(PlayerState* self, s32 isInPlay);

static void InitializePlayer(PlayerState* player, u8 controllerIndex, const float position[3], float facingYaw)
{
    SetActivePlayer(player, 0.0f);
    SetActiveCharacter(player);
    func_8009E9D8(TRANSFORM_1_BK);
    player_setCoords(player, (f32*)position);
    func_80098C48(player);
    bakey_setControllerIndex(player, controllerIndex);
    player_setCoords(player, (f32*)position);
    yaw_setIdeal(player, facingYaw);
    yaw_set(player, facingYaw);
    bs_setState(player, BS_STATE_1_IDLE);
    func_800F44DC(player, TRUE);
}

BtBanjo* CreateBanjo(const float position[3], float facingYaw)
{
    BtBanjo* banjo = calloc(1, sizeof(BtBanjo));
    if (banjo == NULL) {
        return NULL;
    }
    if (!ClaimControllerIndex(banjo)) {
        LogMessage(BT_LOG_ERROR, "bt_banjo_create: all %d controller slots are in use", LIBBT_MAX_CONTROLLERS);
        free(banjo);
        return NULL;
    }
    banjo->player = AllocatePlayerState();
    if (banjo->player == NULL || !RegisterCharacter(banjo->player)) {
        LogMessage(BT_LOG_ERROR, "bt_banjo_create: no free player slot");
        controllerOwners[banjo->controllerIndex] = NULL;
        FreePlayerState(banjo->player);
        free(banjo);
        return NULL;
    }
    InitializePlayer(banjo->player, banjo->controllerIndex, position, facingYaw);
    return banjo;
}

/*
 * The game's teardown (func_80098E64) leaves the player's moves for the next map to restore: talon trot and the
 * shoes worn. A host creates each player fresh, and the half-restored shoe slot would refuse every shoe box.
 */
static void ForgetPreviousPlayer(void)
{
    func_8009EAD0(0);
    func_8009EAF4(0);
    func_8009E9A8();
    ResetAirMeter();
}

BtBanjo* bt_banjo_create(const float position[3], float facingYaw)
{
    InitializeEngine();
    ForgetPreviousPlayer();
    return CreateBanjo(position, facingYaw);
}

void bt_banjo_destroy(BtBanjo* banjo)
{
    if (banjo == NULL) {
        return;
    }
    ReleaseSplitHalf(banjo);
    LeaveBkForm(banjo);
    if (GetActivePlayer() == banjo->player) {
        SetActivePlayer(NULL, 0.0f);
    }
    SetActiveCharacter(banjo->player);
    ForgetPlayerHits(banjo->player);
    func_80098E64(banjo->player);
    controllerOwners[banjo->controllerIndex] = NULL;
    UnregisterCharacter(banjo->player);
    FreePlayerState(banjo->player);
    free(banjo->poseOverride);
    free(banjo);
}

/* The game's warp setter: the previous position moves too, so the next step does not sweep from the old place. */
void bt_banjo_set_position(BtBanjo* banjo, const float position[3])
{
    func_8009C0BC(banjo->player, (f32*)position);
    if (IsInBkForm(banjo)) {
        SetBkFormPosition(banjo, position);
    }
}

void bt_banjo_set_facing(BtBanjo* banjo, float facingYaw)
{
    yaw_setIdeal(banjo->player, facingYaw);
    yaw_set(banjo->player, facingYaw);
    if (IsInBkForm(banjo)) {
        SetBkFormFacing(banjo, facingYaw);
    }
}

/* The sound channels, music and effects belong to the controlled player's frame, whatever engine moved it. */
static void UpdateSharedServices(const PlayerState* player, float deltaSeconds)
{
    if (!IsControlledCharacter(player)) {
        return;
    }
    UpdateSoundChannels(deltaSeconds);
    UpdateMusic(deltaSeconds);
    UpdateEffects(deltaSeconds);
}

void bt_banjo_step(BtBanjo* banjo, const BtInput* input, float deltaSeconds, BtPlayerState* outState)
{
    DestroyRetiredPartner(banjo);
    banjo->hasPoseOverride = false;
    banjo->isPoseKazooieSet = false;
    PlayerState* player = banjo->player;
    SetActivePlayer(player, input->cameraYaw);
    SetActiveCharacter(player);
    SetControllerInput(banjo->controllerIndex, input);
    if (IsInBkForm(banjo)) {
        StepBkForm(banjo, input, deltaSeconds);
        UpdateIcyWater(banjo, deltaSeconds);
        UpdateSharedServices(player, deltaSeconds);
        UpdatePlayerCamera(player);
        if (outState != NULL) {
            bt_banjo_get_state(banjo, outState);
        }
        return;
    }
    ForbidCharacterSwap(banjo);
    func_800D8FA0(ConvertToViFrames(deltaSeconds));
    TouchClamberPaths(player);
    BeginPlayerHits(player, deltaSeconds);
    func_800991B0(player);
    FinishBkTransformation(banjo);
    UpdateSharedServices(player, deltaSeconds);
    if (IsControlledCharacter(player) && !IsInBkForm(banjo)) {
        UpdateAirMeter();
    }
    UpdateIcyWater(banjo, deltaSeconds);
    RunQueuedSpawns();
    UpdatePlayerCamera(player);
    ApplyStandingSurfaceFlags(player);
    EvaluatePlayerPose(player);
    if (outState != NULL) {
        bt_banjo_get_state(banjo, outState);
    }
}

bool bt_banjo_get_pose(const BtBanjo* banjo, BtPose* outPose)
{
    if (IsInBkForm(banjo)) {
        return GetBkFormPose(banjo, outPose);
    }
    return GetPlayerPose(banjo->player, outPose);
}

void bt_banjo_get_state(const BtBanjo* banjo, BtPlayerState* outState)
{
    if (IsInBkForm(banjo)) {
        GetBkFormState(banjo, outState);
        return;
    }
    PlayerState* player = banjo->player;
    player_getCoords(player, outState->position);
    for (int axis = 0; axis < 3; axis++) {
        outState->velocity[axis] = player->unkC8->unk10[axis];
    }
    outState->facingYaw = yaw_get(player);
    outState->stateId = bs_getCurrentState(player);
    outState->previousStateId = bs_getPreviousState(player);
    outState->health = player_getCurrentHealth(player);
    outState->maxHealth = player_getMaxHealth(player);
    outState->transformation = player_getTransformation(player);
    outState->animationId = anctrl_getIndex(baanim_getAnimCtrlPtr(player));
    outState->animationProgress = baanim_getTimer(player);
    outState->isGrounded = player_isGrounded(player) != 0;
}
