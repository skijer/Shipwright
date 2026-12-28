#include "generated/entrypoints.h"

#include "port.h"
#include "../decomp/include/core2/1EABAC0.h"

/*
 * The game's inventory (core2/1EAAD80) reduced to plain counters: the original keeps them in a
 * rotating heap block XOR-ed with its own code bytes as anti-tamper, which has no native meaning.
 */
#define FIRST_INVENTORY_ITEM 0x40
#define INVENTORY_ITEM_COUNT 0x15

/* D_8011AF50: the HUD item display that shows each item's count. */
static const s16 kItemDisplays[INVENTORY_ITEM_COUNT] = {
    0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0x11A, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB,
    0xDC, 0xDD, 0xDE, 0xDF, 0xE0, 0xED, 0x108, 0x109, 0x10C, 0x10D,
};

static s32 itemCounts[INVENTORY_ITEM_COUNT];
static uint32_t itemShowCounts[INVENTORY_ITEM_COUNT];

static bool IsInventoryItem(s32 item)
{
    return item >= FIRST_INVENTORY_ITEM && item < FIRST_INVENTORY_ITEM + INVENTORY_ITEM_COUNT;
}

s32 inventory_getValue(s32 item)
{
    if (!IsInventoryItem(item)) {
        return 0;
    }
    return itemCounts[item - FIRST_INVENTORY_ITEM];
}

void inventory_setValue(s32 item, s32 count)
{
    if (!IsInventoryItem(item)) {
        return;
    }
    itemCounts[item - FIRST_INVENTORY_ITEM] = count;
}

/* As the game's inventory_addValue: every change, even by zero, shows the item's counter. */
void inventory_addValue(s32 item, s32 delta)
{
    if (!IsInventoryItem(item)) {
        return;
    }
    inventory_setValue(item, inventory_getValue(item) + delta);
    func_800D24E8(kItemDisplays[item - FIRST_INVENTORY_ITEM], inventory_getValue(item), 0);
}

void inventory_incrementValue(s32 item)
{
    inventory_addValue(item, 1);
}

void inventory_decrementValue(s32 item)
{
    inventory_addValue(item, -1);
}

s32 inventory_hasZeroItems(s32 item)
{
    return inventory_getValue(item) == 0;
}

void inventory_showValue(s32 item)
{
    if (IsInventoryItem(item)) {
        itemShowCounts[item - FIRST_INVENTORY_ITEM]++;
    }
    inventory_addValue(item, 0);
}

/* func_800D1C5C */
s32 func_800D1C5C(u32 item)
{
    return IsInventoryItem((s32)item) ? kItemDisplays[item - FIRST_INVENTORY_ITEM] : 0;
}

uint32_t bt_get_item_show_count(BtItem item)
{
    return IsInventoryItem(item) ? itemShowCounts[item - FIRST_INVENTORY_ITEM] : 0;
}

/* As func_800D1864 without its show flag: the counter takes the count without coming out. */
void bt_set_item_count(BtItem item, int32_t count)
{
    if (!IsInventoryItem(item)) {
        LogMessage(BT_LOG_WARNING, "bt_set_item_count: unknown item 0x%X", item);
        return;
    }
    inventory_setValue(item, count);
    func_800D2770(kItemDisplays[item - FIRST_INVENTORY_ITEM], count);
}

int32_t bt_get_item_count(BtItem item)
{
    return inventory_getValue(item);
}

void bt_add_item_count(BtItem item, int32_t delta)
{
    if (!IsInventoryItem(item)) {
        LogMessage(BT_LOG_WARNING, "bt_add_item_count: unknown item 0x%X", item);
        return;
    }
    s32 count = inventory_getValue(item);
    inventory_addValue(item, (count + delta < 0) ? -count : delta);
}
