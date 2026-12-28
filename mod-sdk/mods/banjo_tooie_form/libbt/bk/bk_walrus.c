#include "../port/generated/entrypoints.h"

#include "bk_form_hooks.h"

/*
 * bswalrus has no swim states: in water it keeps walking the bed, breathing bubbles and never short of air, as
 * Freezeezy Peak's icy water leaves it unharmed.
 */
const BkFormHooks bkWalrusHooks = { .isColdProof = true };

bool bt_banjo_set_walrus_sled(BtBanjo* banjo, bool isOnSled)
{
    if (!IsInBkForm(banjo)) {
        return false;
    }
    BtPlayerState state;
    GetBkFormState(banjo, &state);
    if (state.transformation != BT_TRANSFORM_BK_WALRUS) {
        return false;
    }
    LibBk_SetWalrusSled(isOnSled);
    return true;
}
