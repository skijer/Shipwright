// Link's limbs as Player_Draw would place them, read without drawing him: the takeover skips Player_Draw.
#ifndef TOOIE_LINK_SKELETON_H
#define TOOIE_LINK_SKELETON_H

#include "tooie_host.h"

// Indexed by PLAYER_LIMB_*, in game units around Link's feet and facing (+z ahead, +x to his left), Link's scale in.
typedef struct TooieLinkLimbs {
    MtxF limb[PLAYER_LIMB_MAX];
} TooieLinkLimbs;

// Link this frame, from the joint table his action func just animated (call it from the draw), his legs planted on
// the floor as Player_Draw plants them.
bool TooieLinkSkeleton_GetCurrent(PlayState* play, Player* player, TooieLinkLimbs* limbs);
// Link standing at rest (frame 0 of his idle) in his current body.
bool TooieLinkSkeleton_GetRest(Player* player, TooieLinkLimbs* limbs);
// The face Link's animation asks for: eyes in the low nibble, mouth in the next, 0 for his own blinking.
uint16_t TooieLinkSkeleton_GetFace(const Player* player);

// Heights over Link's own feet: a foot's sole, and the lowest point of everything else of him.
float TooieLinkSkeleton_GetSoleHeight(const TooieLinkLimbs* limbs, int32_t footLimb);
float TooieLinkSkeleton_GetBodyHeight(const TooieLinkLimbs* limbs);

#endif
