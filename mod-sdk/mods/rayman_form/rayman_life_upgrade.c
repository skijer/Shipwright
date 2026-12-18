#include "rayman_life_upgrade.h"

#include "z64itemdraw.h"

#include "rayman_powerup_item.h"

// life_upgrade.md §3: each upgrade also refills Rayman's health at once.
#define FULL_REFILL 0x140
// Twenty hearts, OoT's most.
#define MAX_HEALTH_CAPACITY 0x140

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_LIFE_UPGRADE_ICON_RESOURCE;
static const SOHModApi* sApi;

bool RaymanLifeUpgrade_CanGive(void) {
    return gPlayState != NULL && gSaveContext.healthCapacity < MAX_HEALTH_CAPACITY;
}

void RaymanLifeUpgrade_Give(void) {
    if (gPlayState == NULL) {
        sApi->Log("Life Upgrade received outside gameplay");
        return;
    }
    Item_Give(gPlayState, ITEM_HEART_CONTAINER);
    gSaveContext.healthAccumulator = FULL_REFILL;
}

// A consumable: once given, the next copy counts as new again.
static void ReceiveLifeUpgrade(const char* key) {
    sApi->SetCustomItemOwned(key, false);
    RaymanLifeUpgrade_Give();
}

static void DrawItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sIconTex);
}

void RaymanLifeUpgrade_Register(const SOHModApi* api) {
    const RaymanPowerupItem item = {
        RAYMAN_POWERUP_LIFE_UPGRADE,
        sIconTex,
        "You freed a %rcage%w and got a&%rLife Upgrade%w: one more heart,&and your health is refilled.",
        DrawItem,
        ReceiveLifeUpgrade,
    };

    sApi = api;
    RaymanPowerupItem_Register(api, &item);
}
