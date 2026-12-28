#ifndef TOOIE_TAXI_H
#define TOOIE_TAXI_H

#include "tooie_host.h"

// Banjo alone's Taxi Pack in Hyrule: it scoops up what Link could carry and the small enemies, keeps it asleep through
// rooms, jumps and fights, and tips it out where Banjo likes.
void TooieTaxi_Register(const SOHModApi* api);
// Once per frame after Banjo stepped.
void TooieTaxi_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state);
// Puts the passenger down at Link's feet: the form is leaving, or somebody else than Banjo alone plays.
void TooieTaxi_PutDown(PlayState* play);
const Actor* TooieTaxi_GetPassenger(void);
// Banjo has his backpack off (Taxi, Sack, Shack or Snooze Pack): B is the pack's, not Link's to lift or talk with.
bool TooieTaxi_IsPackInUse(void);

#endif
