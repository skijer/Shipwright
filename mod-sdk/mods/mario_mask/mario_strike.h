#ifndef MARIO_STRIKE_H
#define MARIO_STRIKE_H

#include <stdbool.h>

#include "mario_host.h"

// Majora's Mask looks damage up by the highest of `damageFlags`.
typedef struct MarioBlow {
    uint32_t damageFlags;
    uint8_t damage;
    int16_t radius;
    int16_t height;
} MarioBlow;

typedef struct MarioStrike {
    ColliderCylinder collider;
} MarioStrike;

// Hits around `position` this frame.
void MarioStrike_Set(PlayState* play, Player* player, MarioStrike* strike, const MarioBlow* blow, Vec3f position);
bool MarioStrike_HasConnected(const MarioStrike* strike);
// Forgets a connected hit that a new attack must not inherit.
void MarioStrike_Clear(MarioStrike* strike);

#endif
