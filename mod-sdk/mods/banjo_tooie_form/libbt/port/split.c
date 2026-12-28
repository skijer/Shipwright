#include "generated/entrypoints.h"
#undef _bababykaz_entrypoint_4
#define bababykaz_entrypoint_4 bababykaz_entrypoint_4_shared
#undef _bababykaz_entrypoint_12
#define bababykaz_entrypoint_12 bababykaz_entrypoint_12_shared
#undef _baduo_entrypoint_6
#define baduo_entrypoint_6 baduo_entrypoint_6_shared
#undef _baduo_entrypoint_13
#define baduo_entrypoint_13 baduo_entrypoint_13_shared
#undef _baduo_entrypoint_15
#define baduo_entrypoint_15 baduo_entrypoint_15_shared

#include <math.h>
#include <string.h>

#include "port.h"
#include "../bk/bk.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/ba/duo.h"
#include "../decomp/include/ba/flag.h"
#include "../decomp/include/ba/packctrl.h"
#include "../decomp/include/ba/shoes.h"
#include "../decomp/include/ba/yaw.h"
#include "../decomp/include/core2/1E77A20.h"
#include "../decomp/include/ba/bykaz.h"
#include "../decomp/include/ba/data.h"
#include "../decomp/include/bs/state.h"
#include "../decomp/include/core2/1E6B900.h"
#include "../decomp/include/core2/1E78170.h"
#include "../decomp/include/core2/1E7BFA0.h"
#include "../decomp/include/core2/1ECB0F0.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/abilities.h"

/*
 * Split-up, rejoin and the touch pickups, as the game's pads, swap clouds and shoe boxes drive them.
 * The split-up character is a host instance of its own, created when the game asks for it.
 */
#define BS_STATE_B8_SPLIT_UP_ON_PAD 0xB8
#define BS_STATE_69_REJOIN_FROM_BEHIND 0x69
#define BS_STATE_6A_REJOIN_FROM_FRONT 0x6A
#define PROP_156_KAZOOIE_SPLIT_UP_PAD 0x156
#define SHOE_SLOT_CLOSED 1

static Actor kazooieSplitUpPad;

static bool IsSplitHalf(const BtBanjo* banjo, TransformationId transformation)
{
    return player_getTransformation(banjo->player) == transformation;
}

void ReleaseSplitHalf(BtBanjo* banjo)
{
    if (banjo->partner != NULL) {
        banjo->partner->partner = NULL;
        banjo->partner = NULL;
        return;
    }
    if (IsSplitHalf(banjo, TRANSFORM_A_BANJO) || IsSplitHalf(banjo, TRANSFORM_B_KAZOOIE)) {
        func_800F911C(SPLIT_STATE_NOTSPLIT);
    }
}

/* The bssplitup state walks Kazooie to her pad, which the game finds among its props. */
Actor* _subaddiefind_entrypoint_5(s32 propId, Actor** found, s32 maxCount, f32 position[3], f32 radius, f32 (*distance)(f32[3], f32[3]))
{
    if (propId != PROP_156_KAZOOIE_SPLIT_UP_PAD) {
        *found = NULL;
        return NULL;
    }
    *found = &kazooieSplitUpPad;
    return &kazooieSplitUpPad;
}

/* The game's character_createNew: a second player where the source stands, facing its way. */
s32 character_createNew(s32 sourceIndex)
{
    PlayerState* source = character_getPlayerStateBounded(sourceIndex);
    BtBanjo* owner = FindBanjo(source);
    PlayerState* steppedPlayer = GetActivePlayer();
    float cameraYaw = GetCameraYaw();
    float position[3];
    player_getCoords(source, position);
    BtBanjo* spawned = CreateBanjo(position, yaw_getIdeal(source));
    SetActivePlayer(steppedPlayer, cameraYaw);
    SetActiveCharacter(steppedPlayer);
    if (spawned == NULL) {
        return sourceIndex;
    }
    if (owner != NULL) {
        owner->partner = spawned;
        spawned->partner = owner;
    }
    return spawned->player->unk184;
}

bool bt_banjo_split(BtBanjo* banjo, const float kazooiePosition[3])
{
    if (banjo->partner != NULL || bs_getSplitStatus() != SPLIT_STATE_NOTSPLIT || !IsSplitHalf(banjo, TRANSFORM_1_BK)) {
        return false;
    }
    memcpy(kazooieSplitUpPad.position, kazooiePosition, sizeof(kazooieSplitUpPad.position));
    SetActivePlayer(banjo->player, GetCameraYaw());
    SetActiveCharacter(banjo->player);
    bs_setState(banjo->player, BS_STATE_B8_SPLIT_UP_ON_PAD);
    return true;
}

/* The split-up leaves the halves free to swap (baduo mode 2); the game lets them only on their pads. */
void ForbidCharacterSwap(BtBanjo* banjo)
{
    bool isSplitHalf = IsSplitHalf(banjo, TRANSFORM_A_BANJO) || IsSplitHalf(banjo, TRANSFORM_B_KAZOOIE);
    if (isSplitHalf && !banjo->isOnSplitPad) {
        _baduo_entrypoint_11(banjo->player, 0);
    }
}

BtBanjo* bt_banjo_get_partner(const BtBanjo* banjo)
{
    return banjo->partner;
}

bool bt_is_split_up(void)
{
    return bs_getSplitStatus() != SPLIT_STATE_NOTSPLIT;
}

/* baduo's rejoin (entrypoint 13, case 4) without the swap-cloud cutscene that gates it in the game. */
BtBanjo* bt_banjo_rejoin(BtBanjo* banjo)
{
    BtBanjo* partner = banjo->partner;
    if (partner == NULL) {
        return NULL;
    }
    BtBanjo* banjoHalf = IsSplitHalf(banjo, TRANSFORM_A_BANJO) ? banjo : partner;
    BtBanjo* kazooieHalf = banjoHalf == banjo ? partner : banjo;
    PlayerState* player = banjoHalf->player;
    float banjoPosition[3];
    float kazooiePosition[3];
    player_getCoords(player, banjoPosition);
    player_getCoords(kazooieHalf->player, kazooiePosition);
    bt_banjo_destroy(kazooieHalf);

    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    _bapackctrl_entrypoint_5(player, 1);
    func_800F911C(SPLIT_STATE_NOTSPLIT);
    player_setTransformation(player, TRANSFORM_1_BK);
    func_800A38F0(player, 1, 1);
    _baduo_entrypoint_7(player, 1);
    bool isKazooieBehind = fabsf(func_800F1F0C(banjoPosition, kazooiePosition, yaw_get(player))) > 90.0f;
    bs_setState(player, isKazooieBehind ? BS_STATE_69_REJOIN_FROM_BEHIND : BS_STATE_6A_REJOIN_FROM_FRONT);
    return banjoHalf;
}

/* Split-up pads (overlays/ch/podiumbankaz): the pair or Banjo on Banjo's pad, Kazooie on hers. */
#define MESSAGE_ON_BANJO_PAD 0x3A
#define MESSAGE_ON_KAZOOIE_PAD 0x3B
#define MESSAGE_OFF_PADS 0x4

bool bt_banjo_touch_split_pad(BtBanjo* banjo, const float padPosition[3], float padYaw)
{
    PlayerState* player = banjo->player;
    if (!ability_getValue(ABILITY_1C_SPLIT_UP)) {
        return false;
    }
    banjo->isOnSplitPad = true;
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    func_8009AD44(player, (f32*)padPosition);
    if (IsSplitHalf(banjo, TRANSFORM_B_KAZOOIE)) {
        return func_8009E7C8(player, MESSAGE_ON_KAZOOIE_PAD) == 2;
    }
    func_8009ACF4(player, padYaw);
    return func_8009E7C8(player, MESSAGE_ON_BANJO_PAD) == 2;
}

void bt_banjo_leave_split_pad(BtBanjo* banjo)
{
    banjo->isOnSplitPad = false;
    SetActivePlayer(banjo->player, GetCameraYaw());
    SetActiveCharacter(banjo->player);
    func_8009E7C8(banjo->player, MESSAGE_OFF_PADS);
}

bool bt_banjo_is_controlled(const BtBanjo* banjo)
{
    return IsControlledCharacter(banjo->player);
}

/*
 * core2/1ECE0B0: A on a pad while split up. The game fades out, moves the controller to the other
 * half and fades back in over a few frames (game modes 2, 3, 1); libbt does it at once.
 */
void func_800F9A6C(void)
{
    s32 swapperIndex = (s32)character_getActiveIndex();
    BtBanjo* swapper = FindBanjo(character_getPlayerState(swapperIndex));
    if (swapper == NULL || swapper->partner == NULL) {
        LogMessage(BT_LOG_WARNING, "swap requested without a split-up partner");
        return;
    }
    s32 partnerIndex = swapper->partner->player->unk184;
    func_800F82D4(swapperIndex, 2);
    func_800F8268(swapperIndex, 0, 1);
    func_800F8128(partnerIndex);
    func_800F82D4(partnerIndex, 0);
    func_800F8268(partnerIndex, 1, 1);
}

BtCharacter bt_banjo_get_character(const BtBanjo* banjo)
{
    if (IsInBkForm(banjo)) {
        return BT_CHARACTER_TRANSFORMED;
    }
    switch (player_getTransformation(banjo->player)) {
        case TRANSFORM_1_BK:
            return BT_CHARACTER_BANJO_KAZOOIE;
        case TRANSFORM_A_BANJO:
            return BT_CHARACTER_BANJO;
        case TRANSFORM_B_KAZOOIE:
            return BT_CHARACTER_KAZOOIE;
        default:
            return BT_CHARACTER_TRANSFORMED;
    }
}

/* Solo Kazooie wears shoes; the game opens her shoe slot when she enters a level split up. */
static void OpenShoeSlot(BtBanjo* banjo)
{
    if (IsSplitHalf(banjo, TRANSFORM_B_KAZOOIE) && _bashoes_entrypoint_1(banjo->player) == SHOE_SLOT_CLOSED) {
        _bashoes_entrypoint_6(banjo->player, SHOETYPE_NO_SHOES);
    }
}

/* bapackctrl's modes: Kazooie rides in the backpack, or the backpack is shut on Banjo alone (bssplitup). */
#define PACK_MODE_KAZOOIE_INSIDE 1
#define PACK_MODE_BANJO_ALONE 3
/* baduo's modes: one of the pair, or a half that entered the map split up (baduo_entrypoint_6). */
#define DUO_MODE_PAIR 1
#define DUO_MODE_SPLIT_HALF 3

static bool FindCharacterTransformation(BtCharacter character, TransformationId* outTransformation)
{
    switch (character) {
        case BT_CHARACTER_BANJO_KAZOOIE:
            *outTransformation = TRANSFORM_1_BK;
            return true;
        case BT_CHARACTER_BANJO:
            *outTransformation = TRANSFORM_A_BANJO;
            return true;
        case BT_CHARACTER_KAZOOIE:
            *outTransformation = TRANSFORM_B_KAZOOIE;
            return true;
        default:
            return false;
    }
}

/*
 * A half entering a map split up (baduo_entrypoint_6, the bssplitup exits) or the rejoined pair (baduo_entrypoint_13
 * case 4), without the other half or the split-up and rejoin cutscenes.
 */
bool bt_banjo_set_character(BtBanjo* banjo, BtCharacter character)
{
    TransformationId transformation;
    if (!FindCharacterTransformation(character, &transformation) || banjo->partner != NULL) {
        LogMessage(BT_LOG_WARNING, "bt_banjo_set_character: character %d is not available", character);
        return false;
    }
    PlayerState* player = banjo->player;
    bool isPair = transformation == TRANSFORM_1_BK;
    bool isBanjoAlone = transformation == TRANSFORM_A_BANJO;
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    func_800F911C(isPair ? SPLIT_STATE_NOTSPLIT : SPLIT_STATE_SPLIT);
    func_8009E9D8(transformation);
    player_setTransformation(player, transformation);
    func_80092778(player);
    _bapackctrl_entrypoint_5(player, isBanjoAlone ? PACK_MODE_BANJO_ALONE : PACK_MODE_KAZOOIE_INSIDE);
    _baduo_entrypoint_7(player, isPair ? DUO_MODE_PAIR : DUO_MODE_SPLIT_HALF);
    OpenShoeSlot(banjo);
    bs_setState(player, (BanjoStateId)_badata_entrypoint_34(player));
    return true;
}

/* The game's footwear box (overlays/ch/footwear): the ability it needs and the message it sends. */
typedef struct FootwearBox {
    s32 ability;
    s32 message;
} FootwearBox;

static const FootwearBox footwearBoxes[] = {
    [BT_PICKUP_WADING_BOOTS] = { ABILITY_0E_BK_WADING_BOOTS, 0x1B },
    [BT_PICKUP_TURBO_TRAINERS] = { ABILITY_11_BK_SPEED_SHOES, 0x1A },
    [BT_PICKUP_SPRINGY_STEP_SHOES] = { ABILITY_26_SPRINGY_STEP_SHOES, 0x2B },
    [BT_PICKUP_CLAW_CLAMBER_BOOTS] = { ABILITY_25_CLAW_CLAMBER_BOOTS, 0x29 },
};

/* Who may wear footwear: the pair, and either half after a split-up (func_8080050C_chfootwear). */
#define FOOTWEAR_TRANSFORM_MASK 0x501

bool bt_banjo_touch_pickup(BtBanjo* banjo, BtPickup pickup, float durationSeconds)
{
    if ((u32)pickup >= sizeof(footwearBoxes) / sizeof(footwearBoxes[0])) {
        LogMessage(BT_LOG_WARNING, "bt_banjo_touch_pickup: unknown pickup %d", pickup);
        return false;
    }
    PlayerState* player = banjo->player;
    const FootwearBox* box = &footwearBoxes[pickup];
    if (IsInBkForm(banjo)) {
        return pickup == BT_PICKUP_TURBO_TRAINERS && ability_getValue(box->ability)
            && TouchBkFormTurboTrainers(banjo, durationSeconds);
    }
    if (!ability_getValue(box->ability) || !character_includedInTransformMask(player->unk184, FOOTWEAR_TRANSFORM_MASK)) {
        return false;
    }
    if (pickup != BT_PICKUP_WADING_BOOTS) {
        OpenShoeSlot(banjo);
    }
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    return func_800F7C0C(player->unk184, box->message, durationSeconds) == 2;
}

/*
 * Clockwork Kazooie (baduo_entrypoint_15) is a partner instance like a split-up half. The game fades out
 * before it removes her (core2/1ECE0B0 game modes 0xC and 0xA); libbt hands the controller back at once and
 * leaves the instance for the owner's next step to destroy, so the host's handle stays valid this frame.
 */
static s32 FindClockworkOwner(s32 clockworkIndex)
{
    PlayerState* clockwork = character_getPlayerState(clockworkIndex);
    s32 ownerIndex = clockwork != NULL ? bababykaz_entrypoint_4(clockwork) : -1;
    return character_existsAtIndex(ownerIndex) ? ownerIndex : -1;
}

static void RetireCharacter(s32 index)
{
    BtBanjo* banjo = FindBanjo(character_getPlayerState(index));
    if (banjo != NULL) {
        banjo->isRetired = true;
    }
}

static void ReturnControlFromClockwork(void)
{
    s32 clockworkIndex = _character_findCharOfTransform(TRANSFORM_11_CLOCKWORK);
    if (clockworkIndex < 0) {
        return;
    }
    s32 ownerIndex = FindClockworkOwner(clockworkIndex);
    if (ownerIndex >= 0) {
        func_800F8128(ownerIndex);
        func_800F8268(ownerIndex, 1, 1);
    }
    RetireCharacter(clockworkIndex);
}

void func_800F82C0(s32 index)
{
    RetireCharacter(index);
}

void func_800F759C(s32 index)
{
    RetireCharacter(index);
}

void func_800F9ADC(void)
{
    ReturnControlFromClockwork();
}

void func_800F9AFC(void)
{
    ReturnControlFromClockwork();
}

void func_800F9B54(PlayerState* self)
{
    ReturnControlFromClockwork();
}

void func_800F9BA4(void)
{
}

/* Kazooie's Talon Torpedo ends (core2/1ECE0B0, func_800F9488's step 0x10): she comes back to Banjo from where she is,
 * or from beside him when she is far, and he gets the controller. Her return state (0x158) makes them the pair. */
#define MESSAGE_RETURN_TO_BANJO 0x50
#define TORPEDO_NEAR_DISTANCE_SQUARED 48400.0f
#define TORPEDO_RETURN_OFFSET 200.0f

void func_800F9BC4(void)
{
    s32 kazooieIndex = _character_findCharOfTransform(TRANSFORM_B_KAZOOIE);
    s32 banjoIndex = _character_findCharOfTransform(TRANSFORM_A_BANJO);
    if (bs_getSplitStatus() != SPLIT_STATE_TALON_TORPEDO || kazooieIndex < 0 || banjoIndex < 0) {
        return;
    }
    f32 start[3];
    f32 banjoPosition[3];
    character_getCoords(kazooieIndex, start);
    character_getCoords(banjoIndex, banjoPosition);
    if (ml_vec3f_distance_sq(start, banjoPosition) >= TORPEDO_NEAR_DISTANCE_SQUARED) {
        start[0] = banjoPosition[0] + TORPEDO_RETURN_OFFSET;
        start[1] = banjoPosition[1];
        start[2] = banjoPosition[2] + TORPEDO_RETURN_OFFSET;
    }
    func_800F7CF4(kazooieIndex, MESSAGE_RETURN_TO_BANJO, start);
    func_800F8128(banjoIndex);
    func_800F8268(banjoIndex, 1, 1);
}

void DestroyRetiredPartner(BtBanjo* banjo)
{
    if (banjo->partner != NULL && banjo->partner->isRetired) {
        bt_banjo_destroy(banjo->partner);
    }
}

bool bt_banjo_is_clockwork(const BtBanjo* banjo)
{
    return banjo != NULL && player_getTransformation(banjo->player) == TRANSFORM_11_CLOCKWORK;
}

float bt_banjo_get_clockwork_seconds(const BtBanjo* banjo)
{
    return bt_banjo_is_clockwork(banjo) ? (float)bababykaz_entrypoint_12(banjo->player) : 0.0f;
}

/* Wading boots are no shoe type: the game walks in them through their own states (bsblongleg). */
#define BS_WADING_BOOTS_FIRST 0x25
#define BS_WADING_BOOTS_LAST 0x29

bool bt_banjo_get_footwear(const BtBanjo* banjo, BtPickup* outPickup)
{
    if (IsInBkForm(banjo)) {
        *outPickup = BT_PICKUP_TURBO_TRAINERS;
        return IsBkFormInTurboTrainers(banjo);
    }
    PlayerState* player = banjo->player;
    s32 stateId = bs_getCurrentState(player);
    if (stateId >= BS_WADING_BOOTS_FIRST && stateId <= BS_WADING_BOOTS_LAST) {
        *outPickup = BT_PICKUP_WADING_BOOTS;
        return true;
    }
    switch (_bashoes_entrypoint_1(player)) {
        case SHOETYPE_TURBO_TRAINER:
            *outPickup = BT_PICKUP_TURBO_TRAINERS;
            return true;
        case SHOETYPE_CLAW_CLAMBER:
            *outPickup = BT_PICKUP_CLAW_CLAMBER_BOOTS;
            return true;
        case SHOETYPE_SPRINGY_STEP:
            *outPickup = BT_PICKUP_SPRINGY_STEP_SHOES;
            return true;
        default:
            return false;
    }
}
