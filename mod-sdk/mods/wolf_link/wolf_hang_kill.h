#ifndef WOLF_HANG_KILL_H
#define WOLF_HANG_KILL_H

// The user's mash rule for the large hang-bite targets: OoT's Lizalfos, Dinolfos and Stalfos, MM's Dinofos and
// Garos, die through their own death.
#include "wolf_internal.h"

bool IsHangKillTarget(const Actor* enemy);
void KillHungEnemy(PlayState* play, Actor* enemy);

#endif
