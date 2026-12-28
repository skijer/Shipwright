#ifndef BK_ROM_H
#define BK_ROM_H

#include "tooie_host.h"

// The optional Banjo-Kazooie (USA 1.0) ROM: its instruments for the ocarina. Without it everything else still works.
void BkRom_Register(const SOHModApi* api);
// Its status and a button to pick it, in the form's menu.
void BkRom_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Reads the ROM from the mods folder the first time; never asks the player.
bool BkRom_LoadOnce(void);
// The ROM's bytes, big-endian, alive for the whole run; NULL until it is loaded.
const uint8_t* BkRom_Get(uint32_t* outSize);

#endif
