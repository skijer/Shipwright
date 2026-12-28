#include "generated/entrypoints.h"

#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "assets.h"
#include "model.h"
#include "font.h"
#include "sprite.h"

/*
 * Asset table layout of Banjo-Tooie (USA 1.0), from core2's asset loader (func_800D5B34, func_800D5D70):
 * the table at ROM 0x5188 holds one big-endian word per asset id: data offset in bits 6..31, compressed
 * flag in bit 4, asset type in bits 0..3. Data starts at 0x5180 + 0xD9A4. Compressed assets start with
 * a u16 (decompressed size / 16) followed by raw DEFLATE.
 */
#define ROM_MAGIC_BIG_ENDIAN 0x80371240u
#define ROM_MAGIC_BYTE_SWAPPED 0x37804012u
#define ROM_MAGIC_LITTLE_ENDIAN 0x40123780u
#define ROM_HEADER_WORD_0x38 0x38
#define ROM_HEADER_WORD_0x3C 0x3C
#define ROM_CODE_NB7E_VERSION_0 (('B' << 24) | ('7' << 16) | ('E' << 8) | 0x00u)
#define ASSET_SEGMENT_START 0x5180u
#define ASSET_SEGMENT_END 0x1A14580u
#define ASSET_TABLE_OFFSET 0x8u
#define ASSET_DATA_OFFSET 0xD9A4u
#define ASSET_FLAG_COMPRESSED 0x10u
#define ASSET_TYPE_MASK 0xFu
#define COMPRESSED_HEADER_SIZE 2

typedef struct CachedAsset {
    uint8_t* data;
    size_t size;
    bool isLoaded;
} CachedAsset;

typedef struct AssetStore {
    uint8_t* segment;
    uint32_t assetCount;
    CachedAsset* cache;
} AssetStore;

static AssetStore store;

uint32_t ReadRomWord(const uint8_t* rom, size_t offset, uint32_t magic)
{
    const uint8_t* bytes = rom + offset;
    switch (magic) {
        case ROM_MAGIC_BYTE_SWAPPED:
            return ((uint32_t)bytes[1] << 24) | ((uint32_t)bytes[0] << 16) | ((uint32_t)bytes[3] << 8) | bytes[2];
        case ROM_MAGIC_LITTLE_ENDIAN:
            return ((uint32_t)bytes[3] << 24) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[1] << 8) | bytes[0];
        default:
            return ReadBigEndian32(bytes);
    }
}

uint32_t DetectRomByteOrder(const uint8_t* rom)
{
    uint32_t magic = ReadBigEndian32(rom);
    if (magic == ROM_MAGIC_BIG_ENDIAN || magic == ROM_MAGIC_BYTE_SWAPPED || magic == ROM_MAGIC_LITTLE_ENDIAN) {
        return magic;
    }
    return 0;
}

static bool IsBanjoTooieUsa(const uint8_t* rom, uint32_t magic)
{
    uint32_t mediaFormat = ReadRomWord(rom, ROM_HEADER_WORD_0x38, magic);
    uint32_t codeAndVersion = ReadRomWord(rom, ROM_HEADER_WORD_0x3C, magic);
    return (mediaFormat & 0xFFu) == 'N' && codeAndVersion == ROM_CODE_NB7E_VERSION_0;
}

void CopyRomBigEndian(uint8_t* destination, const uint8_t* rom, size_t start, size_t size, uint32_t byteOrder)
{
    for (size_t offset = 0; offset < size; offset += 4) {
        uint32_t word = ReadRomWord(rom, start + offset, byteOrder);
        destination[offset] = (uint8_t)(word >> 24);
        destination[offset + 1] = (uint8_t)(word >> 16);
        destination[offset + 2] = (uint8_t)(word >> 8);
        destination[offset + 3] = (uint8_t)word;
    }
}

static uint32_t GetTableWord(int32_t assetId)
{
    return ReadBigEndian32(store.segment + ASSET_TABLE_OFFSET + (size_t)assetId * 4);
}

static uint32_t GetDataOffset(int32_t assetId)
{
    return ASSET_DATA_OFFSET + (GetTableWord(assetId) >> 6);
}

static bool IsAssetIdValid(int32_t assetId)
{
    return store.segment != NULL && assetId >= 0 && (uint32_t)assetId + 1 < store.assetCount;
}

static bool DecodeAsset(int32_t assetId, CachedAsset* asset)
{
    uint32_t start = GetDataOffset(assetId);
    uint32_t end = GetDataOffset(assetId + 1);
    if (end <= start || end > ASSET_SEGMENT_END - ASSET_SEGMENT_START) {
        return false;
    }
    const uint8_t* stored = store.segment + start;
    size_t storedSize = end - start;
    if ((GetTableWord(assetId) & ASSET_FLAG_COMPRESSED) == 0) {
        asset->data = malloc(storedSize);
        if (asset->data == NULL) {
            return false;
        }
        memcpy(asset->data, stored, storedSize);
        asset->size = storedSize;
        return true;
    }
    if (storedSize <= COMPRESSED_HEADER_SIZE) {
        return false;
    }
    size_t capacity = (size_t)ReadBigEndian16(stored) * 16;
    asset->data = malloc(capacity);
    if (asset->data == NULL) {
        return false;
    }
    asset->size = InflateRaw(stored + COMPRESSED_HEADER_SIZE, storedSize - COMPRESSED_HEADER_SIZE, asset->data, capacity);
    if (asset->size == 0) {
        free(asset->data);
        asset->data = NULL;
        return false;
    }
    return true;
}

static void FreeAssetStore(void)
{
    FreeModelTextures();
    FreeSprites();
    FreeFonts();
    FreeSoundBank();
    if (store.cache != NULL) {
        for (uint32_t index = 0; index < store.assetCount; index++) {
            free(store.cache[index].data);
        }
    }
    free(store.cache);
    free(store.segment);
    memset(&store, 0, sizeof(store));
}

bool bt_load_rom(const void* romBytes, size_t size)
{
    const uint8_t* rom = romBytes;
    FreeAssetStore();
    if (rom == NULL || size < ASSET_SEGMENT_END) {
        LogMessage(BT_LOG_ERROR, "bt_load_rom: the ROM is missing or too small (%zu bytes)", size);
        return false;
    }
    uint32_t magic = DetectRomByteOrder(rom);
    if (magic == 0 || !IsBanjoTooieUsa(rom, magic)) {
        LogMessage(BT_LOG_ERROR, "bt_load_rom: not a Banjo-Tooie (USA) ROM");
        return false;
    }
    store.segment = malloc(ASSET_SEGMENT_END - ASSET_SEGMENT_START);
    if (store.segment == NULL) {
        return false;
    }
    CopyRomBigEndian(store.segment, rom, ASSET_SEGMENT_START, ASSET_SEGMENT_END - ASSET_SEGMENT_START, magic);
    store.assetCount = ReadBigEndian32(store.segment);
    size_t tableEnd = ASSET_TABLE_OFFSET + (size_t)store.assetCount * 4;
    if (tableEnd != ASSET_DATA_OFFSET) {
        LogMessage(BT_LOG_ERROR, "bt_load_rom: unexpected asset table size %u", store.assetCount);
        FreeAssetStore();
        return false;
    }
    store.cache = calloc(store.assetCount, sizeof(CachedAsset));
    if (store.cache == NULL) {
        FreeAssetStore();
        return false;
    }
    if (!LoadSoundBank(rom, size, magic)) {
        LogMessage(BT_LOG_WARNING, "bt_load_rom: the sound bank could not be read");
    }
    LogMessage(BT_LOG_INFO, "bt_load_rom: %u assets", store.assetCount);
    return true;
}

void bt_unload_rom(void)
{
    FreeAssetStore();
}

bool bt_is_rom_loaded(void)
{
    return AreRomAssetsLoaded();
}

bool AreRomAssetsLoaded(void)
{
    return store.segment != NULL;
}

int32_t GetAssetType(int32_t assetId)
{
    if (!IsAssetIdValid(assetId)) {
        return -1;
    }
    return (int32_t)(GetTableWord(assetId) & ASSET_TYPE_MASK);
}

const uint8_t* GetAsset(int32_t assetId, size_t* outSize)
{
    if (!IsAssetIdValid(assetId)) {
        return NULL;
    }
    CachedAsset* asset = &store.cache[assetId];
    if (!asset->isLoaded) {
        asset->isLoaded = true;
        if (!DecodeAsset(assetId, asset)) {
            LogMessage(BT_LOG_DEBUG, "asset 0x%X is empty or could not be decoded", assetId);
        }
    }
    if (outSize != NULL) {
        *outSize = asset->size;
    }
    return asset->data;
}

/* The game's cache refcounts and evicts; here assets live until bt_unload_rom. */
void* asset_load(int32_t assetId)
{
    return (void*)GetAsset(assetId, NULL);
}
