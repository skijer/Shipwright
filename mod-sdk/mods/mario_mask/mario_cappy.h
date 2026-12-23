#ifndef MARIO_CAPPY_H
#define MARIO_CAPPY_H

#include <stdbool.h>

#include "mario_host.h"

// SM64 draws its loose cap at a quarter, in a world four times the game's.
#define MARIO_CAP_SCALE (0.25f / MARIO_WORLD_SCALE)

typedef enum MarioThrow { MARIO_THROW_FORWARD, MARIO_THROW_UP, MARIO_THROW_DOWN, MARIO_THROW_SPIN } MarioThrow;

// The thrown cap hits what arrows and the Zora boomerangs hit, hovers while its button is held, comes back, and
// launches a Mario who touches it. Thrown again while out, it goes for the nearest enemy instead.
bool MarioCappy_ThrowAs(PlayState* play, Player* player, MarioThrow kind);
bool MarioCappy_Throw(PlayState* play, Player* player);
void MarioCappy_Update(PlayState* play, Player* player);
void MarioCappy_Draw(PlayState* play);
void MarioCappy_Reset(void);

#endif
