// Rayman 2's life upgrade (rayman2-spike/out/powerups/life_upgrade.md) as a randomizer item: a renamed Heart Container
// with the cage icon, kept out of the pool unless its option puts it in.
#ifndef RAYMAN_LIFE_UPGRADE_H
#define RAYMAN_LIFE_UPGRADE_H

#include "rayman_powerups.h"

void RaymanLifeUpgrade_Register(const SOHModApi* api);
// In gameplay, below OoT's twenty hearts.
bool RaymanLifeUpgrade_CanGive(void);
// One more heart and full health, as a freed cage gives.
void RaymanLifeUpgrade_Give(void);

#endif
