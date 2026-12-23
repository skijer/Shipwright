#ifndef MARIO_STORY_H
#define MARIO_STORY_H

#include <stdbool.h>

#include "mario_host.h"

// Links that give each Mario item along with an item of the game, switched from the menu.
void MarioStory_Register(const SOHModApi* api);
void MarioStory_Update(PlayState* play);
bool MarioStory_IsLinked(const char* itemKey);

#endif
