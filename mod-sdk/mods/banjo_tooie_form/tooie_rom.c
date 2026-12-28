#include "tooie_rom.h"

#include <stdlib.h>
#include <string.h>

#include "rom_bytes.h"

#define TOOIE_ROM_SIZE 0x2000000u
#define TOOIE_ROM_CRC32 0xBAB803EFu

static const SOHModApi* sApi;

// Only the USA release works: libbt reads its asset table at that dump's offsets.
static bool KeepSearchingModsFolder(const char* path, const uint8_t* data, uint64_t size, void* userData) {
    bool* isLoaded = userData;

    if (size != TOOIE_ROM_SIZE) {
        return true;
    }

    uint8_t* rom = malloc(TOOIE_ROM_SIZE);

    if (rom == NULL) {
        return false;
    }
    memcpy(rom, data, TOOIE_ROM_SIZE);
    if (RomBytes_ConvertToBigEndian(rom, TOOIE_ROM_SIZE) &&
        RomBytes_CalculateCrc32(rom, TOOIE_ROM_SIZE) == TOOIE_ROM_CRC32) {
        *isLoaded = bt_load_rom(rom, TOOIE_ROM_SIZE);
    }
    free(rom);
    return !*isLoaded;
}

void TooieRom_Register(const SOHModApi* api) {
    sApi = api;
}

bool TooieRom_LoadOnce(void) {
    static bool sIsTried = false;
    bool isLoaded = false;

    if (sIsTried || bt_is_rom_loaded()) {
        return bt_is_rom_loaded();
    }
    sIsTried = true;
    sApi->ReadModsFolderFiles(".z64;.n64;.v64", KeepSearchingModsFolder, &isLoaded);
    if (!isLoaded) {
        sApi->TellPlayer("Banjo-Tooie Form", "Put your Banjo-Tooie (USA) ROM in the mods folder to play as Banjo.");
    }
    return isLoaded;
}
