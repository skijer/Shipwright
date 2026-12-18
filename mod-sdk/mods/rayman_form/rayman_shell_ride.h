// Rayman's rideable shell (Rodeo_40 family 23), summoned at will: the ground ride of
// rayman2-spike/out/enemies/shell_riding.md, with a bomb-like blast that opens OoT's bombable walls.
#ifndef RAYMAN_SHELL_RIDE_H
#define RAYMAN_SHELL_RIDE_H

#include "rayman_powerups.h"

void RaymanShellRide_Register(const SOHModApi* api);
// The Shell power-up: a resting shell in front of Rayman, while he stands on the ground and has none out.
bool RaymanShellRide_Summon(const RaymanPowerupContext* context);
bool RaymanShellRide_PaintIcon(uint8_t* icon);
// Mounts a resting shell, or a riderless one again, that Rayman touches.
bool RaymanShellRide_TryMount(PlayState* play, Player* player);
// Where the ridden shell carries Rayman; false once he rides none. Rayman calls it every frame he rides.
bool RaymanShellRide_GetSeat(PlayState* play, Vec3f* position, int16_t* yaw);
// A jumps off a running shell, which runs on alone; false while it is not running yet.
bool RaymanShellRide_JumpOff(PlayState* play);
// Rayman was hit while riding: the shell blows up under him without hurting him again.
void RaymanShellRide_ExplodeUnderRider(PlayState* play);

#endif
