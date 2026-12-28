// Rayman's floating parts carried by Link's animated limbs, for the moves the game makes Link do (his items, doors,
// chests, the item held up, talking, dying, cutscenes): torso on Link's upper body and head on his head at Rayman's
// own height; gloves and shoes 1:1 on Link's hands and feet, at Rayman's own size (gloves smaller in first person).
#ifndef RAYMAN_RETARGET_H
#define RAYMAN_RETARGET_H

#include "rayman_anim.h"

// Assumes Link's action func has animated his joint table this frame (call it from the draw).
bool RaymanRetarget_BuildPose(PlayState* play, Player* player, RaymanPose* pose);
// The same for another player's Link: his gloves take their fits at once, and the local ones keep theirs.
bool RaymanRetarget_BuildPeerPose(PlayState* play, Player* player, RaymanPose* pose);
// Where the origin of Link's hand or foot sits in the frame of the glove or shoe `object` covering it (Rayman 2
// metres); zero for any other object.
Vec3f RaymanRetarget_GetLinkLimbInPart(int16_t object);

#endif
