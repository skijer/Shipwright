// Enemy behaviour trace for rayman_tester runs: one line per event, stamped with the gameplay frame, written next to
// the tester log. Silent in normal play.
#ifndef RAYMAN_ENEMY_TRACE_H
#define RAYMAN_ENEMY_TRACE_H

#include "rayman_host.h"

void RaymanEnemyTrace_Log(PlayState* play, const char* format, ...);

#endif
