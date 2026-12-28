#include "bk_sprite.h"

#include <stdlib.h>
#include <string.h>

#include "bk_assets.h"
#include "bk_bytes.h"

// BKSprite, BKSpriteFrame and BKSpriteTextureBlock of the decompilation (structs.h).
#define SPRITE_HEADER_SIZE 16
#define SPRITE_TYPE_CI4 0x1
#define FRAME_HEADER_SIZE 20
#define BLOCK_HEADER_SIZE 8
#define PALETTE_COLORS 16
#define PALETTE_SIZE (PALETTE_COLORS * 2)
#define MAX_FRAMES 64
// A CI4 canvas this large still fits half of TMEM, beside its palette.
#define MAX_CANVAS 64

typedef struct TextureBlock {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    const uint8_t* texels;
} TextureBlock;

static uint32_t AlignTo8(uint32_t offset) {
    return (offset + 7u) & ~7u;
}

static uint8_t ReadTexel(const uint8_t* row, int32_t x) {
    return (x % 2 == 0) ? row[x / 2] >> 4 : row[x / 2] & 0xF;
}

static void WriteTexel(uint8_t* row, int32_t x, uint8_t texel) {
    if (x % 2 == 0) {
        row[x / 2] = (uint8_t)((row[x / 2] & 0xF) | (texel << 4));
    } else {
        row[x / 2] = (uint8_t)((row[x / 2] & 0xF0) | texel);
    }
}

static uint8_t FindClearColor(const uint8_t* palette) {
    for (uint8_t color = 0; color < PALETTE_COLORS; color++) {
        if ((BkBytes_U16(palette + color * 2) & 1) == 0) {
            return color;
        }
    }
    return 0;
}

static void CopyBlock(const BkSprite* sprite, uint8_t* pixels, const TextureBlock* block) {
    const int32_t sourceStride = (block->width + 1) / 2;

    for (int32_t y = 0; y < block->height; y++) {
        for (int32_t x = 0; x < block->width; x++) {
            const int32_t canvasX = block->x + x;
            const int32_t canvasY = block->y + y;

            if (canvasX < 0 || canvasX >= sprite->width || canvasY < 0 || canvasY >= sprite->height) {
                continue;
            }
            WriteTexel(pixels + canvasY * (sprite->width / 2), canvasX, ReadTexel(block->texels + y * sourceStride, x));
        }
    }
}

static bool ComposeBlocks(const BkSprite* sprite, uint8_t* pixels, uint32_t offset, uint32_t size, int32_t blockCount) {
    for (int32_t index = 0; index < blockCount; index++) {
        if (offset + BLOCK_HEADER_SIZE > size) {
            return false;
        }

        const uint8_t* header = sprite->data + offset;
        const uint32_t texelOffset = AlignTo8(offset + BLOCK_HEADER_SIZE);
        const TextureBlock block = { BkBytes_S16(header), BkBytes_S16(header + 2), BkBytes_S16(header + 4),
                                     BkBytes_S16(header + 6), sprite->data + texelOffset };

        if (block.width <= 0 || block.width > MAX_CANVAS || block.height <= 0 || block.height > MAX_CANVAS) {
            return false;
        }

        const uint32_t texelSize = (uint32_t)((block.width + 1) / 2 * block.height);

        if (texelOffset + texelSize > size) {
            return false;
        }
        CopyBlock(sprite, pixels, &block);
        offset = texelOffset + texelSize;
    }
    return true;
}

static bool LoadFrame(BkSprite* sprite, uint32_t index, uint32_t size) {
    BkSpriteFrame* frame = &sprite->frames[index];
    const uint32_t framesStart = SPRITE_HEADER_SIZE + sprite->frameCount * 4;
    const uint32_t offset = framesStart + BkBytes_U32(sprite->data + SPRITE_HEADER_SIZE + index * 4);
    const uint32_t paletteOffset = AlignTo8(offset + FRAME_HEADER_SIZE);

    if (paletteOffset < framesStart || paletteOffset + PALETTE_SIZE > size) {
        return false;
    }

    const uint8_t* header = sprite->data + offset;
    const uint16_t width = BkBytes_U16(header + 4);
    const uint16_t height = BkBytes_U16(header + 6);

    if (index == 0) {
        sprite->width = width;
        sprite->height = height;
    }
    if (width != sprite->width || height != sprite->height || width == 0 || width > MAX_CANVAS || width % 16 != 0 ||
        height == 0 || height > MAX_CANVAS) {
        return false;
    }
    frame->originX = BkBytes_S16(header);
    frame->originY = BkBytes_S16(header + 2);
    frame->palette = sprite->data + paletteOffset;
    frame->pixels = malloc(width / 2 * height);
    if (frame->pixels == NULL) {
        return false;
    }
    memset(frame->pixels, FindClearColor(frame->palette) * 0x11, width / 2 * height);
    return ComposeBlocks(sprite, frame->pixels, paletteOffset + PALETTE_SIZE, size, BkBytes_S16(header + 8));
}

static bool LoadFrames(BkSprite* sprite, uint32_t size) {
    if (size < SPRITE_HEADER_SIZE || (BkBytes_U16(sprite->data + 2) & SPRITE_TYPE_CI4) == 0) {
        return false;
    }

    const uint32_t frameCount = BkBytes_U16(sprite->data);

    if (frameCount == 0 || frameCount > MAX_FRAMES || SPRITE_HEADER_SIZE + frameCount * 4 > size) {
        return false;
    }
    sprite->canvasUnits = BkBytes_S16(sprite->data + 8);
    sprite->frames = calloc(frameCount, sizeof(BkSpriteFrame));
    if (sprite->frames == NULL) {
        return false;
    }
    sprite->frameCount = frameCount;
    for (uint32_t index = 0; index < frameCount; index++) {
        if (!LoadFrame(sprite, index, size)) {
            return false;
        }
    }
    return true;
}

bool BkSprite_Load(BkSprite* sprite, uint16_t assetId) {
    uint32_t size = 0;

    *sprite = (BkSprite){ 0 };
    sprite->data = BkAssets_Load(assetId, &size);
    if (sprite->data != NULL && LoadFrames(sprite, size)) {
        return true;
    }
    BkSprite_Free(sprite);
    return false;
}

void BkSprite_Free(BkSprite* sprite) {
    for (uint32_t index = 0; index < sprite->frameCount; index++) {
        free(sprite->frames[index].pixels);
    }
    free(sprite->frames);
    free(sprite->data);
    *sprite = (BkSprite){ 0 };
}
