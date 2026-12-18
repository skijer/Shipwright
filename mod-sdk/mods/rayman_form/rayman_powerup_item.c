#include "rayman_powerup_item.h"

#include <assert.h>

#include "z64items.h"

static SOHCustomItemRandomizer sLogic[RAYMAN_POWERUP_COUNT];

void RaymanPowerupItem_Register(const SOHModApi* api, const RaymanPowerupItem* item) {
    assert(item->id >= 0 && item->id < RAYMAN_POWERUP_COUNT);
    if (!SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        return;
    }

    const RaymanPowerup* powerup = RaymanPowerups_Get(item->id);
    SOHCustomItemRandomizer* logic = &sLogic[item->id];
    SOHCustomItemDefinition definition = Z64Items_Define(powerup->itemKey, item->iconTexture, NULL);

    *logic = (SOHCustomItemRandomizer){
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = powerup->itemKey,
        .hintKey = powerup->itemKey,
        .progressionGroup = "",
    };
    definition.displayName = powerup->name;
    definition.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    definition.getItemEntry.drawFunc = item->draw;
    definition.onReceive = item->onReceive;
    Z64Items_SetTextbox(&definition, item->getItemText);
    RaymanPowerups_SetPoolGate(item->id, logic);
    Z64Items_SetLogic(&definition, logic);
    if (!Z64Items_Register(api, &definition)) {
        api->Log(powerup->itemKey);
    }
}
