#ifndef MARIO_FIREBALLS_H
#define MARIO_FIREBALLS_H

#include <stdbool.h>

#include "mario_host.h"

typedef enum MarioFlower { MARIO_FLOWER_FIRE, MARIO_FLOWER_ICE, MARIO_FLOWER_GOLD, MARIO_FLOWER_COUNT } MarioFlower;

// A bouncing ball that hits like the flower's elemental arrow. Only so many fly at once.
bool MarioFireballs_Throw(PlayState* play, Player* player, MarioFlower flower);
// Four at once: ahead, behind and to both sides.
void MarioFireballs_ThrowCross(PlayState* play, Player* player, MarioFlower flower);
void MarioFireballs_Update(PlayState* play);
void MarioFireballs_Draw(PlayState* play);
void MarioFireballs_Reset(void);

#endif
