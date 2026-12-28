#ifndef TOOIE_PLATFORMS_H
#define TOOIE_PLATFORMS_H

#include "tooie_host.h"

// The moving platform (a BgActor's bgId) a libbt player stood on after its last step, or BGCHECK_SCENE.
typedef struct TooieRider {
    int32_t platformBgId;
} TooieRider;

void TooiePlatforms_Forget(TooieRider* rider);
// Moves and turns the player with its platform as the game carries actors, before libbt steps it.
void TooiePlatforms_Carry(PlayState* play, BtBanjo* banjo, const TooieRider* rider);
// Remembers the platform under a player that libbt has just stepped.
void TooiePlatforms_Board(PlayState* play, TooieRider* rider, const BtPlayerState* state);

#endif
