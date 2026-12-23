#ifndef MARIO_AILMENTS_H
#define MARIO_AILMENTS_H

#include <stdbool.h>

#include "mario_host.h"

// What the game does to Link reaches Mario: hits and their force, fire, ice, shocks, grabs and long falls.
void MarioAilments_Register(const SOHModApi* api);
void MarioAilments_Reset(void);
// Frozen, shocked or in an enemy's grip: Link's own action runs, so it lasts and hurts as long as it does for him.
bool MarioAilments_IsHeld(const Player* player);
// Inside the ice he keeps the pose the cold caught him in.
bool MarioAilments_IsInIce(const Player* player);
// While held, instead of Mario's own frame.
void MarioAilments_Hold(const Player* player);
// Before Mario's ticks: his answer to what has just hit Link.
void MarioAilments_React(PlayState* play, Player* player);
// After them: a fall too long for SM64 costs what it costs Link.
void MarioAilments_ChargeFall(PlayState* play, Player* player);
void MarioAilments_Draw(PlayState* play, Player* player);

#endif
