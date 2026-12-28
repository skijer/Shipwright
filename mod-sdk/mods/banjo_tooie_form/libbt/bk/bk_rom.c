#include "../port/generated/entrypoints.h"

#include <stdlib.h>
#include <string.h>

#include "bk.h"
#include "../port/assets.h"

/*
 * Banjo-Kazooie (USA 1.0) asset table, as its asset loader reads it: a u32 count at 0x5E90, then one 8-byte
 * record per id (u32 data offset, u16 flags, u16 type); data starts after the table. Compressed assets are
 * rarezip: a 2-byte magic and the u32 decompressed size before raw DEFLATE.
 */
#define BK_ROM_SIZE 0x1000000u
#define ROM_HEADER_WORD_0x38 0x38
#define ROM_HEADER_WORD_0x3C 0x3C
#define ROM_CODE_NBKE_VERSION_0 (('B' << 24) | ('K' << 16) | ('E' << 8) | 0x00u)
#define ASSET_TABLE 0x5E90u
#define ASSET_TABLE_HEADER_SIZE 8u
#define ASSET_RECORD_SIZE 8u
#define ASSET_FLAG_COMPRESSED 0x0001u
#define RAREZIP_HEADER_SIZE 6u

typedef struct CachedBkAsset {
    uint8_t* data;
    size_t size;
    bool isLoaded;
} CachedBkAsset;

typedef struct BkAssetStore {
    uint8_t* rom;
    uint32_t assetCount;
    CachedBkAsset* cache;
} BkAssetStore;

static BkAssetStore bkStore;

static bool IsBanjoKazooieUsa(const uint8_t* rom, uint32_t magic)
{
    uint32_t mediaFormat = ReadRomWord(rom, ROM_HEADER_WORD_0x38, magic);
    uint32_t codeAndVersion = ReadRomWord(rom, ROM_HEADER_WORD_0x3C, magic);
    return (mediaFormat & 0xFFu) == 'N' && codeAndVersion == ROM_CODE_NBKE_VERSION_0;
}

static const uint8_t* GetAssetRecord(int32_t assetId)
{
    return bkStore.rom + ASSET_TABLE + ASSET_TABLE_HEADER_SIZE + (size_t)assetId * ASSET_RECORD_SIZE;
}

static bool DecodeBkAsset(int32_t assetId, CachedBkAsset* asset)
{
    size_t dataStart = ASSET_TABLE + ASSET_TABLE_HEADER_SIZE + (size_t)bkStore.assetCount * ASSET_RECORD_SIZE;
    uint32_t offset = ReadBigEndian32(GetAssetRecord(assetId));
    uint32_t end = ReadBigEndian32(GetAssetRecord(assetId + 1));
    if (end <= offset || dataStart + end > BK_ROM_SIZE) {
        return false;
    }
    const uint8_t* stored = bkStore.rom + dataStart + offset;
    size_t storedSize = end - offset;
    if ((ReadBigEndian16(GetAssetRecord(assetId) + 4) & ASSET_FLAG_COMPRESSED) == 0) {
        asset->data = malloc(storedSize);
        if (asset->data == NULL) {
            return false;
        }
        memcpy(asset->data, stored, storedSize);
        asset->size = storedSize;
        return true;
    }
    if (storedSize <= RAREZIP_HEADER_SIZE) {
        return false;
    }
    size_t capacity = ReadBigEndian32(stored + 2);
    asset->data = malloc(capacity);
    if (asset->data == NULL) {
        return false;
    }
    asset->size = InflateRaw(stored + RAREZIP_HEADER_SIZE, storedSize - RAREZIP_HEADER_SIZE, asset->data, capacity);
    if (asset->size == 0) {
        free(asset->data);
        asset->data = NULL;
        return false;
    }
    return true;
}

static void FreeBkAssetStore(void)
{
    FreeBkModels();
    FreeBkSounds();
    if (bkStore.cache != NULL) {
        for (uint32_t index = 0; index < bkStore.assetCount; index++) {
            free(bkStore.cache[index].data);
        }
    }
    free(bkStore.cache);
    free(bkStore.rom);
    memset(&bkStore, 0, sizeof(bkStore));
}

bool bt_load_bk_rom(const void* romBytes, size_t size)
{
    const uint8_t* rom = romBytes;
    FreeBkAssetStore();
    if (rom == NULL || size < BK_ROM_SIZE) {
        LogMessage(BT_LOG_ERROR, "bt_load_bk_rom: the ROM is missing or too small (%zu bytes)", size);
        return false;
    }
    uint32_t magic = DetectRomByteOrder(rom);
    if (magic == 0 || !IsBanjoKazooieUsa(rom, magic)) {
        LogMessage(BT_LOG_ERROR, "bt_load_bk_rom: not a Banjo-Kazooie (USA 1.0) ROM");
        return false;
    }
    bkStore.rom = malloc(BK_ROM_SIZE);
    if (bkStore.rom == NULL) {
        return false;
    }
    CopyRomBigEndian(bkStore.rom, rom, 0, BK_ROM_SIZE, magic);
    bkStore.assetCount = ReadBigEndian32(bkStore.rom + ASSET_TABLE);
    size_t tableEnd = ASSET_TABLE + ASSET_TABLE_HEADER_SIZE + (size_t)bkStore.assetCount * ASSET_RECORD_SIZE;
    bkStore.cache = tableEnd < BK_ROM_SIZE ? calloc(bkStore.assetCount, sizeof(CachedBkAsset)) : NULL;
    if (bkStore.cache == NULL) {
        LogMessage(BT_LOG_ERROR, "bt_load_bk_rom: unexpected asset table size %u", bkStore.assetCount);
        FreeBkAssetStore();
        return false;
    }
    LogMessage(BT_LOG_INFO, "bt_load_bk_rom: %u assets", bkStore.assetCount);
    return true;
}

void bt_unload_bk_rom(void)
{
    FreeBkAssetStore();
}

bool bt_is_bk_rom_loaded(void)
{
    return IsBkRomLoaded();
}

bool IsBkRomLoaded(void)
{
    return bkStore.rom != NULL;
}

const uint8_t* GetBkAsset(int32_t assetId, size_t* outSize)
{
    if (bkStore.rom == NULL || assetId < 0 || (uint32_t)assetId + 1 >= bkStore.assetCount) {
        return NULL;
    }
    CachedBkAsset* asset = &bkStore.cache[assetId];
    if (!asset->isLoaded) {
        asset->isLoaded = true;
        if (!DecodeBkAsset(assetId, asset)) {
            LogMessage(BT_LOG_DEBUG, "BK asset 0x%X is empty or could not be decoded", assetId);
        }
    }
    if (outSize != NULL) {
        *outSize = asset->size;
    }
    return asset->data;
}

const uint8_t* GetBkRom(size_t* outSize)
{
    *outSize = bkStore.rom != NULL ? BK_ROM_SIZE : 0;
    return bkStore.rom;
}
