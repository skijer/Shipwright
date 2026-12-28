// A, B, Z, R and C-up on the HUD, each with a word or an icon for what it does for Banjo now.
#ifndef TOOIE_ACTION_HUD_H
#define TOOIE_ACTION_HUD_H

#include "tooie_host.h"

void TooieActionHud_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Assumes Link's HUD alphas are back in place and Banjo's HUD is showing.
void TooieActionHud_Draw(PlayState* play);

#endif
