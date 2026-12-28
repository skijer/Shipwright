// The randomizer side of the unlocks: the seed's category options, one item per unlockable, and their get-items.
#ifndef TOOIE_RANDO_H
#define TOOIE_RANDO_H

#include "tooie_host.h"

void TooieRando_Register(const SOHModApi* api);
// The honeycomb and swim switches, under the unlock choices (tooie_unlock_menu.h).
void TooieRando_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column);

#endif
