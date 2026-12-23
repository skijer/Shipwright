#ifndef MARIO_COUNTERPARTS_H
#define MARIO_COUNTERPARTS_H

#include <stdint.h>

#include "mario_host.h"

// The item of the game a Mario item can arrive with. Those without one come with the mask.
typedef struct MarioCounterpart {
    const char* itemKey;
    uint8_t linkItem;
    const char* linkCvar;
    const char* linkLabel;
} MarioCounterpart;

const MarioCounterpart* MarioCounterparts_Find(const char* itemKey);
int32_t MarioCounterparts_GetCount(void);
const MarioCounterpart* MarioCounterparts_Get(int32_t index);

#endif
