// setMidnaBindEffect (f_op_actor_enemy.h): Midna's hair wrapping every enemy locked inside her dome.
#ifndef WOLF_BIND_H
#define WOLF_BIND_H

#include "functions.h"
#include "macros.h"
#include "variables.h"

// daMidna_c::getMtxHairTop reached 100 along hair_5, where the bind beam ends; false while she is not drawn.
bool GetMidnaHairTop(Vec3f* out);
// Assumes Midna is posed this frame: follows the wolf's locks, then draws their hair, beams and sparks.
void WolfBind_Draw(PlayState* play);

#endif
