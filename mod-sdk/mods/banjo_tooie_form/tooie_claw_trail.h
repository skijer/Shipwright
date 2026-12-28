// Claw Clamber Boots in Story Mode: put on facing a hookshot target or a scarecrow, they run a trail up to it.
#ifndef TOOIE_CLAW_TRAIL_H
#define TOOIE_CLAW_TRAIL_H

#include "tooie_host.h"

void TooieClawTrail_Register(const SOHModApi* api);
void TooieClawTrail_Start(PlayState* play, const BtPlayerState* state);
// While a trail runs, Banjo's controller walks him up it.
void TooieClawTrail_ShapeInput(const BtPlayerState* state, BtInput* input);

#endif
