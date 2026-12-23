#ifndef MARIO_SPRAY_H
#define MARIO_SPRAY_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_SPRAY_JET_MAX 2

// Adds a drop to jet `jet`: drops added on successive frames draw as one stream. Harmful ones hit like the slingshot.
void MarioSpray_Emit(PlayState* play, Player* player, int32_t jet, Vec3f position, Vec3f velocity, bool isHarmful);
void MarioSpray_Update(PlayState* play);
void MarioSpray_Draw(PlayState* play);
void MarioSpray_Reset(void);

#endif
