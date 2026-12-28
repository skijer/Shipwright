#ifndef TOOIE_LAVA_H
#define TOOIE_LAVA_H

#include "tooie_host.h"

// Banjo hopping in his Sack Pack, or anyone in Wading Boots, crosses burning floors unhurt, as Tooie's hazards.
void TooieLava_Register(const SOHModApi* api);
// Floor types 2 and 3, which burn Link (func_80838144); the lava's void floors are not among them.
bool TooieLava_IsOnHotFloor(PlayState* play, const Player* player);
bool TooieLava_IsLava(PlayState* play, CollisionPoly* poly, s32 bgId);

#endif
