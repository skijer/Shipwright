#ifndef MARIO_MODES_H
#define MARIO_MODES_H

#include <stdint.h>

#include "mario_icons.h"

typedef enum MarioMode {
    MARIO_MODE_SM64,
    MARIO_MODE_SUNSHINE,
    MARIO_MODE_GALAXY,
    MARIO_MODE_ODYSSEY,
    MARIO_MODE_COUNT
} MarioMode;

#define MARIO_MODE_LINE_MAX 9

typedef struct MarioModeInfo {
    const char* name;
    // NULL past the last one.
    const char* moves[MARIO_MODE_LINE_MAX];
    MarioIcon icon;
} MarioModeInfo;

// Kept between sessions; what the last mode had out is put away by whoever owns it.
MarioMode MarioModes_Get(void);
void MarioModes_Set(MarioMode mode);
// To another one while playing: what the old one had on comes off.
void MarioModes_Switch(MarioMode mode);
const MarioModeInfo* MarioModes_GetInfo(MarioMode mode);

#endif
