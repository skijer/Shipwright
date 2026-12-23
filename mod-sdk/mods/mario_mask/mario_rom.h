#ifndef MARIO_ROM_H
#define MARIO_ROM_H

#include <stdint.h>

#include "mario_host.h"

// SM64 (US) common1: segment 3, what every level shares.
#define MARIO_ROM_COMMON1 0x201410

void MarioRom_RegisterMenu(const SOHModApi* api);
void MarioRom_LoadOrAskOnce(void);
const uint8_t* MarioRom_Get(void);
// A packed bank of the ROM, unpacked once and kept; NULL while the ROM is not read.
const uint8_t* MarioRom_GetBank(uint32_t offset);
// SM64's 16-bit texels to RGBA32.
void MarioRom_ReadRgba16(const uint8_t* source, int32_t texelCount, uint8_t* out);

#endif
