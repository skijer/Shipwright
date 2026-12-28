#ifndef TOOIE_ATTACKS_H
#define TOOIE_ATTACKS_H

#include "tooie_host.h"

// What Banjo's moves and transformations do to Hyrule: libbt's hit spheres as one collider of the player's own.
void TooieAttacks_Register(const SOHModApi* api);
// Once per frame after Banjo stepped, with that step's hit spheres (bt_banjo_get_hit_spheres).
void TooieAttacks_Update(PlayState* play, const BtHitSphere* spheres, uint32_t count, const BtPlayerState* state);
// Nothing in Hyrule hurts a form without honeycombs to lose (the van, Golden Goliath, the daddy T-Rex) nor a state
// Banjo-Tooie makes hit-proof, such as Wonderwing.
bool TooieAttacks_IsInvulnerable(const BtBanjo* banjo, const BtPlayerState* state);
// The hit types that struck something since the last call, as TooieAttacks_GetHitBit bits.
uint64_t TooieAttacks_TakeLandedHitTypes(void);
uint64_t TooieAttacks_GetHitBit(int32_t hitType);
bool TooieAttacks_IsGoliath(void);
// True while a kick or stomp of his lands and for the few frames the game takes to answer it.
bool TooieAttacks_IsGoliathStriking(void);
void TooieAttacks_Clear(void);

#endif
