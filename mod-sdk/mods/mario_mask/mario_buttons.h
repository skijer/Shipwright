#ifndef MARIO_BUTTONS_H
#define MARIO_BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

void MarioButtons_Register(const SOHModApi* api);
bool MarioButtons_IsTargetHeld(const Input* input);
// The button just pressed that holds the Mario Mask, or 0.
uint16_t MarioButtons_GetMaskPress(PlayState* play);
// The button just pressed whose item Link has to use; 0 for none, for Mario's own mask and for masks to wear.
uint16_t MarioButtons_GetLinkItemPress(PlayState* play);
// The mode's D-pad, and the masks: Mario's own is the wheel's, Link's go on Mario's head. False once he is off.
bool MarioButtons_Update(PlayState* play, Player* player);

#endif
