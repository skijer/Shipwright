#include "bk_font.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bk_assets.h"
#include "bk_bytes.h"
#include "bk_rom.h"

// core2/font/print.c: the letters' masks and the picture that fills them.
#define SPRITE_BOLD_LETTERS 0x6EC
#define SPRITE_ORANGE_GRADIENT 0x6EE
#define SPRITE_HEADER_SIZE 16
#define FRAME_HEADER_SIZE 20
#define BLOCK_HEADER_SIZE 8
#define RGBA32_BYTES 4
#define RGBA16_BYTES 2
// The mask's first glyph is a colon; A to Z follow it.
#define FIRST_LETTER_BLOCK 1
#define LETTER_COUNT 26
#define MAX_LETTER_SIZE 32
#define VISIBLE_ALPHA 0x40
// Neighbours share their dark outlines.
#define LETTER_GAP (-1.0f)

typedef struct Block {
    int32_t width;
    int32_t height;
    uint8_t* texels;
} Block;

typedef struct Letter {
    Block block;
    // The columns that show, without the mask's empty margins.
    int32_t left;
    int32_t width;
} Letter;

static Letter sLetters[LETTER_COUNT];
static bool sIsLoaded;

static uint32_t AlignTo8(uint32_t offset) {
    return (offset + 7u) & ~7u;
}

static bool ReadBlock(uint8_t* data, uint32_t size, int32_t index, uint32_t texelBytes, Block* outBlock) {
    const uint32_t frameCount = BkBytes_U16(data);
    uint32_t offset = SPRITE_HEADER_SIZE + frameCount * 4 + BkBytes_U32(data + SPRITE_HEADER_SIZE) + FRAME_HEADER_SIZE;

    for (int32_t block = 0; block <= index; block++) {
        if (offset + BLOCK_HEADER_SIZE > size) {
            return false;
        }

        const uint32_t texels = AlignTo8(offset + BLOCK_HEADER_SIZE);

        *outBlock = (Block){ BkBytes_S16(data + offset + 4), BkBytes_S16(data + offset + 6), data + texels };
        if (outBlock->width <= 0 || outBlock->width > MAX_LETTER_SIZE || outBlock->height <= 0 ||
            outBlock->height > MAX_LETTER_SIZE) {
            return false;
        }
        offset = texels + outBlock->width * outBlock->height * texelBytes;
    }
    return offset <= size;
}

// print_setBoldFontTexturePixel: the mask's blue is how bright the fill shows there, its alpha stays.
static void PaintTexel(uint8_t* texel, uint16_t fill) {
    const uint8_t brightness = texel[2] / 0x1F;

    texel[0] = (uint8_t)(((fill >> 11) & 0x1F) * brightness);
    texel[1] = (uint8_t)(((fill >> 6) & 0x1F) * brightness);
    texel[2] = (uint8_t)(((fill >> 1) & 0x1F) * brightness);
}

// The renderer misplaces the last rows of a 32-bit texture whose width is not a multiple of 4.
static bool PadLetter(Block* block) {
    const int32_t paddedWidth = (block->width + 3) & ~3;
    uint8_t* padded = calloc(paddedWidth * block->height, RGBA32_BYTES);

    if (padded == NULL) {
        return false;
    }
    for (int32_t y = 0; y < block->height; y++) {
        memcpy(&padded[y * paddedWidth * RGBA32_BYTES], &block->texels[y * block->width * RGBA32_BYTES],
               block->width * RGBA32_BYTES);
    }
    block->texels = padded;
    block->width = paddedWidth;
    return true;
}

static void PaintLetter(Letter* letter, const Block* fill) {
    const Block* block = &letter->block;
    const int32_t fillLeft = (fill->width - block->width) / 2;
    const int32_t fillTop = (fill->height - block->height) / 2;
    int32_t first = block->width;
    int32_t last = -1;

    for (int32_t y = 0; y < block->height; y++) {
        for (int32_t x = 0; x < block->width; x++) {
            uint8_t* texel = &block->texels[(y * block->width + x) * RGBA32_BYTES];
            const int32_t fillX = CLAMP(x + fillLeft, 0, fill->width - 1);
            const int32_t fillY = CLAMP(y + fillTop, 0, fill->height - 1);

            PaintTexel(texel, BkBytes_U16(&fill->texels[(fillY * fill->width + fillX) * RGBA16_BYTES]));
            if (texel[3] >= VISIBLE_ALPHA) {
                first = MIN(first, x);
                last = MAX(last, x);
            }
        }
    }
    letter->left = (last >= 0) ? first : 0;
    letter->width = (last >= 0) ? last - first + 1 : block->width;
}

static bool PaintLetters(uint8_t* mask, uint32_t maskSize, uint8_t* picture, uint32_t pictureSize) {
    Block fill;

    if (!ReadBlock(picture, pictureSize, 0, RGBA16_BYTES, &fill)) {
        return false;
    }
    for (int32_t index = 0; index < LETTER_COUNT; index++) {
        if (!ReadBlock(mask, maskSize, FIRST_LETTER_BLOCK + index, RGBA32_BYTES, &sLetters[index].block) ||
            !PadLetter(&sLetters[index].block)) {
            return false;
        }
        PaintLetter(&sLetters[index], &fill);
    }
    return true;
}

// The painted letters stay loaded for the whole run.
static bool LoadOnce(void) {
    static bool sIsTried = false;

    if (sIsTried || !BkRom_LoadOnce()) {
        return sIsLoaded;
    }
    sIsTried = true;

    uint32_t maskSize = 0;
    uint32_t pictureSize = 0;
    uint8_t* mask = BkAssets_Load(SPRITE_BOLD_LETTERS, &maskSize);
    uint8_t* picture = BkAssets_Load(SPRITE_ORANGE_GRADIENT, &pictureSize);

    sIsLoaded = mask != NULL && picture != NULL && PaintLetters(mask, maskSize, picture, pictureSize);
    free(picture);
    free(mask);
    return sIsLoaded;
}

static const Letter* FindLetter(char character) {
    const int32_t index = toupper((unsigned char)character) - 'A';

    return (index >= 0 && index < LETTER_COUNT) ? &sLetters[index] : NULL;
}

static float MeasureWord(const char* text) {
    float width = -LETTER_GAP;

    for (; *text != '\0'; text++) {
        const Letter* letter = FindLetter(*text);

        width += (letter != NULL) ? letter->width + LETTER_GAP : 0.0f;
    }
    return width;
}

static void DrawLetter(Gfx** gfx, const Letter* letter, float left, float top, float scale) {
    const Block* block = &letter->block;
    const int32_t step = (int32_t)((1 << 10) / scale);

    gDPPipeSync((*gfx)++);
    gDPLoadTextureBlock((*gfx)++, block->texels, G_IM_FMT_RGBA, G_IM_SIZ_32b, block->width, block->height, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, (s32)(left * 4.0f), (s32)(top * 4.0f),
                            (s32)((left + letter->width * scale) * 4.0f), (s32)((top + block->height * scale) * 4.0f),
                            G_TX_RENDERTILE, letter->left * 32, 0, step, step);
}

bool BkFont_DrawWord(Gfx** gfx, const BkFontWord* word) {
    if (!LoadOnce()) {
        return false;
    }

    const float width = MeasureWord(word->text);
    const float height = sLetters[0].block.height;
    const float scale = fminf(word->maxWidth / width, word->maxHeight / height);
    float left = word->centreX - width * scale * 0.5f;

    Gfx_SetupDL_39Ptr(gfx);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, 255, 255, 255, word->alpha);
    for (const char* character = word->text; *character != '\0'; character++) {
        const Letter* letter = FindLetter(*character);

        if (letter != NULL) {
            DrawLetter(gfx, letter, left, word->centreY - height * scale * 0.5f, scale);
            left += (letter->width + LETTER_GAP) * scale;
        }
    }
    return true;
}
