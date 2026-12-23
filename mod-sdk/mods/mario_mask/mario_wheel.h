#ifndef MARIO_WHEEL_H
#define MARIO_WHEEL_H

#include <stdbool.h>

#include "mario_host.h"

// The Mario Mask's button: a tap puts him on or takes him off, and holding it opens a wheel with Link and Mario's
// styles. The stick points at one and letting go picks it.
void MarioWheel_Register(const SOHModApi* api);
// The mask's button went down.
void MarioWheel_Press(PlayState* play);
bool MarioWheel_IsOpen(void);
void MarioWheel_Update(PlayState* play);

#endif
