#ifndef TOOIE_SNOWBALL_ICE_H
#define TOOIE_SNOWBALL_ICE_H

#include "tooie_host.h"

// Water the snowball rolls up to freezes ahead of it into ice it rolls on, as Goron Link's ice and MM's ice arrows
// make floes; the ice melts after a while, and never forms where it is hot enough to melt the snowball.
void TooieSnowballIce_Follow(PlayState* play, const BtPlayerState* state);
uint32_t TooieSnowballIce_CountFloes(void);

#endif
