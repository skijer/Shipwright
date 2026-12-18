// The randomizer item of a power-up that has no model of its own: its ROM-painted icon, shown on a billboard.
#ifndef RAYMAN_POWERUP_ITEM_H
#define RAYMAN_POWERUP_ITEM_H

#include "rayman_powerups.h"

typedef struct RaymanPowerupItem {
    RaymanPowerupId id;
    // "__OTR__" plus the icon resource, aligned as the game's textures are.
    const char* iconTexture;
    const char* getItemText;
    void (*draw)(PlayState* play, GetItemEntry* entry);
    // NULL for a power-up, which the item's owned flag grants.
    SOHCustomItemStateFunc onReceive;
} RaymanPowerupItem;

void RaymanPowerupItem_Register(const SOHModApi* api, const RaymanPowerupItem* item);

#endif
