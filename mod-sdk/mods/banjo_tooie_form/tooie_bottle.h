#ifndef TOOIE_BOTTLE_H
#define TOOIE_BOTTLE_H

#include "tooie_host.h"

// Link's bottle swing never runs during the takeover: Banjo scoops what stands in his reach at once. False when
// nothing there goes in a bottle.
bool TooieBottle_Catch(PlayState* play, Player* player, int32_t button);

#endif
