#ifndef MARIO_ATTACKS_H
#define MARIO_ATTACKS_H

#include <stdbool.h>

#include "mario_host.h"

// What Mario's own moves do to the game's actors: punches, kicks, dives, slides, pounds, and jumping on enemies.
void MarioAttacks_Update(PlayState* play, Player* player);
void MarioAttacks_Reset(void);

#endif
