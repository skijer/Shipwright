#ifndef MARIO_MUSIC_H
#define MARIO_MUSIC_H

#include "mario_host.h"

// The shell's song, and the game's own music lowered under it and under the caps'.
void MarioMusic_Register(const SOHModApi* api);
void MarioMusic_Update(void);
void MarioMusic_Stop(void);

#endif
