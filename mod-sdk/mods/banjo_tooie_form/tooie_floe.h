#ifndef TOOIE_FLOE_H
#define TOOIE_FLOE_H

#include "tooie_host.h"

// A flat slab of floor the form owns, as an actor of its own with a dynapoly top: the snowball's ice on water, which
// melts on its own, or the termite's hidden foothold up a wall, which its climb moves and removes.
typedef enum TooieFloeKind {
    TOOIE_FLOE_ICE,
    TOOIE_FLOE_FOOTHOLD,
} TooieFloeKind;

void TooieFloe_Register(const SOHModApi* api);
// top is the middle of the slab's walking surface. NULL when the actor cannot spawn.
Actor* TooieFloe_Spawn(PlayState* play, Vec3f top, TooieFloeKind kind);
// The half width of a slab's square top, game units.
float TooieFloe_GetHalfSide(TooieFloeKind kind);

#endif
