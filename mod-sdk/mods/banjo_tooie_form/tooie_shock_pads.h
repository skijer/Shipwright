// Every patch of OoT's soft soil is a Banjo-Kazooie Shock Spring Jump pad while Banjo plays, whatever the moveset; it
// shows faded while its jump is not learned.
#ifndef TOOIE_SHOCK_PADS_H
#define TOOIE_SHOCK_PADS_H

#include "tooie_host.h"

void TooieShockPads_Register(const SOHModApi* api);
// Before Banjo's step: his next jump off a pad he stands on springs.
void TooieShockPads_Arm(BtBanjo* banjo, const BtPlayerState* state);
bool TooieShockPads_ReadPosition(uint32_t index, Vec3f* outPosition);

#endif
