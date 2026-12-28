#include "tooie_drops_ammo.h"

#include "tooie_unlocks.h"

#define STARTED_COUNTER "banjo_tooie_form.ammo.started"

// Banjo-Tooie's capacities, nest amounts (ch/nests.c D_80801118), pickup tunes and HUD sprites per item; the count
// is a mod counter, so the save file keeps it.
typedef struct AmmoKind {
    BtItem item;
    const char* counter;
    int32_t capacity;
    int32_t nestAmount;
    int32_t startCount;
    int32_t jingle;
    int32_t sprite;
} AmmoKind;

static const AmmoKind kAmmoKinds[] = {
    { BT_ITEM_BLUE_EGGS, "banjo_tooie_form.ammo.blue_eggs", 100, 20, 50, 0x4, 0x9D7 },
    { BT_ITEM_FIRE_EGGS, "banjo_tooie_form.ammo.fire_eggs", 50, 10, 0, 0x6A, 0x9C1 },
    { BT_ITEM_ICE_EGGS, "banjo_tooie_form.ammo.ice_eggs", 50, 10, 0, 0x6B, 0x9C0 },
    { BT_ITEM_GRENADE_EGGS, "banjo_tooie_form.ammo.grenade_eggs", 25, 10, 0, 0x6C, 0x9C2 },
    { BT_ITEM_CLOCKWORK_KAZOOIE_EGGS, "banjo_tooie_form.ammo.clockwork_eggs", 10, 1, 0, 0x69, 0x9C5 },
    { BT_ITEM_RED_FEATHERS, "banjo_tooie_form.ammo.red_feathers", 50, 20, 20, 0x3, 0xB4A },
    { BT_ITEM_GOLD_FEATHERS, "banjo_tooie_form.ammo.gold_feathers", 10, 2, 0, 0x6, 0xB4B },
};

static const SOHModApi* sApi;
static bool sIsSaved;
static bool sWasLimited;

static const AmmoKind* FindKind(BtItem item) {
    for (size_t index = 0; index < ARRAY_COUNT(kAmmoKinds); index++) {
        if (kAmmoKinds[index].item == item) {
            return &kAmmoKinds[index];
        }
    }
    return &kAmmoKinds[0];
}

static void ReloadOnLoad(int32_t fileNum) {
    sWasLimited = false;
}

void TooieDropsAmmo_Register(const SOHModApi* api) {
    sApi = api;
    sIsSaved = SOH_MOD_API_HAS(api, SetModCounter);
    if (!sIsSaved) {
        return;
    }
    api->RegisterModCounter(STARTED_COUNTER, 1);
    for (size_t index = 0; index < ARRAY_COUNT(kAmmoKinds); index++) {
        api->RegisterModCounter(kAmmoKinds[index].counter, kAmmoKinds[index].capacity);
    }
    SOH_REGISTER_HOOK(api, OnLoadGame, ReloadOnLoad);
}

// A file that never counted Banjo's ammo starts with Banjo-Tooie's opening stock.
static void LoadCounts(void) {
    const bool hasStarted = sApi->GetModCounter(STARTED_COUNTER) != 0;

    for (size_t index = 0; index < ARRAY_COUNT(kAmmoKinds); index++) {
        const AmmoKind* kind = &kAmmoKinds[index];

        bt_set_item_count(kind->item, hasStarted ? sApi->GetModCounter(kind->counter) : kind->startCount);
    }
    sApi->SetModCounter(STARTED_COUNTER, 1);
}

static void SaveChangedCounts(void) {
    for (size_t index = 0; index < ARRAY_COUNT(kAmmoKinds); index++) {
        const AmmoKind* kind = &kAmmoKinds[index];
        const int32_t count = bt_get_item_count(kind->item);

        if (count != sApi->GetModCounter(kind->counter)) {
            sApi->SetModCounter(kind->counter, count);
        }
    }
}

void TooieDropsAmmo_Follow(bool isLimited) {
    if (!sIsSaved || gPlayState == NULL) {
        return;
    }

    const bool wasLimited = sWasLimited;

    sWasLimited = isLimited;
    if (!isLimited) {
        return;
    }
    if (wasLimited) {
        SaveChangedCounts();
    } else {
        LoadCounts();
    }
}

static bool IsEggLearned(BtItem item) {
    switch (item) {
        case BT_ITEM_FIRE_EGGS:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_FIRE_EGGS);
        case BT_ITEM_ICE_EGGS:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_ICE_EGGS);
        case BT_ITEM_GRENADE_EGGS:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_GRENADE_EGGS);
        case BT_ITEM_CLOCKWORK_KAZOOIE_EGGS:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS);
        default:
            return true;
    }
}

static float GetFullness(BtItem item) {
    return (float)bt_get_item_count(item) / FindKind(item)->capacity;
}

// Arrows feed Banjo's general eggs (blue, fire, ice) as the bow feeds Link's; bombs and bombchus their own blasts.
BtItem TooieDropsAmmo_PickEggs(int16_t item00) {
    static const BtItem kArrowEggs[] = { BT_ITEM_BLUE_EGGS, BT_ITEM_FIRE_EGGS, BT_ITEM_ICE_EGGS };
    BtItem picked = BT_ITEM_BLUE_EGGS;

    switch (item00) {
        case ITEM00_BOMBS_A:
        case ITEM00_BOMBS_B:
        case ITEM00_BOMBS_SPECIAL:
            picked = BT_ITEM_GRENADE_EGGS;
            break;
        case ITEM00_BOMBCHU:
            picked = BT_ITEM_CLOCKWORK_KAZOOIE_EGGS;
            break;
        case ITEM00_ARROWS_SINGLE:
        case ITEM00_ARROWS_SMALL:
        case ITEM00_ARROWS_MEDIUM:
        case ITEM00_ARROWS_LARGE:
            for (size_t index = 1; index < ARRAY_COUNT(kArrowEggs); index++) {
                const BtItem candidate = kArrowEggs[index];

                if (IsEggLearned(candidate) && GetFullness(candidate) < GetFullness(picked)) {
                    picked = candidate;
                }
            }
            break;
        default:
            break;
    }
    return IsEggLearned(picked) ? picked : BT_ITEM_BLUE_EGGS;
}

void TooieDropsAmmo_GiveNest(BtItem item) {
    const AmmoKind* kind = FindKind(item);
    const int32_t count = bt_get_item_count(item);

    bt_add_item_count(item, MIN(kind->nestAmount, MAX(kind->capacity - count, 0)));
}

int32_t TooieDropsAmmo_GetCapacity(BtItem item) {
    return FindKind(item)->capacity;
}

int32_t TooieDropsAmmo_GetNestJingle(BtItem item) {
    return FindKind(item)->jingle;
}

int32_t TooieDropsAmmo_GetSprite(BtItem item) {
    return FindKind(item)->sprite;
}
