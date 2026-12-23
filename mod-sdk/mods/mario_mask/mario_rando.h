#ifndef MARIO_RANDO_H
#define MARIO_RANDO_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_SHUFFLE_MASK "mario_mask.shuffle_mask"
#define MARIO_SHUFFLE_ITEMS "mario_mask.shuffle_items"
#define MARIO_SHUFFLE_PUNCH "mario_mask.shuffle_punch"
#define MARIO_SHUFFLE_CROUCH "mario_mask.shuffle_crouch"

bool MarioRando_IsShuffled(const char* option);
void MarioRando_RegisterOptions(const SOHModApi* api);
void MarioRando_RegisterMenuLink(const SOHModApi* api);

#endif
