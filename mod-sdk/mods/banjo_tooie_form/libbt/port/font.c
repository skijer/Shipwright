#include "generated/entrypoints.h"

#include <stdlib.h>

#include "port.h"
#include "assets.h"
#include "font.h"
#include "texture.h"

/*
 * The game's text fonts (asset type 8, drawn by graphics_drawChar): a glyph table over one texel block.
 * Each glyph is a texture of its own row stride, of which only the glyph's width is ink.
 */
#define ASSET_TYPE_FONT 0x8
#define FONT_HEADER_SIZE 0xC
#define GLYPH_ENTRY_SIZE 8
#define MAX_GLYPHS 256
#define FIRST_TEXT_CHARACTER 0x21
#define LAST_TEXT_CHARACTER 0x7A
#define DIGIT_GLYPH_COUNT 11
#define DIGIT_FALLBACK_GLYPH 11
#define TEXTURE_FORMAT_RGBA 0
#define TEXTURE_FORMAT_IA 3
#define TEXTURE_FORMAT_I 4

typedef struct FontAsset {
    BtFont font;
    int32_t assetId;
} FontAsset;

/* D_8011B560; font 1 picks its glyphs through a table the game builds at boot, font 2 has no asset. */
static const FontAsset kFontAssets[] = {
    { BT_FONT_TEXT, 0xC21 },
    { BT_FONT_DIGITS, 0xC23 },
};

typedef struct DecodedFont {
    BtFont font;
    uint32_t glyphCount;
    BtTexture* glyphs;
} DecodedFont;

static DecodedFont decodedFonts[sizeof(kFontAssets) / sizeof(kFontAssets[0])];
static uint32_t decodedFontCount;

/* func_800D35D0 for the fonts libbt decodes; -1 when the font has no glyph for it. */
static int32_t FindGlyphIndex(BtFont font, char character)
{
    int32_t code = (unsigned char)character;
    if (font == BT_FONT_TEXT) {
        return (code >= FIRST_TEXT_CHARACTER && code <= LAST_TEXT_CHARACTER) ? code - FIRST_TEXT_CHARACTER : -1;
    }
    if (code >= '0' && code < '0' + DIGIT_GLYPH_COUNT) {
        return code - '0';
    }
    return DIGIT_FALLBACK_GLYPH;
}

static bool ConvertFontFormat(uint32_t formatFlags, TextureFormat* format)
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
        case 0x100:
            format->format = TEXTURE_FORMAT_IA;
            format->size = 1;
            return true;
        case 0x200:
            format->format = TEXTURE_FORMAT_IA;
            format->size = 2;
            return true;
        case 0x800:
            format->format = TEXTURE_FORMAT_RGBA;
            format->size = 3;
            return true;
        default:
            return false;
    }
}

static void FreeGlyphs(BtTexture* glyphs, uint32_t glyphCount)
{
    if (glyphs == NULL) {
        return;
    }
    for (uint32_t glyph = 0; glyph < glyphCount; glyph++) {
        free((void*)glyphs[glyph].rgba);
    }
    free(glyphs);
}

/*
 * The stride-wide texture decodes whole, then the ink columns are kept. An odd ink width gains a clear column, so
 * RGBA8 rows stay a multiple of 8 bytes, as N64-style texture loads need.
 */
static bool DecodeGlyph(const uint8_t* asset, size_t size, TextureFormat format, uint32_t texelBase,
                        const uint8_t* entry, BtTexture* outGlyph)
{
    format.width = entry[0];
    format.height = entry[1];
    uint32_t inkWidth = entry[2];
    uint32_t inkHeight = entry[3];
    uint32_t glyphWidth = (inkWidth + 1u) & ~1u;
    uint32_t address = texelBase + ReadBigEndian32(entry + 4);
    size_t byteSize = GetTextureByteSize(&format);
    if (inkWidth == 0 || inkWidth > format.width || inkHeight > format.height || address > size ||
        byteSize > size - address) {
        return false;
    }
    uint8_t* stride = malloc((size_t)format.width * format.height * 4);
    uint8_t* ink = calloc((size_t)glyphWidth * inkHeight, 4);
    if (stride == NULL || ink == NULL || !DecodeTexture(&format, asset + address, NULL, stride)) {
        free(stride);
        free(ink);
        return false;
    }
    for (uint32_t row = 0; row < inkHeight; row++) {
        for (uint32_t byte = 0; byte < inkWidth * 4; byte++) {
            ink[row * glyphWidth * 4 + byte] = stride[row * format.width * 4 + byte];
        }
    }
    free(stride);
    outGlyph->width = glyphWidth;
    outGlyph->height = inkHeight;
    outGlyph->wrapFlags = BT_TEXTURE_CLAMP_S | BT_TEXTURE_CLAMP_T;
    outGlyph->rgba = ink;
    return true;
}

static BtTexture* DecodeFont(int32_t assetId, uint32_t* outGlyphCount)
{
    size_t size = 0;
    const uint8_t* asset = GetAsset(assetId, &size);
    TextureFormat format = { 0 };
    if (asset == NULL || GetAssetType(assetId) != ASSET_TYPE_FONT || size < FONT_HEADER_SIZE ||
        !ConvertFontFormat(ReadBigEndian16(asset + 2), &format)) {
        return NULL;
    }
    uint32_t glyphCount = ReadBigEndian16(asset);
    uint32_t texelBase = ReadBigEndian32(asset + 8);
    if (glyphCount == 0 || glyphCount > MAX_GLYPHS || FONT_HEADER_SIZE + glyphCount * GLYPH_ENTRY_SIZE > size) {
        return NULL;
    }
    BtTexture* glyphs = calloc(glyphCount, sizeof(BtTexture));
    if (glyphs == NULL) {
        return NULL;
    }
    for (uint32_t glyph = 0; glyph < glyphCount; glyph++) {
        const uint8_t* entry = asset + FONT_HEADER_SIZE + glyph * GLYPH_ENTRY_SIZE;
        if (!DecodeGlyph(asset, size, format, texelBase, entry, &glyphs[glyph])) {
            LogMessage(BT_LOG_WARNING, "font 0x%X: glyph %u could not be decoded", assetId, glyph);
            FreeGlyphs(glyphs, glyphCount);
            return NULL;
        }
    }
    *outGlyphCount = glyphCount;
    return glyphs;
}

static int32_t FindFontAsset(BtFont font)
{
    for (uint32_t index = 0; index < sizeof(kFontAssets) / sizeof(kFontAssets[0]); index++) {
        if (kFontAssets[index].font == font) {
            return kFontAssets[index].assetId;
        }
    }
    return -1;
}

/* Decodes on first use; failures are remembered as fonts without glyphs. */
static const DecodedFont* FindDecodedFont(BtFont font)
{
    for (uint32_t index = 0; index < decodedFontCount; index++) {
        if (decodedFonts[index].font == font) {
            return &decodedFonts[index];
        }
    }
    int32_t assetId = FindFontAsset(font);
    if (assetId < 0 || !AreRomAssetsLoaded()) {
        return NULL;
    }
    DecodedFont* decoded = &decodedFonts[decodedFontCount++];
    decoded->font = font;
    decoded->glyphCount = 0;
    decoded->glyphs = DecodeFont(assetId, &decoded->glyphCount);
    return decoded;
}

void FreeFonts(void)
{
    for (uint32_t index = 0; index < decodedFontCount; index++) {
        FreeGlyphs(decodedFonts[index].glyphs, decodedFonts[index].glyphCount);
    }
    decodedFontCount = 0;
}

bool bt_get_font_glyph(BtFont font, char character, BtTexture* outGlyph)
{
    const DecodedFont* decoded = FindDecodedFont(font);
    int32_t glyph = FindGlyphIndex(font, character);
    if (decoded == NULL || outGlyph == NULL || glyph < 0 || (uint32_t)glyph >= decoded->glyphCount) {
        return false;
    }
    *outGlyph = decoded->glyphs[glyph];
    return true;
}

bool GetFontGlyphMetrics(BtFont font, char character, uint32_t* outInkWidth, uint32_t* outCellHeight)
{
    const DecodedFont* decoded = FindDecodedFont(font);
    int32_t glyph = FindGlyphIndex(font, character);
    size_t size = 0;
    const uint8_t* asset = GetAsset(FindFontAsset(font), &size);
    if (decoded == NULL || glyph < 0 || (uint32_t)glyph >= decoded->glyphCount || asset == NULL) {
        return false;
    }
    const uint8_t* entry = asset + FONT_HEADER_SIZE + glyph * GLYPH_ENTRY_SIZE;
    *outCellHeight = entry[1];
    *outInkWidth = entry[2];
    return true;
}
