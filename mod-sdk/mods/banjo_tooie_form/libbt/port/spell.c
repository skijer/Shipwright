#include "generated/entrypoints.h"

#include "port.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/core2/1E77A20.h"
#include "../decomp/include/core2/1E78170.h"
#include "../decomp/include/core2/1EB3750.h"
#include "../decomp/include/gameflags.h"

/*
 * Mumbo's spell on his pads (overlays/ch/mumbo/pad): the pad sends the idle Mumbo message 0x43 and bsmumcast raises
 * the wand, loops the casting clip with its tune until the pad's work sets FLAG3_9DF, then lowers it.
 */
#define MESSAGE_CAST_SPELL 0x43
#define MESSAGE_HANDLED 2
#define BS_STATE_11E_MUMBO_CAST 0x11E

bool bt_banjo_cast_spell(BtBanjo* banjo)
{
    if (banjo == NULL || player_getTransformation(banjo->player) != TRANSFORM_D_MUMBO) {
        return false;
    }
    SetActivePlayer(banjo->player, GetCameraYaw());
    SetActiveCharacter(banjo->player);
    flag_setValue(FLAG3_9DF_UNK, 0);
    return func_8009E7C8(banjo->player, MESSAGE_CAST_SPELL) == MESSAGE_HANDLED;
}

void bt_banjo_end_spell(BtBanjo* banjo)
{
    if (bt_banjo_is_casting(banjo)) {
        flag_setValueTrue(FLAG3_9DF_UNK);
    }
}

bool bt_banjo_is_casting(const BtBanjo* banjo)
{
    return banjo != NULL && bs_getCurrentState(banjo->player) == BS_STATE_11E_MUMBO_CAST;
}
