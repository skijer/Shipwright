#include "generated/entrypoints.h"
#undef _baduo_entrypoint_20
#define baduo_entrypoint_20 baduo_entrypoint_20_shared

#include "port.h"
#include "../bk/bk.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/bs/state.h"
#include "../decomp/include/ba/flag.h"

#if defined(_MSC_VER)

#endif

void player_setTransformation(PlayerState* self, TransformationId nextTransform);
TransformationId player_getTransformation(PlayerState* self);
void player_getCoords(PlayerState* self, f32* position);
void func_8009E9D8(TransformationId transformation);
void func_80092778(PlayerState* self);
void bs_setState(PlayerState* self, BanjoStateId state);
s32 _badata_entrypoint_34(PlayerState* self);
void func_800A3538(PlayerState* self, s32 transformation);
s32 func_8009E7C8(PlayerState* self, s32 message);
void bs_setDragonKazooieState(s32 isDragon);
s32 bs_getDragonKazooieState(void);
void _bsstatue_entrypoint_1(PlayerState* self);
PlayerState* character_getPlayerState(s32 index);
void _chbaddiesetup_entrypoint_1(void (*spawn)(s32 argument), s32 argument);

/* Transformation 4 is the pair as bapreload's model 0x61F draws it; the split halves and first person are not here. */
#define TRANSFORM_4_BK_MATRIX_PALETTE 4

bool IsTooieTransformation(int32_t transformation)
{
    switch (transformation) {
        case TRANSFORM_1_BK:
        case TRANSFORM_2_SNOWBALL:
        case TRANSFORM_4_BK_MATRIX_PALETTE:
        case TRANSFORM_6_BEE:
        case TRANSFORM_7_WASHINGMACHINE:
        case TRANSFORM_8_STONY:
        case TRANSFORM_C_SUB:
        case TRANSFORM_D_MUMBO:
        case TRANSFORM_E_GOLDENGOLIATH:
        case TRANSFORM_F_DETONATOR:
        case TRANSFORM_10_VAN:
        case TRANSFORM_11_CLOCKWORK:
        case TRANSFORM_12_TREXSMALL:
        case TRANSFORM_13_TREXLARGE:
            return true;
        default:
            return false;
    }
}

/* The message Humba's wigwam sends (func_800F8730): the player answers it with the xform drone. */
#define MESSAGE_TRANSFORM 0xA
#define MESSAGE_HANDLED 2

/* baduo_entrypoint_20: Golden Goliath's gauge starts full before the statue wakes. */
static void PrepareTransformation(PlayerState* player, int32_t transformation)
{
    if (transformation == TRANSFORM_E_GOLDENGOLIATH) {
        _bsstatue_entrypoint_1(player);
    }
}

/* bsdronexform's step 6 and its exit: transformation, model (func_80092778), then badata's idle state. */
bool SetTooieTransformation(BtBanjo* banjo, int32_t transformation)
{
    if (!IsTooieTransformation(transformation) || bt_is_split_up()) {
        LogMessage(BT_LOG_WARNING, "bt_banjo_set_transformation: transformation 0x%X is not available", transformation);
        return false;
    }
    PlayerState* player = banjo->player;
    SetActiveCharacter(player);
    PrepareTransformation(player, transformation);
    func_8009E9D8((TransformationId)transformation);
    player_setTransformation(player, (TransformationId)transformation);
    func_80092778(player);
    bs_setState(player, (BanjoStateId)_badata_entrypoint_34(player));
    return true;
}

bool bt_banjo_set_transformation(BtBanjo* banjo, int32_t transformation)
{
    if (IsBkTransformation(transformation)) {
        return EnterBkForm(banjo, transformation);
    }
    LeaveBkForm(banjo);
    return SetTooieTransformation(banjo, transformation);
}

/* func_800F8730: the pending transformation, then the message; the player's state runs the sequence. */
bool bt_banjo_transform(BtBanjo* banjo, int32_t transformation)
{
    if (IsBkTransformation(transformation)) {
        return StartBkTransformation(banjo, transformation);
    }
    LeaveBkForm(banjo);
    if (!IsTooieTransformation(transformation) || bt_is_split_up()) {
        LogMessage(BT_LOG_WARNING, "bt_banjo_transform: transformation 0x%X is not available", transformation);
        return false;
    }
    PlayerState* player = banjo->player;
    SetActiveCharacter(player);
    PrepareTransformation(player, transformation);
    func_800A3538(player, transformation);
    return func_8009E7C8(player, MESSAGE_TRANSFORM) == MESSAGE_HANDLED;
}

bool bt_banjo_is_transforming(const BtBanjo* banjo)
{
    return banjo != NULL
        && (baflag_isTrue(banjo->player, BA_FLAG_1B_TRANSFORMING) || IsBkTransformationPending(banjo));
}

void bt_set_dragon_kazooie(bool isDragon)
{
    InitializeEngine();
    bs_setDragonKazooieState(isDragon ? 1 : 0);
}

bool bt_is_dragon_kazooie(void)
{
    InitializeEngine();
    return bs_getDragonKazooieState() != 0;
}

static void RevertToPair(s32 characterIndex)
{
    PlayerState* player = character_getPlayerState(characterIndex);
    BtBanjo* banjo = FindBanjo(player);
    if (banjo != NULL && player_getTransformation(player) != TRANSFORM_1_BK) {
        bt_banjo_set_transformation(banjo, TRANSFORM_1_BK);
    }
}

/*
 * func_800A05DC: a transformation whose time ran out goes back to the map Humba sent it from; libbt has no maps,
 * so the pair takes over where the transformation stands, after the step (the game's warp waits for it too).
 */
void func_800A05DC(PlayerState* self)
{
    _chbaddiesetup_entrypoint_1(RevertToPair, self->unk184);
}

/* The core2/1E691A0 helpers read the player the game is running now (the swirl of Humba's sparkles follows it). */
TransformationId activePlayer_getTransformation(void)
{
    PlayerState* player = GetActivePlayer();
    return player != NULL ? player_getTransformation(player) : TRANSFORM_1_BK;
}

void activePlayer_getCoords(f32* position)
{
    PlayerState* player = GetActivePlayer();
    if (player == NULL) {
        position[0] = 0.0f;
        position[1] = 0.0f;
        position[2] = 0.0f;
        return;
    }
    player_getCoords(player, position);
}
