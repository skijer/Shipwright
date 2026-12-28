#include "rayman_rom.h"

#include "rayman_audio.h"
#include "rayman_menu.h"
#include "rayman_music.h"

#include <ctype.h>
#include <stdlib.h>

#define RAYMAN_ROM_SIZE 0x2000000u
#define RAYMAN_ROM_CRC32 0x02BB4409u
#define RAYMAN_ROM_FILE_NAME "rayman2.z64"
#define RAYMAN_ROM_PATTERNS "*.z64 *.n64 *.v64"
#define RAYMAN_ROM_EXTENSIONS ".z64;.n64;.v64"
#define RAYMAN_ROM_TITLE "Rayman Form"
#define ROM_MAGIC_BIG_ENDIAN 0x80371240u
#define ROM_MAGIC_BYTE_SWAPPED 0x37804012u
#define ROM_MAGIC_LITTLE_ENDIAN 0x40123780u

// The USA cartridge packs Raymap's data.bin, anims.bin, shAnims.bin, cuttable.bin and fat.bin at these offsets.
#define DATA_START 0x7882A0u
#define ANIMS_START 0x1121120u
#define SH_ANIMS_START 0x1A28630u
#define CUT_TABLE_START 0x1A37350u
#define CUT_TABLE_END 0x1A41BF8u
#define FAT_START 0x1A98DB0u
#define FAT_SIZE 0x295B0Cu

// Rayman's family is in the fix tables; the level only matters for the few structs he shares with Learn_10.
#define LEVEL_LEARN_10 4
#define TYPE_LEVEL_LIST 43
#define LEVEL_ENTRY_SIZE 64
#define LEVEL_COUNT_OFFSET 8
#define FIX_TABLE 0
#define SHARED_TABLE 1
#define FIRST_LEVEL_TABLE 2
#define TEXTURE_TABLES_HEADER 0x9C

typedef struct FatEntry {
    uint32_t key;
    uint32_t offset;
} FatEntry;

typedef struct FatTable {
    FatEntry* entries;
    uint32_t count;
} FatTable;

typedef struct RomBlocks {
    uint8_t* data;
    uint32_t dataSize;
    uint8_t* anims;
    uint32_t animsSize;
    uint8_t* shAnims;
    uint8_t* cutTable;
    FatTable* tables;
    uint32_t tableCount;
    uint32_t* texturePointers;
    uint32_t textureCount;
    uint32_t i8TableStart;
    uint32_t rgbaTableStart;
} RomBlocks;

static const SOHModApi* sApi;
static RomBlocks sRom;
static bool sIsLoaded;
static uint32_t sLevel = LEVEL_LEARN_10;

static uint32_t CalculateCrc32(const uint8_t* data, uint32_t size) {
    uint32_t table[256];

    for (uint32_t index = 0; index < ARRAY_COUNT(table); index++) {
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

static bool ConvertToBigEndian(uint8_t* rom, uint32_t size) {
    switch (Rayman_ReadU32(rom)) {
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

static uint8_t* CopyBlock(const uint8_t* rom, uint32_t start, uint32_t end) {
    uint8_t* block = malloc(end - start);

    if (block != NULL) {
        memcpy(block, rom + start, end - start);
    }
    return block;
}

static int CompareEntries(const void* left, const void* right) {
    const uint32_t a = ((const FatEntry*)left)->key;
    const uint32_t b = ((const FatEntry*)right)->key;

    return (a > b) - (a < b);
}

static uint32_t MakeKey(uint16_t type, uint16_t index) {
    return ((uint32_t)type << 16) | (index & 0x7FFF);
}

static bool ReadFat(const uint8_t* fat) {
    sRom.tableCount = Rayman_ReadU32(fat) + FIRST_LEVEL_TABLE;
    sRom.tables = calloc(sRom.tableCount, sizeof(FatTable));
    if (sRom.tables == NULL) {
        return false;
    }
    for (uint32_t tableIndex = 0; tableIndex < sRom.tableCount; tableIndex++) {
        const uint8_t* header = fat + 4 + tableIndex * 8;
        const uint8_t* entries = fat + Rayman_ReadU32(header);
        FatTable* table = &sRom.tables[tableIndex];

        table->count = Rayman_ReadU32(header + 4);
        table->entries = malloc(table->count * sizeof(FatEntry));
        if (table->entries == NULL) {
            return false;
        }
        for (uint32_t entryIndex = 0; entryIndex < table->count; entryIndex++) {
            const uint8_t* entry = entries + entryIndex * 8;

            table->entries[entryIndex].offset = Rayman_ReadU32(entry);
            table->entries[entryIndex].key = MakeKey(Rayman_ReadU16(entry + 4), Rayman_ReadU16(entry + 6));
        }
        qsort(table->entries, table->count, sizeof(FatEntry), CompareEntries);
    }
    return true;
}

// data.bin opens with eighteen unused lists, then the I4, I8 and RGBA texture pointer tables back to back.
static bool ReadTextureTables(void) {
    uint32_t sizes[3];
    uint32_t offsets[3];

    for (int32_t table = 0; table < 3; table++) {
        offsets[table] = Rayman_ReadU32(sRom.data + TEXTURE_TABLES_HEADER + table * 8);
        sizes[table] = Rayman_ReadU32(sRom.data + TEXTURE_TABLES_HEADER + table * 8 + 4) >> 2;
    }
    sRom.textureCount = sizes[0] + sizes[1] + sizes[2];
    sRom.texturePointers = malloc(sRom.textureCount * sizeof(uint32_t));
    if (sRom.texturePointers == NULL) {
        return false;
    }

    uint32_t next = 0;

    for (int32_t table = 0; table < 3; table++) {
        for (uint32_t index = 0; index < sizes[table]; index++) {
            sRom.texturePointers[next++] = Rayman_ReadU32(sRom.data + offsets[table] + index * 4);
        }
    }
    sRom.i8TableStart = sizes[0];
    sRom.rgbaTableStart = sizes[0] + sizes[1];
    return true;
}

static bool KeepBlocks(const uint8_t* rom) {
    sRom.dataSize = ANIMS_START - DATA_START;
    sRom.data = CopyBlock(rom, DATA_START, ANIMS_START);
    sRom.animsSize = SH_ANIMS_START - ANIMS_START;
    sRom.anims = CopyBlock(rom, ANIMS_START, SH_ANIMS_START);
    sRom.shAnims = CopyBlock(rom, SH_ANIMS_START, CUT_TABLE_START);
    sRom.cutTable = CopyBlock(rom, CUT_TABLE_START, CUT_TABLE_END);
    if (sRom.data == NULL || sRom.anims == NULL || sRom.shAnims == NULL || sRom.cutTable == NULL) {
        return false;
    }
    return ReadFat(rom + FAT_START) && ReadTextureTables();
}

static bool IsSupportedRom(uint8_t* rom, uint64_t size) {
    return size == RAYMAN_ROM_SIZE && ConvertToBigEndian(rom, RAYMAN_ROM_SIZE) &&
           CalculateCrc32(rom, RAYMAN_ROM_SIZE) == RAYMAN_ROM_CRC32;
}

static bool KeepRom(const uint8_t* rom) {
    const bool isKept = KeepBlocks(rom);

    RaymanAudio_DecodeFromRom(rom);
    RaymanMusic_DecodeFromRom(rom);
    return isKept;
}

static bool KeepSearchingModsFolder(const char* path, const uint8_t* data, uint64_t size, void* userData) {
    bool* isLoaded = userData;

    if (size != RAYMAN_ROM_SIZE) {
        return true;
    }

    uint8_t* rom = malloc(RAYMAN_ROM_SIZE);

    if (rom == NULL) {
        return false;
    }
    memcpy(rom, data, RAYMAN_ROM_SIZE);
    if (IsSupportedRom(rom, size)) {
        *isLoaded = KeepRom(rom);
    }
    free(rom);
    return !*isLoaded;
}

void RaymanRom_Register(const SOHModApi* api) {
    sApi = api;
}

bool RaymanRom_LoadOnce(void) {
    static bool sIsTried = false;

    if (sIsTried) {
        return sIsLoaded;
    }
    sIsTried = true;
    sApi->ReadModsFolderFiles(RAYMAN_ROM_EXTENSIONS, KeepSearchingModsFolder, &sIsLoaded);
    if (!sIsLoaded) {
        sApi->TellPlayer(RAYMAN_ROM_TITLE, "Select your Rayman 2: The Great Escape (USA) N64 ROM in Mods > Rayman, "
                                           "or put it in the mods folder.");
    }
    return sIsLoaded;
}

static void CopyPickedRomToModsFolder(void) {
    SOHUserFile file = { sizeof(SOHUserFile) };

    if (!sApi->PickUserFile("Select your Rayman 2: The Great Escape (USA) ROM", "Nintendo 64 ROM",
                            RAYMAN_ROM_PATTERNS, &file)) {
        return;
    }
    if (!IsSupportedRom(file.data, file.size)) {
        sApi->TellPlayer(RAYMAN_ROM_TITLE, "That file is not an original Rayman 2: The Great Escape (USA) ROM.");
    } else if (!sApi->SaveToModsFolder(RAYMAN_ROM_FILE_NAME, file.data, RAYMAN_ROM_SIZE)) {
        sApi->TellPlayer(RAYMAN_ROM_TITLE, "The ROM could not be copied to the mods folder. See the game log.");
    } else {
        sIsLoaded = KeepRom(file.data);
    }
    sApi->FreeUserFile(&file);
}

static void DrawRomStatus(void) {
    if (sIsLoaded) {
        ModUI_Text("Rayman 2 ROM: ready");
        return;
    }
    ModUI_Text("Rayman 2 ROM: missing");
    if (ModUI_Button("Select Rayman 2 ROM", 0.0f, 0.0f)) {
        CopyPickedRomToModsFolder();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip("Rayman's model, moves, sounds and music come from your Rayman 2: The Great Escape (USA) "
                         "N64 ROM. It is copied to the mods folder; you can also put it there yourself.");
    }
}

void RaymanRom_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget widget = RaymanMenu_MakeWidget(RAYMAN_MENU_CONFIG, SOH_MOD_MENU_CUSTOM, "rayman_form.rom_status");

    widget.onChange = DrawRomStatus;
    api->RegisterMenuWidget(&widget);
}

bool RaymanRom_IsLoaded(void) {
    return sIsLoaded;
}

static uint32_t FindInTable(uint32_t tableIndex, uint32_t key) {
    if (tableIndex >= sRom.tableCount) {
        return RAYMAN_NOT_FOUND;
    }

    const FatTable* table = &sRom.tables[tableIndex];
    const FatEntry probe = { key, 0 };
    const FatEntry* found = bsearch(&probe, table->entries, table->count, sizeof(FatEntry), CompareEntries);

    return (found != NULL) ? found->offset : RAYMAN_NOT_FOUND;
}

uint32_t RaymanRom_Find(uint16_t type, uint16_t index) {
    if (index == RAYMAN_NO_INDEX) {
        return RAYMAN_NOT_FOUND;
    }

    const uint32_t key = MakeKey(type, index);

    if (index & RAYMAN_FIX) {
        return FindInTable(FIX_TABLE, key);
    }

    const uint32_t inLevel = FindInTable(FIRST_LEVEL_TABLE + sLevel, key);

    return (inLevel != RAYMAN_NOT_FOUND) ? inLevel : FindInTable(SHARED_TABLE, key);
}

uint32_t RaymanRom_FindAnywhere(uint16_t type, uint16_t index) {
    const uint32_t key = MakeKey(type, index);
    const uint32_t nearby[] = { FIRST_LEVEL_TABLE + sLevel, SHARED_TABLE, FIX_TABLE };

    for (int32_t slot = 0; slot < ARRAY_COUNT(nearby); slot++) {
        const uint32_t offset = FindInTable(nearby[slot], key);

        if (offset != RAYMAN_NOT_FOUND) {
            return offset;
        }
    }
    for (uint32_t tableIndex = FIRST_LEVEL_TABLE; tableIndex < sRom.tableCount; tableIndex++) {
        const uint32_t offset = FindInTable(tableIndex, key);

        if (offset != RAYMAN_NOT_FOUND) {
            return offset;
        }
    }
    return RAYMAN_NOT_FOUND;
}

const uint8_t* RaymanRom_GetData(void) {
    return sRom.data;
}

uint32_t RaymanRom_GetDataSize(void) {
    return sRom.dataSize;
}

uint32_t RaymanRom_GetTexturePointer(uint32_t tableIndex) {
    return (tableIndex < sRom.textureCount) ? sRom.texturePointers[tableIndex] : RAYMAN_NOT_FOUND;
}

uint32_t RaymanRom_GetI8TableStart(void) {
    return sRom.i8TableStart;
}

uint32_t RaymanRom_GetRgbaTableStart(void) {
    return sRom.rgbaTableStart;
}

const uint8_t* RaymanRom_GetAnims(void) {
    return sRom.anims;
}

uint32_t RaymanRom_GetAnimsSize(void) {
    return sRom.animsSize;
}

const uint8_t* RaymanRom_GetShAnims(void) {
    return sRom.shAnims;
}

uint32_t RaymanRom_GetShAnimsSize(void) {
    return CUT_TABLE_START - SH_ANIMS_START;
}

const uint8_t* RaymanRom_GetCutTable(void) {
    return sRom.cutTable;
}

static bool IsSameNameIgnoringCase(const char* left, const char* right) {
    while (*left != '\0' && tolower((unsigned char)*left) == tolower((unsigned char)*right)) {
        left++;
        right++;
    }
    return tolower((unsigned char)*left) == tolower((unsigned char)*right);
}

int32_t RaymanRom_FindLevel(const char* name) {
    const uint32_t list = RaymanRom_Find(TYPE_LEVEL_LIST, RAYMAN_FIX);
    const uint16_t count = Rayman_ReadU16(sRom.data + LEVEL_COUNT_OFFSET);

    if (list == RAYMAN_NOT_FOUND) {
        return -1;
    }
    for (uint16_t level = 0; level < count; level++) {
        if (IsSameNameIgnoringCase((const char*)sRom.data + list + level * LEVEL_ENTRY_SIZE + 2, name)) {
            return level;
        }
    }
    return -1;
}

void RaymanRom_SetLevel(int32_t level) {
    sLevel = (level >= 0) ? (uint32_t)level : LEVEL_LEARN_10;
}

int32_t RaymanRom_GetLevel(void) {
    return (int32_t)sLevel;
}
