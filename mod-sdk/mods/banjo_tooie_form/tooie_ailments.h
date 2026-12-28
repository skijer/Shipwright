#ifndef TOOIE_AILMENTS_H
#define TOOIE_AILMENTS_H

#include "tooie_host.h"

// Ice, electric shocks and an enemy's grab hold Banjo as they hold Link: Link's own action runs, struggle included,
// and Banjo is posed after it.
void TooieAilments_Register(const SOHModApi* api);
void TooieAilments_Reset(void);
bool TooieAilments_IsHeld(const Player* player);
// Each update he is held.
void TooieAilments_Hold(PlayState* play, const Player* player);
// Each update he is not: ends a thaw's leftovers on Link and knocks Banjo back from hits that cost no health.
void TooieAilments_React(PlayState* play, Player* player);
void TooieAilments_Thaw(PlayState* play, Player* player);
void TooieAilments_Draw(PlayState* play, const Player* player);

#endif
