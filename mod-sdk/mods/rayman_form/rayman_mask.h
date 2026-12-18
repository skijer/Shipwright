// Link's mask worn on Rayman's head: Player_Draw would put it on Link's head, which the takeover hides, so Rayman's
// draw fits the same mask to his own head. The Bunny Hood speeds his run as SoH's Bunny Hood setting speeds Link's.
#ifndef RAYMAN_MASK_H
#define RAYMAN_MASK_H

#include "rayman_anim.h"

void RaymanMask_Register(const SOHModApi* api);
// Call from Rayman's draw with the pose drawn this frame; a pose without his head (first person) shows no mask.
void RaymanMask_Draw(PlayState* play, const Player* player, const RaymanPose* pose, Vec3f position, int16_t yaw);
float RaymanMask_GetRunFactor(const Player* player);

#endif
