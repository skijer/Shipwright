#ifndef MARIO_MOVES_H
#define MARIO_MOVES_H

#include <stdbool.h>

#include "mario_host.h"

// What B does in each mode beyond SM64's punches: Galaxy's spin and thrown balls, Odyssey's cap and roll.
void MarioMoves_Update(PlayState* play, Player* player);
// B already did something of its mode, so SM64 must not punch.
bool MarioMoves_IsPunchTaken(void);
void MarioMoves_Reset(void);

#endif
