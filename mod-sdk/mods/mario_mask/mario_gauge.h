#ifndef MARIO_GAUGE_H
#define MARIO_GAUGE_H

#include "mario_hud.h"

// Sunshine's water gauge: a glass prism filled to `water` (0 to 1) with the worn nozzle on top; `nozzle` may be
// MARIO_ICON_NONE. It takes a MARIO_GAUGE_WIDTH by MARIO_GAUGE_HEIGHT box from `left` and `top`.
#define MARIO_GAUGE_WIDTH 34
#define MARIO_GAUGE_HEIGHT 58

void MarioGauge_Draw(Gfx** gfx, int32_t left, int32_t top, MarioIcon nozzle, float water);

#endif
