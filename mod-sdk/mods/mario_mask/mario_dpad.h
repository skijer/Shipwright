#ifndef MARIO_DPAD_H
#define MARIO_DPAD_H

#include <stdbool.h>

#include "mario_hud.h"
#include "mario_modes.h"

// What each direction of the D-pad holds in a mode, shown beside it with its charge.
typedef struct MarioDPadSlot {
    const char* name;
    // The item that unlocks it.
    const char* itemKey;
    MarioIcon icon;
} MarioDPadSlot;

typedef enum MarioDPadDirection {
    MARIO_DPAD_UP,
    MARIO_DPAD_LEFT,
    MARIO_DPAD_DOWN,
    MARIO_DPAD_RIGHT,
    MARIO_DPAD_COUNT
} MarioDPadDirection;

void MarioDPad_Register(const SOHModApi* api);
// False when the mode leaves the D-pad to the game's items.
bool MarioDPad_IsTaken(MarioMode mode);
const MarioDPadSlot* MarioDPad_GetSlot(MarioMode mode, MarioDPadDirection direction);
void MarioDPad_Update(PlayState* play, Player* player);

#endif
