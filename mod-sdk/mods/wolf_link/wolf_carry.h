// Push blocks and mouth carry: the entry points the Player integration and the joint sampler call.
#ifndef WOLF_CARRY_H
#define WOLF_CARRY_H

#include "wolf_internal.h"

// Called from the wolf's action func before vanilla interactions run: the wolf keeps carry offers and push walls.
void ClaimWolfCarryTargets(PlayState* play, Player* player);
// TP's UPPER_2 grab pose: holds the neck and head on the pickup pose while the body walks with the item.
void PoseWolfCarryJoint(u32 bone, WolfJointPose* pose);

#endif
