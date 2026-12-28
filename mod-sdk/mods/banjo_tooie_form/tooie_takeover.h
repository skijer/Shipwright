#ifndef TOOIE_TAKEOVER_H
#define TOOIE_TAKEOVER_H

#include "tooie_host.h"

// What keeps the game from taking Link back for good while Banjo moves him: its own hangs and climbs stay off,
// and a suspension nothing in the game explains hands the controller back to Banjo.
void TooieTakeover_Register(const SOHModApi* api);
void TooieTakeover_Update(PlayState* play, Player* player);
int32_t TooieTakeover_RunWallAction(PlayState* play, Player* player);
int32_t TooieTakeover_BlockLedge(PlayState* play, Player* player);

#endif
