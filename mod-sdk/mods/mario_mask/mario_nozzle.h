#ifndef MARIO_NOZZLE_H
#define MARIO_NOZZLE_H

#include <stdbool.h>

#include "mario_gear.h"

void MarioNozzle_Register(const SOHModApi* api);
// Puts that nozzle on; the worn one again takes the pump off.
void MarioNozzle_Wear(MarioNozzle nozzle);
MarioNozzle MarioNozzle_GetWorn(void);
// 0 to 1.
float MarioNozzle_GetWater(void);
// While he aims Mario stands still and the stick turns the shot.
bool MarioNozzle_IsAiming(void);
void MarioNozzle_Update(PlayState* play, Player* player);
void MarioNozzle_Draw(PlayState* play, Player* player);
void MarioNozzle_Reset(void);

#endif
