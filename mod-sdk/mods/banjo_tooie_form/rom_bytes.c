#include "rom_bytes.h"

#define ROM_MAGIC_BIG_ENDIAN 0x80371240u
#define ROM_MAGIC_BYTE_SWAPPED 0x37804012u
#define ROM_MAGIC_LITTLE_ENDIAN 0x40123780u
#define CRC_TABLE_SIZE 256

uint32_t RomBytes_CalculateCrc32(const uint8_t* data, uint32_t size) {
    uint32_t table[CRC_TABLE_SIZE];

    for (uint32_t index = 0; index < CRC_TABLE_SIZE; index++) {
        uint32_t value = index;

        for (int32_t bit = 0; bit < 8; bit++) {
            value = (value & 1) ? (0xEDB88320u ^ (value >> 1)) : (value >> 1);
        }
        table[index] = value;
    }

    uint32_t crc = 0xFFFFFFFFu;

    for (uint32_t offset = 0; offset < size; offset++) {
        crc = table[(crc ^ data[offset]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

static void ReverseRomWords(uint8_t* rom, uint32_t size, uint32_t wordSize) {
    for (uint32_t offset = 0; offset < size; offset += wordSize) {
        for (uint32_t low = 0; low < wordSize / 2; low++) {
            const uint32_t high = wordSize - 1 - low;
            const uint8_t saved = rom[offset + low];

            rom[offset + low] = rom[offset + high];
            rom[offset + high] = saved;
        }
    }
}

bool RomBytes_ConvertToBigEndian(uint8_t* rom, uint32_t size) {
    const uint32_t magic = ((uint32_t)rom[0] << 24) | (rom[1] << 16) | (rom[2] << 8) | rom[3];

    switch (magic) {
        case ROM_MAGIC_BIG_ENDIAN:
            return true;
        case ROM_MAGIC_BYTE_SWAPPED:
            ReverseRomWords(rom, size, 2);
            return true;
        case ROM_MAGIC_LITTLE_ENDIAN:
            ReverseRomWords(rom, size, 4);
            return true;
        default:
            return false;
    }
}
