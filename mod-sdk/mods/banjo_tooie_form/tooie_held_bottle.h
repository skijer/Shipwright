#ifndef TOOIE_HELD_BOTTLE_H
#define TOOIE_HELD_BOTTLE_H

#include "tooie_host.h"

// The textbox of a fairy, fish, bug or blue fire just scooped into a bottle (tooie_bottle.c) is up.
bool TooieHeldBottle_IsShowingCatch(PlayState* play);
// The game's own bottle in Banjo's left paw where Link's hand would hold it, or between his raised paws with a catch;
// the takeover skips Player_Draw, which draws it.
void TooieHeldBottle_Draw(PlayState* play, Player* player, const BtBanjo* banjo);

#endif
