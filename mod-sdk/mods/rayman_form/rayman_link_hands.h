// What Link's hands hold (bow, hookshot and its chain, hammer, boomerang, ocarina, bottle, Deku Stick, a nocked arrow,
// a lifted bomb) drawn by his own Player_Draw on Rayman: all of Link hidden but those items, his hands, head and feet
// moved onto Rayman's. His limb callbacks then place the stick's hit, the arrow and the held actor at Rayman's hands.
#ifndef RAYMAN_LINK_HANDS_H
#define RAYMAN_LINK_HANDS_H

#include "rayman_anim.h"

void RaymanLinkHands_Register(const SOHModApi* api);
// Call from Rayman's draw with the pose he shows this frame, before RaymanLinkHands_DrawLinkItems.
void RaymanLinkHands_Place(const RaymanPose* pose, Vec3f position, int16_t yaw);
// Runs Link's own draw inside Rayman's, which takes the place of Player_Draw; Actor_Draw's matrix is still current.
void RaymanLinkHands_DrawLinkItems(PlayState* play, Player* player);

#endif
