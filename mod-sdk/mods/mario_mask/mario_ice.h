#ifndef MARIO_ICE_H
#define MARIO_ICE_H

#include <stdbool.h>

#include "mario_host.h"

// Lays a tile where the way from `previous` to `current` breaks the water, and tells the height to skip off.
bool MarioIce_LayOnWater(PlayState* play, const Vec3f* previous, const Vec3f* current, float* top);
// Whether that way comes down on a tile already there.
bool MarioIce_Lands(const Vec3f* previous, const Vec3f* current, float* top);
// Small chips thrown out from one point.
void MarioIce_Scatter(PlayState* play, Vec3f position);
void MarioIce_Update(void);
void MarioIce_Draw(PlayState* play);
void MarioIce_Reset(void);

#endif
