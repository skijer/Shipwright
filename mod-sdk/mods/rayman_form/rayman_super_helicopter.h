// The super helicopter's randomizer item and the height limit OoT needs (rayman2-spike/out/powerups/super_helicopter.md).
// Rayman's body flies it.
#ifndef RAYMAN_SUPER_HELICOPTER_H
#define RAYMAN_SUPER_HELICOPTER_H

#include "rayman_host.h"

// Rayman 2 has no ceiling; capped, the climb stops this high above the last ground Rayman stood on.
#define RAYMAN_SUPER_HELICOPTER_CAP_METRES 12.0f

void RaymanSuperHelicopter_Register(const SOHModApi* api);
void RaymanSuperHelicopter_RegisterMenu(const SOHModApi* api);
bool RaymanSuperHelicopter_IsHeightCapped(void);

#endif
