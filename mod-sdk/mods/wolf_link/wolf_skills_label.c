// The wolf's button words, spelt the way rayman_hud_label.c spells Rayman's: letters cut from the player's own
// do-action textures, set on a 32x32 icon so the HUD draws them where an item icon would go. MM's English labels
// are OoT's, texel for texel.
#include "wolf_skills_label.h"

#include <stdio.h>
#include <string.h>

#include <libultraship/bridge/resourcebridge.h>

#define LABEL_WIDTH 48
#define LABEL_HEIGHT 16
#define LABEL_BYTES (LABEL_WIDTH * LABEL_HEIGHT / 2)
#define ICON_SIZE 32
#define ICON_TOP ((ICON_SIZE - LABEL_HEIGHT) / 2)
#define ICON_TEXT_WIDTH (ICON_SIZE - 2)
#define GLYPH_GAP 1
#define MAX_GLYPHS 12
#define PATH_SIZE 96

#ifdef S2H_MOD
#define SOURCE_LABEL_PATH "do_action_static/gDoAction%sENGTex"
#else
#define SOURCE_LABEL_PATH "textures/do_action_static/g%sDoActionENGTex"
#endif

// OoT's LANGUAGE_* order, which the words table keeps in both games.
typedef enum {
    WORD_LANGUAGE_ENG,
    WORD_LANGUAGE_GER,
    WORD_LANGUAGE_FRA,
    WORD_LANGUAGE_JPN,
    WORD_LANGUAGE_COUNT,
} WordLanguage;

typedef struct {
    const char* text;
    const char* sourceLabel;
    uint8_t x;
    uint8_t width;
    const char* const* overlay;
} Glyph;

typedef enum {
    COMPOSE_PENDING,
    COMPOSE_READY,
    COMPOSE_FAILED,
} ComposeState;

// No English label holds these: H, plus rayman_hud_label.c's L and g.
static const char* const kCapitalL[LABEL_HEIGHT] = {
    "", "", "", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "####", "####", "", "", "",
};
static const char* const kSmallG[LABEL_HEIGHT] = {
    "", "", "", "", "", ".###", "##.#", "#..#", "#..#", "#..#", "####", ".###", "...#", "###.", "", "",
};
static const char* const kCapitalH[LABEL_HEIGHT] = {
    "",       "",       "",       "##..##", "##..##", "##..##", "##..##", "######",
    "######", "##..##", "##..##", "##..##", "##..##", "",       "",       "",
};

static const Glyph kGlyphs[] = {
    { "C", "Check", 12, 4, NULL }, { "D", "Dive", 16, 5, NULL },   { "F", "Faster", 11, 4, NULL },
    { "G", "Grab", 15, 5, NULL },  { "H", NULL, 0, 6, kCapitalH }, { "L", NULL, 0, 4, kCapitalL },
    { "S", "Stop", 15, 4, NULL },  { "a", "Attack", 23, 4, NULL }, { "b", "Climb", 30, 4, NULL },
    { "e", "Check", 22, 4, NULL }, { "g", NULL, 0, 4, kSmallG },   { "i", "Climb", 22, 1, NULL },
    { "k", "Check", 32, 4, NULL }, { "l", "Climb", 19, 2, NULL },  { "n", "Down", 31, 5, NULL },
    { "o", "Down", 20, 4, NULL },  { "r", "Return", 30, 3, NULL }, { "s", "Faster", 21, 4, NULL },
    { "u", "Jump", 19, 4, NULL },  { "w", "Down", 25, 5, NULL },
};

// Japanese spells the English words.
static const char* const kWords[WOLF_WORD_COUNT][WORD_LANGUAGE_COUNT] = {
    [WOLF_WORD_SENSE] = { "Sense", "Sinne", "Flairer", "Sense" },
    [WOLF_WORD_DIG] = { "Dig", "Graben", "Fouir", "Dig" },
    [WOLF_WORD_HOWL] = { "Howl", "Heulen", "Hurler", "Howl" },
    [WOLF_WORD_LINK] = { "Link", "Link", "Link", "Link" },
};

static uint32_t sTextures[WOLF_WORD_COUNT][WORD_LANGUAGE_COUNT][ICON_SIZE * ICON_SIZE];
static ComposeState sStates[WOLF_WORD_COUNT][WORD_LANGUAGE_COUNT];

static const Glyph* FindGlyph(const char* text) {
    for (size_t index = 0; index < ARRAY_COUNT(kGlyphs); index++) {
        if (strncmp(text, kGlyphs[index].text, strlen(kGlyphs[index].text)) == 0) {
            return &kGlyphs[index];
        }
    }
    return NULL;
}

static int32_t SpellWord(const char* word, const Glyph** glyphs) {
    int32_t count = 0;

    while (*word != '\0' && count < MAX_GLYPHS) {
        const Glyph* glyph = FindGlyph(word);

        if (glyph == NULL) {
            return 0;
        }
        glyphs[count++] = glyph;
        word += strlen(glyph->text);
    }
    return (*word == '\0') ? count : 0;
}

static bool IsWhite(const uint8_t* ia4, int32_t x, int32_t y) {
    const uint8_t byte = ia4[(y * LABEL_WIDTH + x) / 2];
    const uint8_t texel = (x % 2 == 0) ? (byte >> 4) : (byte & 0xF);

    return (texel & 1) && (texel >> 1) >= 4;
}

static const uint8_t* LoadSourceLabel(const char* label) {
    char path[PATH_SIZE];

    snprintf(path, sizeof(path), SOURCE_LABEL_PATH, label);
    if (ResourceGetTexSizeByName(path) < LABEL_BYTES) {
        return NULL;
    }
    return ResourceGetDataByName(path);
}

static bool StampGlyph(const Glyph* glyph, int32_t left, bool fill[LABEL_HEIGHT][ICON_SIZE]) {
    const uint8_t* source = (glyph->sourceLabel != NULL) ? LoadSourceLabel(glyph->sourceLabel) : NULL;

    if (glyph->sourceLabel != NULL && source == NULL) {
        return false;
    }
    for (int32_t y = 0; y < LABEL_HEIGHT; y++) {
        const char* overlayRow = (glyph->overlay != NULL) ? glyph->overlay[y] : "";

        for (int32_t x = 0; x < glyph->width; x++) {
            const bool isSourceWhite = source != NULL && IsWhite(source, glyph->x + x, y);
            const bool isOverlayWhite = x < (int32_t)strlen(overlayRow) && overlayRow[x] == '#';

            fill[y][left + x] |= isSourceWhite || isOverlayWhite;
        }
    }
    return true;
}

static bool IsOutline(bool fill[LABEL_HEIGHT][ICON_SIZE], int32_t x, int32_t y) {
    for (int32_t dy = -1; dy <= 1; dy++) {
        for (int32_t dx = -1; dx <= 1; dx++) {
            const int32_t nx = x + dx;
            const int32_t ny = y + dy;

            if (nx >= 0 && nx < ICON_SIZE && ny >= 0 && ny < LABEL_HEIGHT && fill[ny][nx]) {
                return true;
            }
        }
    }
    return false;
}

// RGBA32 texels are R, G, B, A in byte order.
static uint32_t PackRgba(uint8_t value, uint8_t alpha) {
    const uint8_t bytes[4] = { value, value, value, alpha };
    uint32_t texel;

    memcpy(&texel, bytes, sizeof(texel));
    return texel;
}

static void EncodeIcon(bool fill[LABEL_HEIGHT][ICON_SIZE], uint32_t* icon) {
    memset(icon, 0, ICON_SIZE * ICON_SIZE * sizeof(uint32_t));
    for (int32_t y = 0; y < LABEL_HEIGHT; y++) {
        for (int32_t x = 0; x < ICON_SIZE; x++) {
            uint32_t* texel = &icon[(ICON_TOP + y) * ICON_SIZE + x];

            if (fill[y][x]) {
                *texel = PackRgba(0xFF, 0xFF);
            } else if (IsOutline(fill, x, y)) {
                *texel = PackRgba(0x00, 0xFF);
            }
        }
    }
}

// Centred like OoT's own labels, one outline column between letters.
static bool ComposeWord(const char* word, uint32_t* icon) {
    const Glyph* glyphs[MAX_GLYPHS];
    const int32_t count = SpellWord(word, glyphs);
    bool fill[LABEL_HEIGHT][ICON_SIZE] = { 0 };
    int32_t width = (count > 0) ? -GLYPH_GAP : 0;

    for (int32_t index = 0; index < count; index++) {
        width += glyphs[index]->width + GLYPH_GAP;
    }
    if (count == 0 || width > ICON_TEXT_WIDTH) {
        return false;
    }

    int32_t left = (ICON_SIZE - width) / 2;

    for (int32_t index = 0; index < count; index++) {
        if (!StampGlyph(glyphs[index], left, fill)) {
            return false;
        }
        left += glyphs[index]->width + GLYPH_GAP;
    }
    EncodeIcon(fill, icon);
    return true;
}

#ifdef S2H_MOD
static WordLanguage GetLanguage(void) {
    switch (gSaveContext.options.language) {
        case LANGUAGE_JPN:
            return WORD_LANGUAGE_JPN;
        case LANGUAGE_GER:
            return WORD_LANGUAGE_GER;
        case LANGUAGE_FRE:
            return WORD_LANGUAGE_FRA;
        default:
            return WORD_LANGUAGE_ENG;
    }
}
#else
static WordLanguage GetLanguage(void) {
    return (gSaveContext.language < WORD_LANGUAGE_COUNT) ? gSaveContext.language : WORD_LANGUAGE_ENG;
}
#endif

const char* GetWolfButtonWordTexture(WolfButtonWord word) {
    if (word >= WOLF_WORD_COUNT) {
        return NULL;
    }

    const WordLanguage language = GetLanguage();
    uint32_t* texture = sTextures[word][language];
    ComposeState* state = &sStates[word][language];

    if (*state == COMPOSE_PENDING) {
        const bool isComposed =
            ComposeWord(kWords[word][language], texture) || ComposeWord(kWords[word][WORD_LANGUAGE_ENG], texture);

        *state = isComposed ? COMPOSE_READY : COMPOSE_FAILED;
    }
    return (*state == COMPOSE_READY) ? (const char*)texture : NULL;
}
