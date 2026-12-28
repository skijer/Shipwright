#ifndef TOOIE_INTANGIBLE_H
#define TOOIE_INTANGIBLE_H

#include "tooie_host.h"

// Wonderwing's golden body: no enemy, boss, projectile or hazard hurts, grabs, freezes, burns, shocks, throws or pushes
// Banjo, and he walks through enemies. People, doors, chests and scenery stay solid, and a fall into a void still
// counts.
void TooieIntangible_Register(const SOHModApi* api);
// Once per frame after Banjo stepped.
void TooieIntangible_Set(bool isIntangible);
bool TooieIntangible_IsOn(void);
bool TooieIntangible_IsPassable(const Actor* actor);

#endif
