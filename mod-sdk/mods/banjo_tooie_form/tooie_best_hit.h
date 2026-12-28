#ifndef TOOIE_BEST_HIT_H
#define TOOIE_BEST_HIT_H

#include "tooie_host.h"

// Wonderwing hurts whatever some weapon hurts, but the game's damage tables read a single type of hit: each target it
// touches is struck with the type that hurts it most, from a collider of its own.

// The damage flags of a sphere that overlaps every target, whatever type of hit it takes.
#define TOOIE_BEST_HIT_ALL_FLAGS 0xFFFFFFFF
// Strikes the target with one sphere; attacker is the actor the hits come from. False when no type reached it.
bool TooieBestHit_Strike(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target);

#endif
