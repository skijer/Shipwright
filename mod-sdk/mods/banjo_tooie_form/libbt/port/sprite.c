#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "assets.h"
#include "sprite.h"
#include "texture.h"

/*
 * Banjo-Tooie's sprites (asset type 7) are precompiled: a 0x1C header, a 12-byte entry per frame, the
 * texture data, then vertices and F3DEX2 lists drawing each frame as quads of up to one TMEM load each.
 * Frames are rebuilt by replaying those lists onto the header's canvas.
 */
#define ASSET_TYPE_SPRITE 0x7
#define SPRITE_HEADER_SIZE 0x1C
#define SPRITE_FRAME_ENTRY_SIZE 12
#define SPRITE_MAX_FRAMES 256
#define SPRITE_MAX_CANVAS 1024
#define SPRITE_VERTEX_SIZE 16
/* The sprite tool spans every canvas with 184 vertex units, whatever its size in texels. */
#define SPRITE_CANVAS_UNITS 184.0f
/* s10.5 texture coordinates at the half texture scale the lists are drawn with. */
#define TEXCOORD_UNITS_PER_TEXEL 64.0f
#define MAX_LIST_COMMANDS 4096
#define MAX_VERTICES 32
#define TILE_COUNT 8
#define RENDER_TILE 0
#define TEXEL_SIZE_32BIT 3

#define GBI_VTX 0x01
#define GBI_TRI1 0x05
#define GBI_TRI2 0x06
#define GBI_ENDDL 0xDF
#define GBI_LOADTLUT 0xF0
#define GBI_SETTILESIZE 0xF2
#define GBI_LOADBLOCK 0xF3
#define GBI_SETTILE 0xF5
#define GBI_SETTIMG 0xFD

#define TEXTURE_FORMAT_RGBA 0
#define TEXTURE_FORMAT_IA 3
#define TEXTURE_FORMAT_I 4
#define CI4_PALETTE_SIZE 0x20
#define CI8_PALETTE_SIZE 0x200

typedef struct SpriteHeader {
    uint32_t frameCount;
    uint32_t formatFlags;
    uint32_t width;
    uint32_t height;
    uint32_t textureBase;
    uint32_t vertexBase;
    uint32_t listBase;
} SpriteHeader;

typedef struct SpriteFrameEntry {
    int32_t originX;
    int32_t originY;
    uint32_t listCommandIndex;
    uint32_t texelOffset;
} SpriteFrameEntry;

typedef struct TileState {
    TextureFormat format;
    uint32_t lineBytes;
} TileState;

/* What the frame's list has set up so far, as the RDP would hold it. */
typedef struct ListState {
    const uint8_t* asset;
    size_t assetSize;
    const SpriteHeader* header;
    const SpriteFrameEntry* entry;
    uint8_t* canvas;
    uint32_t imageAddress;
    uint32_t paletteAddress;
    uint32_t texelAddress;
    TileState tiles[TILE_COUNT];
    uint32_t renderWidth;
    uint32_t renderHeight;
    const uint8_t* vertices[MAX_VERTICES];
} ListState;

typedef struct DecodedSprite {
    int32_t assetId;
    uint32_t frameCount;
    BtTexture* frames;
} DecodedSprite;

static DecodedSprite* decodedSprites;
static uint32_t decodedSpriteCount;

static uint32_t AlignTo8(uint32_t value)
{
    return (value + 7u) & ~7u;
}

static bool ReadSpriteHeader(const uint8_t* asset, size_t size, SpriteHeader* header)
{
    if (size < SPRITE_HEADER_SIZE) {
        return false;
    }
    header->frameCount = ReadBigEndian16(asset);
    header->formatFlags = ReadBigEndian16(asset + 2);
    header->width = ReadBigEndian16(asset + 8);
    header->height = ReadBigEndian16(asset + 10);
    header->vertexBase = ReadBigEndian32(asset + 0x14);
    header->listBase = ReadBigEndian32(asset + 0x18);
    header->textureBase = AlignTo8(SPRITE_HEADER_SIZE + header->frameCount * SPRITE_FRAME_ENTRY_SIZE);
    return header->frameCount > 0 && header->frameCount <= SPRITE_MAX_FRAMES && header->width > 0 &&
           header->width <= SPRITE_MAX_CANVAS && header->height > 0 && header->height <= SPRITE_MAX_CANVAS &&
           header->textureBase <= size && header->vertexBase <= size && header->listBase <= size;
}

static SpriteFrameEntry ReadFrameEntry(const uint8_t* asset, uint32_t frame)
{
    const uint8_t* bytes = asset + SPRITE_HEADER_SIZE + frame * SPRITE_FRAME_ENTRY_SIZE;
    SpriteFrameEntry entry;
    entry.originX = (int16_t)ReadBigEndian16(bytes);
    entry.originY = (int16_t)ReadBigEndian16(bytes + 2);
    entry.listCommandIndex = ReadBigEndian16(bytes + 4);
    entry.texelOffset = ReadBigEndian32(bytes + 8);
    return entry;
}

static bool IsRangeInside(size_t size, uint32_t offset, size_t length)
{
    return offset <= size && length <= size - offset;
}

static size_t GetPaletteSize(const TextureFormat* format)
{
    return format->size == 0 ? CI4_PALETTE_SIZE : CI8_PALETTE_SIZE;
}

static void CopyOpaqueTexels(uint8_t* canvas, const SpriteHeader* header, int32_t left, int32_t row,
                             const uint8_t* texels, uint32_t width)
{
    if (row < 0 || row >= (int32_t)header->height) {
        return;
    }
    for (uint32_t column = 0; column < width; column++) {
        int32_t x = left + (int32_t)column;
        if (x < 0 || x >= (int32_t)header->width || texels[column * 4 + 3] == 0) {
            continue;
        }
        memcpy(canvas + ((size_t)row * header->width + (size_t)x) * 4, texels + column * 4, 4);
    }
}

/* Places the loaded block where the quad's vertex puts its texture coordinates on the canvas. */
static bool DrawLoadedBlock(ListState* state, const uint8_t* vertex)
{
    const SpriteHeader* header = state->header;
    const TileState* tile = &state->tiles[RENDER_TILE];
    TextureFormat rowFormat = tile->format;
    rowFormat.width = state->renderWidth;
    rowFormat.height = 1;
    size_t rowSize = GetTextureByteSize(&rowFormat);
    size_t blockSize = (size_t)(state->renderHeight - 1) * tile->lineBytes + rowSize;
    if (!IsRangeInside(state->assetSize, state->texelAddress, blockSize)) {
        return false;
    }
    const uint8_t* palette = NULL;
    if (IsColorIndexed(&rowFormat)) {
        if (!IsRangeInside(state->assetSize, state->paletteAddress, GetPaletteSize(&rowFormat))) {
            return false;
        }
        palette = state->asset + state->paletteAddress;
    }
    float vertexX = (int16_t)ReadBigEndian16(vertex);
    float vertexY = (int16_t)ReadBigEndian16(vertex + 2);
    float texelS = (int16_t)ReadBigEndian16(vertex + 8) / TEXCOORD_UNITS_PER_TEXEL;
    float texelT = (int16_t)ReadBigEndian16(vertex + 10) / TEXCOORD_UNITS_PER_TEXEL;
    float left = state->entry->originX + vertexX * header->width / SPRITE_CANVAS_UNITS - texelS;
    float top = state->entry->originY - vertexY * header->height / SPRITE_CANVAS_UNITS - texelT;
    uint8_t* rowTexels = malloc((size_t)state->renderWidth * 4);
    if (rowTexels == NULL) {
        return false;
    }
    bool isDecoded = true;
    for (uint32_t row = 0; row < state->renderHeight && isDecoded; row++) {
        const uint8_t* image = state->asset + state->texelAddress + (size_t)row * tile->lineBytes;
        isDecoded = DecodeTexture(&rowFormat, image, palette, rowTexels);
        if (isDecoded) {
            CopyOpaqueTexels(state->canvas, header, (int32_t)floorf(left + 0.5f),
                             (int32_t)floorf(top + 0.5f) + (int32_t)row, rowTexels, state->renderWidth);
        }
    }
    free(rowTexels);
    return isDecoded;
}

static bool LoadVertices(ListState* state, uint32_t word0, uint32_t word1)
{
    uint32_t count = (word0 >> 12) & 0xFF;
    uint32_t end = (word0 & 0xFF) >> 1;
    uint32_t address = state->header->vertexBase + (word1 & 0xFFFFFF);
    if (count > end || end > MAX_VERTICES ||
        !IsRangeInside(state->assetSize, address, (size_t)count * SPRITE_VERTEX_SIZE)) {
        return false;
    }
    for (uint32_t index = 0; index < count; index++) {
        state->vertices[end - count + index] = state->asset + address + index * SPRITE_VERTEX_SIZE;
    }
    return true;
}

static void SetTile(ListState* state, uint32_t word0, uint32_t word1)
{
    TileState* tile = &state->tiles[(word1 >> 24) & 7];
    tile->format.format = (word0 >> 21) & 7;
    tile->format.size = (word0 >> 19) & 3;
    // TMEM splits 32-bit texels into two halves, so a 32-bit line holds twice the bytes it says.
    uint32_t lineWords = (word0 >> 9) & 0x1FF;
    tile->lineBytes = lineWords * 8 * (tile->format.size == TEXEL_SIZE_32BIT ? 2 : 1);
}

static void SetRenderTileSize(ListState* state, uint32_t word0, uint32_t word1)
{
    if (((word1 >> 24) & 7) != RENDER_TILE) {
        return;
    }
    state->renderWidth = ((((word1 >> 12) & 0xFFF) - ((word0 >> 12) & 0xFFF)) >> 2) + 1;
    state->renderHeight = (((word1 & 0xFFF) - (word0 & 0xFFF)) >> 2) + 1;
}

static bool DrawTriangle(ListState* state, uint32_t word0)
{
    uint32_t index = ((word0 >> 16) & 0xFF) / 2;
    if (index >= MAX_VERTICES || state->vertices[index] == NULL || state->renderWidth == 0) {
        return false;
    }
    return DrawLoadedBlock(state, state->vertices[index]);
}

static bool RunCommand(ListState* state, uint32_t word0, uint32_t word1)
{
    switch (word0 >> 24) {
        case GBI_SETTIMG:
            state->imageAddress = state->header->textureBase + (word1 & 0xFFFFFF);
            return true;
        case GBI_LOADTLUT:
            state->paletteAddress = state->imageAddress;
            return true;
        case GBI_LOADBLOCK:
            state->texelAddress = state->imageAddress;
            return true;
        case GBI_SETTILE:
            SetTile(state, word0, word1);
            return true;
        case GBI_SETTILESIZE:
            SetRenderTileSize(state, word0, word1);
            return true;
        case GBI_VTX:
            return LoadVertices(state, word0, word1);
        case GBI_TRI1:
        case GBI_TRI2:
            return DrawTriangle(state, word0);
        default:
            return true;
    }
}

static bool ReplayFrameList(ListState* state)
{
    uint32_t address = state->header->listBase + state->entry->listCommandIndex * 8;
    for (uint32_t command = 0; command < MAX_LIST_COMMANDS; command++, address += 8) {
        if (!IsRangeInside(state->assetSize, address, 8)) {
            return false;
        }
        uint32_t word0 = ReadBigEndian32(state->asset + address);
        uint32_t word1 = ReadBigEndian32(state->asset + address + 4);
        if ((word0 >> 24) == GBI_ENDDL) {
            return true;
        }
        if (!RunCommand(state, word0, word1)) {
            return false;
        }
    }
    return false;
}

static bool ConvertFormatFlags(uint32_t formatFlags, TextureFormat* format)
{
    switch (formatFlags) {
        case 0x20:
            format->format = TEXTURE_FORMAT_I;
            format->size = 0;
            return true;
        case 0x40:
            format->format = TEXTURE_FORMAT_I;
            format->size = 1;
            return true;
        case 0x80:
            format->format = TEXTURE_FORMAT_IA;
            format->size = 0;
            return true;
        case 0x100:
            format->format = TEXTURE_FORMAT_IA;
            format->size = 1;
            return true;
        case 0x400:
            format->format = TEXTURE_FORMAT_RGBA;
            format->size = 2;
            return true;
        case 0x800:
            format->format = TEXTURE_FORMAT_RGBA;
            format->size = TEXEL_SIZE_32BIT;
            return true;
        default:
            return false;
    }
}

/* A few sprites (gradients) carry no lists: one texture per frame filling the canvas. */
static bool DecodeRawFrame(const uint8_t* asset, size_t size, const SpriteHeader* header,
                           const SpriteFrameEntry* entry, uint8_t* canvas)
{
    TextureFormat format = { 0 };
    if (!ConvertFormatFlags(header->formatFlags, &format)) {
        return false;
    }
    format.width = header->width;
    format.height = header->height;
    uint32_t address = header->textureBase + entry->texelOffset;
    if (!IsRangeInside(size, address, GetTextureByteSize(&format))) {
        return false;
    }
    return DecodeTexture(&format, asset + address, NULL, canvas);
}

static bool DecodeFrame(const uint8_t* asset, size_t size, const SpriteHeader* header, uint32_t frame,
                        uint8_t* canvas)
{
    SpriteFrameEntry entry = ReadFrameEntry(asset, frame);
    if (header->listBase == 0) {
        return DecodeRawFrame(asset, size, header, &entry, canvas);
    }
    ListState state;
    memset(&state, 0, sizeof(state));
    state.asset = asset;
    state.assetSize = size;
    state.header = header;
    state.entry = &entry;
    state.canvas = canvas;
    return ReplayFrameList(&state);
}

static void FreeFrames(BtTexture* frames, uint32_t frameCount)
{
    if (frames == NULL) {
        return;
    }
    for (uint32_t frame = 0; frame < frameCount; frame++) {
        free((void*)frames[frame].rgba);
    }
    free(frames);
}

static BtTexture* DecodeSprite(int32_t assetId, uint32_t* outFrameCount)
{
    size_t size = 0;
    const uint8_t* asset = GetAsset(assetId, &size);
    SpriteHeader header;
    if (asset == NULL || GetAssetType(assetId) != ASSET_TYPE_SPRITE || !ReadSpriteHeader(asset, size, &header)) {
        return NULL;
    }
    BtTexture* frames = calloc(header.frameCount, sizeof(BtTexture));
    if (frames == NULL) {
        return NULL;
    }
    for (uint32_t frame = 0; frame < header.frameCount; frame++) {
        uint8_t* canvas = calloc((size_t)header.width * header.height, 4);
        frames[frame].width = header.width;
        frames[frame].height = header.height;
        frames[frame].wrapFlags = BT_TEXTURE_CLAMP_S | BT_TEXTURE_CLAMP_T;
        frames[frame].rgba = canvas;
        if (canvas == NULL || !DecodeFrame(asset, size, &header, frame, canvas)) {
            LogMessage(BT_LOG_WARNING, "sprite 0x%X: frame %u could not be decoded", assetId, frame);
            FreeFrames(frames, header.frameCount);
            return NULL;
        }
    }
    *outFrameCount = header.frameCount;
    return frames;
}

/* Decodes on first use; failures are remembered as sprites without frames. */
static const DecodedSprite* FindDecodedSprite(int32_t assetId)
{
    for (uint32_t index = 0; index < decodedSpriteCount; index++) {
        if (decodedSprites[index].assetId == assetId) {
            return &decodedSprites[index];
        }
    }
    if (!AreRomAssetsLoaded()) {
        return NULL;
    }
    DecodedSprite* grown = realloc(decodedSprites, (decodedSpriteCount + 1) * sizeof(DecodedSprite));
    if (grown == NULL) {
        return NULL;
    }
    decodedSprites = grown;
    DecodedSprite* sprite = &decodedSprites[decodedSpriteCount++];
    sprite->assetId = assetId;
    sprite->frameCount = 0;
    sprite->frames = DecodeSprite(assetId, &sprite->frameCount);
    return sprite;
}

void FreeSprites(void)
{
    for (uint32_t index = 0; index < decodedSpriteCount; index++) {
        FreeFrames(decodedSprites[index].frames, decodedSprites[index].frameCount);
    }
    free(decodedSprites);
    decodedSprites = NULL;
    decodedSpriteCount = 0;
}

uint32_t bt_get_sprite_frame_count(int32_t assetId)
{
    const DecodedSprite* sprite = FindDecodedSprite(assetId);
    return sprite != NULL ? sprite->frameCount : 0;
}

bool bt_get_sprite(int32_t assetId, uint32_t frame, BtTexture* outTexture)
{
    const DecodedSprite* sprite = FindDecodedSprite(assetId);
    if (sprite == NULL || frame >= sprite->frameCount || outTexture == NULL) {
        return false;
    }
    *outTexture = sprite->frames[frame];
    return true;
}
