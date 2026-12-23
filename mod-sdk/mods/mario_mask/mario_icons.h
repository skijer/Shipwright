#ifndef MARIO_ICONS_H
#define MARIO_ICONS_H

#include <stdint.h>

#define MARIO_ICON_SIZE 32

typedef enum MarioIcon {
    MARIO_ICON_NONE,
    MARIO_ICON_SHELL,
    MARIO_ICON_WING_CAP,
    MARIO_ICON_METAL_CAP,
    MARIO_ICON_VANISH_CAP,
    MARIO_ICON_SQUIRT,
    MARIO_ICON_HOVER,
    MARIO_ICON_ROCKET,
    MARIO_ICON_TURBO,
    MARIO_ICON_FIRE_FLOWER,
    MARIO_ICON_ICE_FLOWER,
    MARIO_ICON_GOLD_FLOWER,
    MARIO_ICON_CLOUD_FLOWER,
    MARIO_ICON_MODE_SM64,
    MARIO_ICON_MODE_SUNSHINE,
    MARIO_ICON_MODE_GALAXY,
    MARIO_ICON_MODE_ODYSSEY,
    MARIO_ICON_LINK,
    MARIO_ICON_COUNT
} MarioIcon;

// RGBA32, MARIO_ICON_SIZE square: a texture of the mod, or a render of the model made once. NULL without the ROM
// for the models that come from it.
const void* MarioIcons_Get(MarioIcon icon);

#endif
