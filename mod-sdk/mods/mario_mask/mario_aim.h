#ifndef MARIO_AIM_H
#define MARIO_AIM_H

#include <stdbool.h>

#include "mario_host.h"

// Over-the-shoulder aiming turned by the game's own bow aim, so its inversion, sensitivity, right stick and gyro
// settings all apply.
void MarioAim_Register(const SOHModApi* api);
void MarioAim_Start(Player* player);
void MarioAim_Stop(void);
bool MarioAim_IsOn(void);
// How far down he aims, level when he does not.
int16_t MarioAim_GetPitch(void);
// Every frame, aiming or not: the camera eases in and out.
void MarioAim_Update(PlayState* play, Player* player);
// Where the middle of the view points at.
Vec3f MarioAim_GetTarget(PlayState* play);
void MarioAim_DrawReticle(PlayState* play);
void MarioAim_Reset(void);

#endif
