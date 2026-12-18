// The game's close-up of the player (an item held up, the ocarina, a drink) framed on Rayman, and the item he gets
// held between his hands as Link holds it.
#ifndef RAYMAN_ITEM_GET_H
#define RAYMAN_ITEM_GET_H

#include "rayman_anim.h"

void RaymanItemGet_Register(const SOHModApi* api);
void RaymanItemGet_PullCloseUpBack(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up);
// Player_Draw draws it for Link, and the takeover skips Player_Draw.
void RaymanItemGet_DrawHeldItem(PlayState* play, Player* player, const RaymanPose* pose, int16_t yaw);

#endif
