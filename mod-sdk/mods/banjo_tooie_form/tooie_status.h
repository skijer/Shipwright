#ifndef TOOIE_STATUS_H
#define TOOIE_STATUS_H

#include "tooie_host.h"

// Burning, ice, shock, a grab, hot floors and icy water cost Banjo once per exposure; drowning is not one of them:
// as in Tooie it costs a honeycomb every two seconds until he surfaces or dies. Also ends the takeover's hit state.
void TooieStatus_Register(const SOHModApi* api);

// Whether a honeycomb libbt took this step is charged: false for icy water that already cost one this exposure.
// A charged one starts the exposure.
bool TooieStatus_ShouldChargeBanjoDamage(PlayState* play, const Player* player);

// Icy water that already cost its honeycomb is handed to libbt as plain water, so it stops hurting Banjo.
bool TooieStatus_IsIcyWaterSpent(void);

#endif
