#ifndef TOOIE_DROPS_NOTE_H
#define TOOIE_DROPS_NOTE_H

#include "tooie_host.h"

// Banjo-Kazooie's own music note standing on `foot` (game units), turning as it does there; at scale 1 it is as tall
// as Banjo-Tooie's note. False, with nothing drawn, without the Banjo-Kazooie ROM.
bool TooieDropsNote_Draw(PlayState* play, Vec3f foot, float scale);

#endif
