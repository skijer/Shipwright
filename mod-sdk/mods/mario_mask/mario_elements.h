#ifndef MARIO_ELEMENTS_H
#define MARIO_ELEMENTS_H

#include <stdbool.h>

#include "mario_host.h"

// What the elemental rods do beyond their damage, for the fire and ice balls.
void MarioElements_Register(const SOHModApi* api);
void MarioElements_FreezeEnemy(PlayState* play, Actor* struck);
bool MarioElements_MeltRedIce(PlayState* play, const Vec3f* position);
void MarioElements_Update(PlayState* play);
void MarioElements_Reset(void);

#endif
