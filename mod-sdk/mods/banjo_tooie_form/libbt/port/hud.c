#include "generated/entrypoints.h"

#include "port.h"
#include "../decomp/include/core2/1E6B900.h"
#include "../decomp/include/core2/1EAAD80.h"
#include "../decomp/include/gc/egg.h"

/* What the game's HUD reads from the player: the egg cycle R steps through (core2/1E6B900). */
BtBanjo* bt_get_controlled_banjo(void)
{
    BtBanjo* banjo = FindBanjo(GetActivePlayer());
    if (banjo != NULL && banjo->partner != NULL && !bt_banjo_is_controlled(banjo)) {
        return banjo->partner;
    }
    return banjo;
}

BtEggType bt_banjo_get_selected_egg(const BtBanjo* banjo)
{
    if (banjo == NULL || banjo->player == NULL) {
        return BT_EGG_BLUE;
    }
    return (BtEggType)func_80094510(banjo->player);
}

uint32_t bt_banjo_get_egg_cycle(const BtBanjo* banjo, BtEggType* outEggTypes, uint32_t capacity)
{
    if (banjo == NULL || banjo->player == NULL || outEggTypes == NULL) {
        return 0;
    }
    uint32_t count = 0;
    s32 cycleIndex = 0;
    for (s32 eggType = func_80094C64(banjo->player, 0); eggType != 0 && count < capacity;
         eggType = func_80094C64(banjo->player, ++cycleIndex)) {
        if (_gcegg_entrypoint_6(eggType)) {
            outEggTypes[count++] = (BtEggType)eggType;
        }
    }
    return count;
}

/* D_80117E30: the game's egg cycles; the golden-egg cheat swaps in its own, with eggs that never run out. */
#define EGG_CYCLE_NORMAL 0
#define EGG_CYCLE_GOLDEN 2
#define EGG_CYCLE_LENGTH 8

extern u8 D_80117E20[EGG_CYCLE_LENGTH];

/* Proximity eggs are the game's multiplayer weapon: they join the one-player cycle after the last egg. */
static void AddToNormalCycle(BtEggType eggType)
{
    for (s32 index = 0; index < EGG_CYCLE_LENGTH - 1; index++) {
        if (D_80117E20[index] == (u8)eggType) {
            return;
        }
        if (D_80117E20[index] == 0) {
            D_80117E20[index] = (u8)eggType;
            return;
        }
    }
}

bool bt_banjo_select_egg(BtBanjo* banjo, BtEggType eggType)
{
    if (banjo == NULL || eggType < BT_EGG_BLUE || eggType > BT_EGG_GOLDEN) {
        return false;
    }
    PlayerState* player = banjo->player;
    if (eggType == BT_EGG_GOLDEN) {
        func_800946C4(player, EGG_CYCLE_GOLDEN);
        return true;
    }
    if (eggType == BT_EGG_PROXIMITY) {
        AddToNormalCycle(eggType);
    }
    if (player->unk64[0] != EGG_CYCLE_NORMAL) {
        func_800946C4(player, EGG_CYCLE_NORMAL);
    }
    for (s32 index = 0; func_80094C64(player, index) != 0; index++) {
        if (func_80094C64(player, index) == (s32)eggType) {
            player->unk64[1] = index;
            inventory_showValue(_gcegg_entrypoint_5(eggType));
            return true;
        }
    }
    return false;
}
