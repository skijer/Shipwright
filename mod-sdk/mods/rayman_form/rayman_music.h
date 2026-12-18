// Rayman 2's sequenced music, played from the user's ROM by a libultra-style synth in the audio thread
// (rayman2-spike/out/music/music.md, option A). A theme ducks OoT's BGM while it plays.
#ifndef RAYMAN_MUSIC_H
#define RAYMAN_MUSIC_H

#include "rayman_host.h"

#define RAYMAN_MUSIC_ENABLED_CVAR "gMods.RaymanForm.MusicEnabled"

typedef enum RaymanTheme {
    RAYMAN_THEME_NONE = -1,
    RAYMAN_THEME_SHELL_RIDE,
    RAYMAN_THEME_COMBAT_HENCHMAN,
    RAYMAN_THEME_COMBAT_NINJA,
    RAYMAN_THEME_COMBAT_BARREL,
    RAYMAN_THEME_SPIDER_CHASE,
    RAYMAN_THEME_COUNT,
} RaymanTheme;

void RaymanMusic_Register(const SOHModApi* api);
void RaymanMusic_RegisterMenu(const SOHModApi* api);
// Parses the themes' songs and decodes the instruments they reach; the ROM is only borrowed.
void RaymanMusic_DecodeFromRom(const uint8_t* rom);
// A theme already playing goes on; another one takes over at once.
void RaymanMusic_Play(RaymanTheme theme);
void RaymanMusic_Stop(void);
bool RaymanMusic_IsPlaying(void);
RaymanTheme RaymanMusic_GetTheme(void);

#endif
