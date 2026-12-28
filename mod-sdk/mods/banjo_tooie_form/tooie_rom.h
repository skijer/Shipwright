#ifndef TOOIE_ROM_H
#define TOOIE_ROM_H

#include "tooie_host.h"

void TooieRom_Register(const SOHModApi* api);
// Hands the first Banjo-Tooie (USA) ROM in the mods folder to libbt; tells the player once when there is none.
bool TooieRom_LoadOnce(void);

#endif
