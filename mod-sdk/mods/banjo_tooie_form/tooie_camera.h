#ifndef TOOIE_CAMERA_H
#define TOOIE_CAMERA_H

#include "tooie_host.h"

// Far above or below the game camera's look target (Springy Step jumps, shock springs, long falls), the view moves
// with Banjo the way Banjo-Tooie's camera follows big vertical moves, and settles back once the game's catches up.
// Under water it swims behind him as Banjo-Tooie's does.
void TooieCamera_Register(const SOHModApi* api);
float TooieCamera_GetLift(void);

#endif
