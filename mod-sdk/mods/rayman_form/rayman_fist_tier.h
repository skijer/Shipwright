#ifndef RAYMAN_FIST_TIER_H
#define RAYMAN_FIST_TIER_H

#include "rayman_host.h"

#define RAYMAN_FIST_TIER_CVAR "gMods.RaymanForm.FistTier"
#define RAYMAN_FIST_TIER_COUNT 3

// Rayman's permanent fist upgrades, each a step of the progressive "Progressive Rayman Fist" item.
typedef enum RaymanFistTier {
    RAYMAN_FIST_TIER_NORMAL = 1,
    RAYMAN_FIST_TIER_CHARGE,
    RAYMAN_FIST_TIER_GOLDEN,
} RaymanFistTier;

extern const char* const kRaymanFistTierNames[RAYMAN_FIST_TIER_COUNT];

void RaymanFistTier_Register(const SOHModApi* api);
// The received tier in a randomizer file; elsewhere the save's, raised by the old menu-wide tier.
RaymanFistTier RaymanFistTier_Get(void);
// The save editor's choice for the loaded file.
void RaymanFistTier_Set(RaymanFistTier tier);
// The tier's RAYMAN_ICON_SIZE square RGBA32 icon painted from the ROM, or NULL until the ROM is in.
const uint8_t* RaymanFistTier_GetIcon(RaymanFistTier tier);
bool RaymanFistTier_CanCharge(void);
// The hit points a fist of the current tier takes off a Rayman 2 enemy.
uint8_t RaymanFistTier_GetPower(bool isCharged);

#endif
