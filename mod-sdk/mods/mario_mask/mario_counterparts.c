#include "mario_counterparts.h"

#include <string.h>

#include "mario_item.h"
#include "mario_powers.h"

#define LINK_CVAR(name) "gMods.MarioMask.Links." name

// In menu order; the mask leads, so a save owning several linked items receives it first.
static const MarioCounterpart kCounterparts[] = {
#ifdef S2H_MOD
    { MARIO_MASK_KEY, ITEM_MASK_DEKU, LINK_CVAR("Mask"), "Mario Mask: Deku Mask" },
    { MARIO_FIRE_FLOWER_KEY, ITEM_ARROW_FIRE, LINK_CVAR("FireFlower"), "Fire Flower: Fire Arrow" },
    { MARIO_ICE_FLOWER_KEY, ITEM_ARROW_ICE, LINK_CVAR("IceFlower"), "Ice Flower: Ice Arrow" },
    { MARIO_GOLD_FLOWER_KEY, ITEM_ARROW_LIGHT, LINK_CVAR("GoldFlower"), "Golden Flower: Light Arrow" },
    { MARIO_SHELL_KEY, ITEM_MAGIC_BEANS, LINK_CVAR("Shell"), "Green Shell: Magic Beans" },
    { MARIO_WING_CAP_KEY, ITEM_MASK_DEKU, LINK_CVAR("WingCap"), "Wing Cap: Deku Mask" },
    { MARIO_METAL_CAP_KEY, ITEM_MASK_GORON, LINK_CVAR("MetalCap"), "Metal Cap: Goron Mask" },
    { MARIO_VANISH_CAP_KEY, ITEM_MASK_ZORA, LINK_CVAR("VanishCap"), "Vanish Cap: Zora Mask" },
#else
    { MARIO_MASK_KEY, ITEM_SLINGSHOT, LINK_CVAR("Mask"), "Mario Mask: Fairy Slingshot" },
    { MARIO_FIRE_FLOWER_KEY, ITEM_ARROW_FIRE, LINK_CVAR("FireFlower"), "Fire Flower: Fire Arrow" },
    { MARIO_ICE_FLOWER_KEY, ITEM_ARROW_ICE, LINK_CVAR("IceFlower"), "Ice Flower: Ice Arrow" },
    { MARIO_GOLD_FLOWER_KEY, ITEM_ARROW_LIGHT, LINK_CVAR("GoldFlower"), "Golden Flower: Light Arrow" },
    { MARIO_SHELL_KEY, ITEM_BEAN, LINK_CVAR("Shell"), "Green Shell: Magic Beans" },
    { MARIO_WING_CAP_KEY, ITEM_FARORES_WIND, LINK_CVAR("WingCap"), "Wing Cap: Farore's Wind" },
    { MARIO_METAL_CAP_KEY, ITEM_DINS_FIRE, LINK_CVAR("MetalCap"), "Metal Cap: Din's Fire" },
#endif
};

const MarioCounterpart* MarioCounterparts_Find(const char* itemKey) {
    for (int32_t index = 0; index < ARRAY_COUNT(kCounterparts); index++) {
        if (strcmp(kCounterparts[index].itemKey, itemKey) == 0) {
            return &kCounterparts[index];
        }
    }
    return NULL;
}

int32_t MarioCounterparts_GetCount(void) {
    return ARRAY_COUNT(kCounterparts);
}

const MarioCounterpart* MarioCounterparts_Get(int32_t index) {
    return &kCounterparts[index];
}
