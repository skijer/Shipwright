#ifndef TOOIE_TREX_STOMP_H
#define TOOIE_TREX_STOMP_H

#include "tooie_host.h"

// The daddy T-Rex's footfalls, which shake Terrydactyland: in Hyrule each step and landing pounds like the Megaton
// Hammer under its foot, breaking brown boulders and rocks, and stuns what stands around as a Deku Nut does.
void TooieTrexStomp_Follow(const BtPlayerState* state);
uint32_t TooieTrexStomp_AppendHitSpheres(const BtPlayerState* state, BtHitSphere* spheres, uint32_t capacity);

#endif
