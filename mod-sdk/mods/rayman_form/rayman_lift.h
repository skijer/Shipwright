// OoT's liftables in Rayman's hands. Pots, small rocks, bushes, bomb flowers, bombs, crates and Cuccos: the game's
// lift (button, strength) starts it, then Rayman carries them the Rayman 2 way (rayman_carry.c). Silver rocks, the
// golden gauntlets pillar and Ruto stay Link's own moves, retargeted, with the object between Rayman's hands.
#ifndef RAYMAN_LIFT_H
#define RAYMAN_LIFT_H

#include "rayman_anim.h"

void RaymanLift_Register(const SOHModApi* api);
// From the draw: remembers where the hands are, and puts an object Link's own carry holds between them.
void RaymanLift_PlaceHeldActor(Player* player, const RaymanPose* pose, int16_t yaw);

#endif
