#ifndef MARIO_CLOUDS_H
#define MARIO_CLOUDS_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_CLOUD_MAX 3

// A solid cloud under Mario while he has any left; they come back once he stands on solid ground.
bool MarioClouds_Place(PlayState* play, Player* player);
void MarioClouds_Update(PlayState* play, Player* player);
void MarioClouds_Draw(PlayState* play, Player* player);
void MarioClouds_Reset(void);

#endif
