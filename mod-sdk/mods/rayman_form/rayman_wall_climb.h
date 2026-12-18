// Rayman 2's wall climb ("varappe", rayman2-spike/out/powerups/wall_climb.md) on the walls OoT marks climbable:
// vines, fences and ladders. Without the power-up the game's own ladder climb takes Rayman up instead.
#ifndef RAYMAN_WALL_CLIMB_H
#define RAYMAN_WALL_CLIMB_H

#include "rayman_powerups.h"

void RaymanWallClimb_Register(const SOHModApi* api);
bool RaymanWallClimb_Watch(const RaymanPowerupContext* context);
// The form's override of Link's wall action: blocks his ladder climb where Rayman climbs on his own.
int32_t RaymanWallClimb_ClaimWall(PlayState* play, Player* player);

#endif
