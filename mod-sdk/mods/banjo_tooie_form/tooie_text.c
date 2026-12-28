#include "tooie_text.h"

#include <ctype.h>
#include <string.h>

#define SPACE_WIDTH 8.0f
#define GLYPH_GAP 1.0f
#define GLYPH_HEIGHT 14.0f
#define SPELLED_SIZE 128
#define FIRST_CHARACTER 33
#define CHARACTER_COUNT (127 - FIRST_CHARACTER)
#define MAX_GLYPH_TEXELS (16 * 16)
#define RGBA32_BYTES 4
#define SHADOW_OFFSET 1.0f
#define SHADOW_ALPHA_SHARE 0.7f

typedef enum TextFill {
    TEXT_FILL_GOLD,
    TEXT_FILL_BLUE,
    TEXT_FILL_COUNT,
} TextFill;

// A glyph cut out of a fill sprite, made once from the ROM's two images.
typedef struct FilledGlyph {
    bool isMade;
    uint32_t width;
    uint32_t height;
    uint8_t rgba[MAX_GLYPH_TEXELS * RGBA32_BYTES];
} FilledGlyph;

static const int32_t kFillSprites[TEXT_FILL_COUNT] = {
    [TEXT_FILL_GOLD] = TOOIE_TEXT_FILL_GOLD,
    [TEXT_FILL_BLUE] = TOOIE_TEXT_FILL_BLUE,
};

static FilledGlyph sFilledGlyphs[TEXT_FILL_COUNT][CHARACTER_COUNT];

// The font has capitals only: lowercase slots hold accented letters, and symbols it lacks come out as an 'A'.
static void SpellForFont(const char* text, char* out) {
    size_t length = 0;

    for (const char* character = text; *character != '\0' && length + 4 < SPELLED_SIZE; character++) {
        if (*character == '&') {
            memcpy(&out[length], "AND", 3);
            length += 3;
            continue;
        }
        out[length++] = (char)toupper((unsigned char)*character);
    }
    out[length] = '\0';
}

static float GetScale(float scale) {
    return (scale > 0.0f) ? scale : TOOIE_TEXT_SCALE;
}

static float MeasureGlyph(char character, float scale) {
    BtTexture glyph;

    if (character == ' ' || !bt_get_font_glyph(BT_FONT_TEXT, character, &glyph)) {
        return SPACE_WIDTH * scale;
    }
    return glyph.width * scale;
}

static float MeasureSpelled(const char* spelled, float scale) {
    float width = 0.0f;

    for (const char* character = spelled; *character != '\0'; character++) {
        width += MeasureGlyph(*character, scale) + GLYPH_GAP * scale / TOOIE_TEXT_SCALE;
    }
    return width;
}

float TooieText_Measure(const char* text, float scale) {
    char spelled[SPELLED_SIZE];

    SpellForFont(text, spelled);
    return MeasureSpelled(spelled, GetScale(scale));
}

float TooieText_GetLineHeight(float scale) {
    return GLYPH_HEIGHT * GetScale(scale);
}

static int32_t FindFill(int32_t fillSprite) {
    for (int32_t fill = 0; fill < TEXT_FILL_COUNT; fill++) {
        if (kFillSprites[fill] == fillSprite) {
            return fill;
        }
    }
    return -1;
}

// The fill spans the glyph's height and repeats across, as the game's text pattern does.
static void CutGlyph(const BtTexture* glyph, const BtTexture* fill, FilledGlyph* out) {
    out->width = glyph->width;
    out->height = glyph->height;
    for (uint32_t y = 0; y < glyph->height; y++) {
        for (uint32_t x = 0; x < glyph->width; x++) {
            const uint8_t* letter = &glyph->rgba[(y * glyph->width + x) * RGBA32_BYTES];
            const uint32_t fillY = y * fill->height / glyph->height;
            const uint32_t fillX = (x * fill->height / glyph->height) % fill->width;
            const uint8_t* paint = &fill->rgba[(fillY * fill->width + fillX) * RGBA32_BYTES];
            uint8_t* texel = &out->rgba[(y * glyph->width + x) * RGBA32_BYTES];

            for (int32_t channel = 0; channel < 3; channel++) {
                texel[channel] = (uint8_t)(letter[channel] * paint[channel] / 255);
            }
            texel[3] = letter[3];
        }
    }
    out->isMade = true;
}

static bool ReadFilledGlyph(char character, int32_t fillSprite, BtTexture* outGlyph) {
    const int32_t fill = FindFill(fillSprite);
    const int32_t slot = (unsigned char)character - FIRST_CHARACTER;
    BtTexture paint;

    if (fill < 0 || slot < 0 || slot >= CHARACTER_COUNT || !bt_get_sprite(fillSprite, 0, &paint)) {
        return false;
    }

    FilledGlyph* filled = &sFilledGlyphs[fill][slot];

    if (!filled->isMade) {
        if (outGlyph->width * outGlyph->height > MAX_GLYPH_TEXELS) {
            return false;
        }
        CutGlyph(outGlyph, &paint, filled);
    }
    outGlyph->rgba = filled->rgba;
    return true;
}

static void DrawGlyphTexture(Gfx** gfx, const BtTexture* glyph, float left, float top, float scale, Color_RGBA8 color) {
    const int32_t step = (int32_t)((1 << 10) / scale);

    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, color.r, color.g, color.b, color.a);
    gDPLoadTextureBlock((*gfx)++, (void*)glyph->rgba, G_IM_FMT_RGBA, G_IM_SIZ_32b, glyph->width, glyph->height, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, (s32)(left * 4.0f), (s32)(top * 4.0f),
                            (s32)((left + glyph->width * scale) * 4.0f), (s32)((top + glyph->height * scale) * 4.0f),
                            G_TX_RENDERTILE, 0, 0, step, step);
}

static void DrawGlyph(Gfx** gfx, const TooieText* text, char character, float left, float top, float scale) {
    BtTexture glyph;

    if (!bt_get_font_glyph(BT_FONT_TEXT, character, &glyph)) {
        return;
    }
    if (text->hasShadow) {
        const Color_RGBA8 shadow = { 0, 0, 0, (uint8_t)(text->color.a * SHADOW_ALPHA_SHARE) };

        DrawGlyphTexture(gfx, &glyph, left + SHADOW_OFFSET, top + SHADOW_OFFSET, scale, shadow);
    }
    if (text->fill != TOOIE_TEXT_FILL_NONE) {
        ReadFilledGlyph(character, text->fill, &glyph);
    }
    DrawGlyphTexture(gfx, &glyph, left, top, scale, text->color);
}

static float FindLeft(const TooieText* text, float width) {
    switch (text->align) {
        case TOOIE_TEXT_CENTER:
            return text->x - width * 0.5f;
        case TOOIE_TEXT_RIGHT:
            return text->x - width;
        default:
            return text->x;
    }
}

void TooieText_Draw(Gfx** gfx, const TooieText* text) {
    char spelled[SPELLED_SIZE];

    SpellForFont(text->text, spelled);

    const float baseScale = GetScale(text->scale);
    const float fullWidth = MeasureSpelled(spelled, baseScale);
    const bool isTooWide = text->maxWidth > 0.0f && fullWidth > text->maxWidth;
    const float scale = isTooWide ? baseScale * text->maxWidth / fullWidth : baseScale;
    const float top = text->top + (baseScale - scale) * GLYPH_HEIGHT * 0.5f;
    float x = FindLeft(text, isTooWide ? text->maxWidth : fullWidth);

    Gfx_SetupDL_39Ptr(gfx);
    for (const char* character = spelled; *character != '\0'; character++) {
        if (*character != ' ') {
            DrawGlyph(gfx, text, *character, x, top, scale);
        }
        x += MeasureGlyph(*character, scale) + GLYPH_GAP * scale / TOOIE_TEXT_SCALE;
    }
}
