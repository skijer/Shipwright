#ifndef MARIO_SHELL_H
#define MARIO_SHELL_H

#include <stdbool.h>

#include "mario_host.h"

// Rides the shell on land or swims holding it; a second use puts it away.
bool MarioShell_Toggle(PlayState* play, Player* player);
bool MarioShell_IsOut(void);
void MarioShell_Update(PlayState* play, Player* player);
void MarioShell_Draw(PlayState* play, Player* player);

#endif
