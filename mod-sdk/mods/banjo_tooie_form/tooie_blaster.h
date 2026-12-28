// Breegull Blaster: the pair holds Kazooie like a gun in first person, drawn from the player's ROM.
#ifndef TOOIE_BLASTER_H
#define TOOIE_BLASTER_H

#include "tooie_host.h"

void TooieBlaster_Register(const SOHModApi* api);
// True while the hands and Kazooie are in view.
bool TooieBlaster_IsShown(void);
// The clip the hands play now (an asset id), for probes.
int32_t TooieBlaster_GetAnimation(void);

#endif
