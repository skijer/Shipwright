#include "generated/entrypoints.h"
#undef _bsfirstp_entrypoint_0
#define bsfirstp_entrypoint_0 bsfirstp_entrypoint_0_shared
#undef _bsfirstp_entrypoint_18
#define bsfirstp_entrypoint_18 bsfirstp_entrypoint_18_shared

#include <string.h>

#include "port.h"
#include "../bk/bk.h"
#include "../decomp/include/bs/firstp.h"

/*
 * The Breegull Blaster (bsfirstp, transformation 9): the pair walks in first person with Kazooie held like a gun.
 * The game enters it from its blaster pads (bsfirstp_entrypoint_18) and leaves it with message 0x61, whose argument
 * picks the put-away; here the host does both. BsFirstPState.unkC is the game's control scheme (func_80804848).
 */
#define MESSAGE_LEAVE_BLASTER 0x61
#define LEAVE_PUTTING_AWAY_SLOWLY 2
#define MESSAGE_HANDLED 2
#define BS_STATE_1_IDLE 1
#define BS_STATE_2_WALK_SLOW 2
#define BS_STATE_3_WALK 3
#define BS_STATE_4_WALK_FAST 4
#define BLASTER_STATE_GROUP 5
/* The game's camera tells the player it reached (0x62) or left (0x63) the eyes; libbt's view snaps there at once. */
#define MESSAGE_CAMERA_REACHED_EYES 0x62
#define MESSAGE_CAMERA_LEFT_EYES 0x63

void func_808015C0_bsfirstp(PlayerState* self, f32 position[3], f32 rotation[3]);
u8 func_800A3404(PlayerState* self);
void func_800A3544(PlayerState* self, s32 isAtEyes);

bool bt_banjo_enter_breegull_blaster(BtBanjo* banjo)
{
    if (banjo == NULL || IsInBkForm(banjo) || bt_is_split_up()) {
        return false;
    }
    PlayerState* player = banjo->player;
    BanjoStateId state = bs_getCurrentState(player);
    bool isStanding = state == BS_STATE_1_IDLE || state == BS_STATE_2_WALK_SLOW || state == BS_STATE_3_WALK
        || state == BS_STATE_4_WALK_FAST;
    if (player_getTransformation(player) != TRANSFORM_1_BK || !isStanding) {
        return false;
    }
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    bs_setState(player, BS_STATE_C8_FP_ENTER_SLOW);
    player->unk15C.word = 1;
    return true;
}

bool bt_banjo_is_breegull_blaster(const BtBanjo* banjo)
{
    return banjo != NULL && !IsInBkForm(banjo) && player_getTransformation(banjo->player) == TRANSFORM_9_FIRSTPERSON;
}

bool bt_banjo_leave_breegull_blaster(BtBanjo* banjo, bool isInstant)
{
    if (!bt_banjo_is_breegull_blaster(banjo)) {
        return false;
    }
    PlayerState* player = banjo->player;
    if (isInstant) {
        func_800A3544(player, 0);
        return SetTooieTransformation(banjo, TRANSFORM_1_BK);
    }
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    player->unkC0[0].unk18 = LEAVE_PUTTING_AWAY_SLOWLY;
    return func_8009E7C8(player, MESSAGE_LEAVE_BLASTER) == MESSAGE_HANDLED;
}

static bool IsBlasterRunning(PlayerState* player)
{
    return player_getTransformation(player) == TRANSFORM_9_FIRSTPERSON && func_8009E71C(player, BLASTER_STATE_GROUP);
}

void UpdateBlasterCamera(PlayerState* player)
{
    if (!IsBlasterRunning(player)) {
        return;
    }
    bool isAtEyes = func_800A3404(player) != 0;
    BanjoStateId state = bs_getCurrentState(player);
    bool isPuttingAway = state == BS_STATE_C9_PUTTING_AWAY_FP_KAZOOIE || state == BS_STATE_CC_PUT_AWAY_KAZ_FAST;
    if (state == BS_STATE_C8_FP_ENTER_SLOW && !isAtEyes) {
        func_8009E7C8(player, MESSAGE_CAMERA_REACHED_EYES);
    } else if (isPuttingAway && isAtEyes) {
        func_8009E7C8(player, MESSAGE_CAMERA_LEFT_EYES);
    }
}

bool GetBlasterView(PlayerState* player, BtViewMode* outMode, f32 position[3], f32 rotation[3])
{
    if (!IsBlasterRunning(player)) {
        return false;
    }
    BanjoStateId state = bs_getCurrentState(player);
    if (func_800A3404(player) != 0) {
        *outMode = BT_VIEW_FIRST_PERSON;
    } else {
        *outMode = (state == BS_STATE_C8_FP_ENTER_SLOW) ? BT_VIEW_ENTERING_FIRST_PERSON : BT_VIEW_LEAVING_FIRST_PERSON;
    }
    func_808015C0_bsfirstp(player, position, rotation);
    /* bsfirstp pitches down for a positive angle; libbt's views pitch up. */
    rotation[0] = -BSFIRSTP_STATE(player)->unk20C;
    return true;
}

void bt_banjo_set_blaster_controls(BtBanjo* banjo, BtBlasterControls controls)
{
    if (banjo == NULL || IsInBkForm(banjo) || !IsBlasterRunning(banjo->player)) {
        return;
    }
    BSFIRSTP_STATE(banjo->player)->unkC = (controls == BT_BLASTER_CONTROLS_C_BUTTONS) ? 1 : 0;
}

/* func_80800F14 sways the hands with the walk; while they rise or drop func_80800900 owns the offsets. */
#define WALK_SWAY_X 0.02f
#define WALK_SWAY_Y 0.03f

BsFirstPFormConfig* func_80802484_bsfirstp(PlayerState* self);
s32 func_80800864_bsfirstp(PlayerState* self);
AnimCtrl* func_8008D04C(PlayerState* self);

/* bsfirstp_entrypoint_0 */
bool bt_banjo_get_blaster_hands(const BtBanjo* banjo, BtBlasterHands* outHands)
{
    memset(outHands, 0, sizeof(*outHands));
    if (!bt_banjo_is_breegull_blaster(banjo) || !IsBlasterRunning(banjo->player) || func_800A3404(banjo->player) == 0) {
        return false;
    }
    PlayerState* player = banjo->player;
    const BsFirstPState* state = BSFIRSTP_STATE(player);
    const BsFirstPFormConfig* config = func_80802484_bsfirstp(player);
    AnimCtrl* kazooie = func_8008D04C(player);
    if (kazooie == NULL) {
        return false;
    }
    bool isSwaying = func_80800864_bsfirstp(player) != 0;
    outHands->position[0] = config->unk10 + (isSwaying ? state->unk58 * WALK_SWAY_X : state->unk18);
    outHands->position[1] = config->unk14 + (isSwaying ? state->unk60 * WALK_SWAY_Y : state->unk1C);
    outHands->position[2] = config->unk18;
    outHands->tiltDegrees = config->unk1C;
    outHands->scale = config->unkC;
    outHands->animationId = anctrl_getIndex(kazooie);
    outHands->animationProgress = anctrl_getAnimTimer(kazooie);
    return true;
}
