// How Rayman reacts to the hit that just landed on him, by its attacker, as Rayman 2 reacts to each hit type.
#ifndef RAYMAN_HURT_H
#define RAYMAN_HURT_H

#include "rayman_host.h"

typedef enum RaymanHurtKind {
    // Hit type 0: A218 on the ground, sliding along the push; A217 in the air, without the slide.
    RAYMAN_HURT_FLINCH,
    // Hit type 2: A188 on the floor, then the flinch without a slide.
    RAYMAN_HURT_KNOCKDOWN,
    // Hit type 1: A229, then A228 in place.
    RAYMAN_HURT_STUN,
    // Hit type 5: no hurt animation; he only turns to the attacker and goes translucent.
    RAYMAN_HURT_BLINK,
} RaymanHurtKind;

typedef struct RaymanHurtReaction {
    RaymanHurtKind kind;
    float pushMetresPerSecond;
} RaymanHurtReaction;

void RaymanHurt_Register(const SOHModApi* api);
// Assumes the player's cylinder has just taken the hit; the attacker is the actor its AC records.
RaymanHurtReaction RaymanHurt_GetReaction(const Player* player);

#endif
