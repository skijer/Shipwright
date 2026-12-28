#ifndef ROM_BYTES_H
#define ROM_BYTES_H

#include <stdbool.h>
#include <stdint.h>

uint32_t RomBytes_CalculateCrc32(const uint8_t* data, uint32_t size);
// Turns a .z64, .n64 or .v64 dump into big-endian in place; false when it is no N64 ROM.
bool RomBytes_ConvertToBigEndian(uint8_t* rom, uint32_t size);

#endif
