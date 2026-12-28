#include "bk_rom.h"

#include <stdlib.h>
#include <string.h>

#include "bk_assets.h"
#include "rom_bytes.h"

#define BK_ROM_SIZE 0x1000000u
// Banjo-Kazooie (USA 1.0): the asset table is read at that release's offsets.
#define BK_ROM_CRC32 0xAD429961u
#define BK_ROM_FILE_NAME "banjo.z64"
#define BK_ROM_PATTERNS "*.z64 *.n64 *.v64"
#define BK_ROM_EXTENSIONS ".z64;.n64;.v64"
#define BK_ROM_TITLE "Banjo-Tooie Form"

typedef struct RomSearch {
    uint8_t* rom;
    bool isFound;
} RomSearch;

static const SOHModApi* sApi;
static uint8_t* sRom;

static bool IsSupportedRom(uint8_t* rom, uint64_t size) {
    return size == BK_ROM_SIZE && RomBytes_ConvertToBigEndian(rom, BK_ROM_SIZE) &&
           RomBytes_CalculateCrc32(rom, BK_ROM_SIZE) == BK_ROM_CRC32;
}

static bool KeepSearchingModsFolder(const char* path, const uint8_t* data, uint64_t size, void* userData) {
    RomSearch* search = userData;

    if (size != BK_ROM_SIZE) {
        return true;
    }
    memcpy(search->rom, data, BK_ROM_SIZE);
    search->isFound = IsSupportedRom(search->rom, size);
    return !search->isFound;
}

static bool LoadFromModsFolder(void) {
    RomSearch search = { malloc(BK_ROM_SIZE), false };

    if (search.rom == NULL) {
        return false;
    }
    sApi->ReadModsFolderFiles(BK_ROM_EXTENSIONS, KeepSearchingModsFolder, &search);
    if (!search.isFound) {
        free(search.rom);
        return false;
    }
    sRom = search.rom;
    BkAssets_SetRom(sRom, BK_ROM_SIZE);
    return true;
}

bool BkRom_LoadOnce(void) {
    static bool sIsTried = false;

    if (sRom == NULL && !sIsTried) {
        sIsTried = true;
        LoadFromModsFolder();
    }
    return sRom != NULL;
}

const uint8_t* BkRom_Get(uint32_t* outSize) {
    *outSize = (sRom != NULL) ? BK_ROM_SIZE : 0;
    return sRom;
}

static void CopyPickedRomToModsFolder(void) {
    SOHUserFile file = { sizeof(SOHUserFile) };

    if (!sApi->PickUserFile("Select your Banjo-Kazooie (USA 1.0) ROM", "Nintendo 64 ROM", BK_ROM_PATTERNS, &file)) {
        return;
    }
    if (!IsSupportedRom(file.data, file.size)) {
        sApi->TellPlayer(BK_ROM_TITLE, "That file is not an original Banjo-Kazooie (USA 1.0) ROM.");
    } else if (!sApi->SaveToModsFolder(BK_ROM_FILE_NAME, file.data, BK_ROM_SIZE) || !LoadFromModsFolder()) {
        sApi->TellPlayer(BK_ROM_TITLE, "The ROM could not be copied to the mods folder. See the game log.");
    }
    sApi->FreeUserFile(&file);
}

static void DrawRomStatus(void) {
    if (BkRom_LoadOnce()) {
        ModUI_Text("Banjo-Kazooie ROM: ready (ocarina instruments, Mumbo's transformations)");
        return;
    }
    ModUI_Text("Banjo-Kazooie ROM: missing (optional)");
    if (ModUI_Button("Select Banjo-Kazooie ROM", 0.0f, 0.0f)) {
        CopyPickedRomToModsFolder();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip("With your Banjo-Kazooie (USA 1.0) ROM, playing the ocarina brings out the instruments of "
                         "Banjo-Kazooie's opening concert (Banjo's banjo, Kazooie's kazoo, Mumbo's xylophone, violin "
                         "and saxophone), and Mumbo's transformations join the menu: the termite, the pumpkin, the "
                         "walrus and the crocodile. You can also put it in the mods folder.");
    }
}

void BkRom_Register(const SOHModApi* api) {
    sApi = api;
}

void BkRom_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "Banjo-Kazooie ROM";
    widget.onChange = DrawRomStatus;
    api->RegisterMenuWidget(&widget);
}
