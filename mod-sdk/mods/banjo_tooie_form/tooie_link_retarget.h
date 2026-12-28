// Link's animated body on Banjo-Tooie's skeletons (the pair's, Banjo's and Mumbo's): every limb bone takes the world
// turn of Link's matching limb, at the character's own lengths, the feet on Link's floor and the hands on what Link
// reaches for. Kazooie, the backpack and the fingers keep riding their parents as in the character's own idle.
#ifndef TOOIE_LINK_RETARGET_H
#define TOOIE_LINK_RETARGET_H

#include "tooie_host.h"

bool TooieLinkRetarget_IsSupported(const BtBanjo* banjo);
// Leaves `banjo` wearing the pose. Assumes Link's action func has animated his joint table this frame.
bool TooieLinkRetarget_Pose(PlayState* play, Player* player, BtBanjo* banjo);
#endif
