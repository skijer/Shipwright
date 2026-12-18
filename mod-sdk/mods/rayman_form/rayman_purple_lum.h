// The purple lum, thrown Wirebug-style: D-Right throws a lum the way the stick aims and zips Rayman toward it; held,
// he swings from it with Rayman 2's measured pendulum (rayman2-spike/out/powerups/purple_lum_grab.md).
#ifndef RAYMAN_PURPLE_LUM_H
#define RAYMAN_PURPLE_LUM_H

#include "rayman_powerups.h"

void RaymanPurpleLum_Register(const SOHModApi* api);
bool RaymanPurpleLum_Watch(const RaymanPowerupContext* context);
// Costs magic; refused in a spot with no room to zip.
bool RaymanPurpleLum_Throw(const RaymanPowerupContext* context);
bool RaymanPurpleLum_CanThrow(const RaymanPowerupContext* context);
bool RaymanPurpleLum_PaintIcon(uint8_t* icon);

#endif
