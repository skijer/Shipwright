// Custom equipment drawn from a pack look: pak_loader lets the player pick a ModLoader64 piece or body for a custom
// sword, shield, tunic or boots in Mods > Equipment, and draws it in the vanilla item's place while it is worn.
// Call only while drawing: the service is looked up once, after every mod has published its own.
#ifndef Z64ITEMS_Z64EQUIPLOOK_H
#define Z64ITEMS_Z64EQUIPLOOK_H

#include <stdbool.h>

#include "soh/ModApi/ModApi.h"

#define Z64EQUIPLOOK_SERVICE "nei.pak_loader.equip_look.v1"

typedef bool (*Z64EquipLookShownFunc)(const char* equipKey);

// While true the mod skips its own model and leaves the vanilla hand, sheath and feet lists to pak_loader.
static inline bool Z64EquipLook_IsShown(const SOHModApi* api, const char* equipKey) {
    static bool isLookedUp;
    static Z64EquipLookShownFunc isShown;
    if (!isLookedUp) {
        isLookedUp = true;
        isShown =
            SOH_MOD_API_HAS(api, FindService) ? (Z64EquipLookShownFunc)api->FindService(Z64EQUIPLOOK_SERVICE) : NULL;
    }
    return isShown != NULL && isShown(equipKey);
}

#endif
