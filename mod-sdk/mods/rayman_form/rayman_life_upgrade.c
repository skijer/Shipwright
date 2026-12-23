#include "rayman_life_upgrade.h"

#include "z64itemdraw.h"

#include "rayman_life.h"
#include "rayman_powerup_item.h"

#define FULL_REFILL 0x140

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_LIFE_UPGRADE_ICON_RESOURCE;
static const SOHModApi* sApi;

// Seeds made before Rayman's own life hide the upgrade as a Heart Container of Link's.
static void GiveLinkHeart(void) {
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
    if (RaymanLife_IsSeparate()) {
        RaymanLife_SetUpgrades(RaymanLife_GetUpgrades() + 1);
    } else {
        GiveLinkHeart();
    }
}

static void DrawItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sIconTex);
}

void RaymanLifeUpgrade_Register(const SOHModApi* api) {
    const RaymanPowerupItem item = {
        RAYMAN_POWERUP_LIFE_UPGRADE,
        sIconTex,
        "You freed a %rcage%w and got a&%rLife Upgrade%w: one more heart for&%rRayman%w, and all his health back.",
        DrawItem,
        ReceiveLifeUpgrade,
    };

    sApi = api;
    RaymanPowerupItem_Register(api, &item);
}
