#ifndef MARIO_SOUNDS_H
#define MARIO_SOUNDS_H

#include "libsm64/libsm64.h"

// SM64's own effects, packed as its audio_defines.h does; every one plays once. A sound of the game's magic would loop.
#define MARIO_SOUND(bank, flags, id, priority) \
    ((int32_t)(((uint32_t)(bank) << 28) | ((flags) << 24) | ((id) << 16) | ((priority) << 8) | 0x81))
// His landing on ice.
#define MARIO_SOUND_ICE_TILE MARIO_SOUND(0, 4, 0x0E, 0x80)
#define MARIO_SOUND_SPIN MARIO_SOUND(0, 4, 0x37, 0x80)
#define MARIO_SOUND_THROW MARIO_SOUND(0, 4, 0x35, 0x80)
#define MARIO_SOUND_LAUNCH MARIO_SOUND(0, 4, 0x56, 0x80)
#define MARIO_SOUND_ATTACKED MARIO_SOUND(2, 4, 0x0A, 0xFF)
#define MARIO_SOUND_SCREAM MARIO_SOUND(2, 4, 0x10, 0xC0)
#define MARIO_SOUND_ON_FIRE MARIO_SOUND(2, 4, 0x14, 0xA0)
#define MARIO_SOUND_YAHOO MARIO_SOUND(2, 4, 0x04, 0x80)
#define MARIO_SOUND_FLAME_OUT MARIO_SOUND(3, 0, 0x03, 0x80)
#define MARIO_SOUND_COIN MARIO_SOUND(3, 8, 0x11, 0x80)
#define MARIO_SOUND_CLOUD MARIO_SOUND(3, 0, 0x76, 0x20)
// What spits its fireballs. Fire and icy wind share one sound there too, but that one only holds while repeated.
#define MARIO_SOUND_SPIT MARIO_SOUND(5, 0, 0x55, 0x80)
#define MARIO_SOUND_BUZZ MARIO_SOUND(7, 0, 0x0E, 0x00)
#define MARIO_SOUND_CLICK MARIO_SOUND(7, 0, 0x11, 0x00)
#define MARIO_SOUND_POWER_UP MARIO_SOUND(7, 0, 0x1E, 0xFF)

#define MARIO_PLAY_SM64(sound) sm64_play_sound_global(sound)

#endif
