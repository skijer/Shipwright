// Rayman's HUD while he is out: his fist on B, his power-ups on their buttons and what A does on the A button.
#ifndef RAYMAN_HUD_H
#define RAYMAN_HUD_H

#include "rayman_host.h"

typedef enum RaymanActionLabel {
    RAYMAN_ACTION_NOTHING,
    RAYMAN_ACTION_JUMP,
    RAYMAN_ACTION_GLIDE,
    RAYMAN_ACTION_FLY,
    RAYMAN_ACTION_LET_GO,
    RAYMAN_ACTION_DROP,
    RAYMAN_ACTION_THROW,
    RAYMAN_ACTION_SWIM_UP,
    RAYMAN_ACTION_CLIMB,
    RAYMAN_ACTION_COUNT,
} RaymanActionLabel;

void RaymanHud_Register(const SOHModApi* api);
// The do-actions the game offers on A that Rayman takes on B instead: talking, opening, checking, grabbing.
bool RaymanHud_IsInteraction(uint16_t doAction);

#endif
