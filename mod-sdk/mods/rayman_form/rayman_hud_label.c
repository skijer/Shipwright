#include "rayman_hud_label.h"

#include <stdio.h>

#include <libultraship/bridge/resourcebridge.h>

#define LABEL_WIDTH 48
#define LABEL_HEIGHT 16
#define LABEL_BYTES (LABEL_WIDTH * LABEL_HEIGHT / 2)
#define LANGUAGE_COUNT 4
#define GLYPH_GAP 1
#define SPACE_WIDTH 2
#define MAX_GLYPHS 12
#define PATH_SIZE 96
#define IA4_WHITE 0xF
#define IA4_OUTLINE 0x1
#define SOURCE_ENG "ENG"
#define SOURCE_JPN "JPN"
// UTF-8, escaped so the compiler's source code page cannot change them.
#define KANA_U "\xE3\x81\x86"
#define KANA_KU "\xE3\x81\x8F"
#define KANA_TSU "\xE3\x81\xA4"
#define KANA_NA "\xE3\x81\xAA"
#define KANA_HA "\xE3\x81\xAF"
#define KANA_MA "\xE3\x81\xBE"
#define A_CIRCUMFLEX "\xC3\xA2"
#define VANILLA_PATH(name, language) "__OTR__textures/do_action_static/g" name "DoAction" language "Tex"
#define VANILLA_LABEL(name)                                                                                     \
    { VANILLA_PATH(name, "ENG"), VANILLA_PATH(name, "GER"), VANILLA_PATH(name, "FRA"), VANILLA_PATH(name, "JPN") }

// A glyph is a column range of one of OoT's do-action labels (the letter's white pixels; the outline is redrawn),
// plus pixels of our own for the few letters no label holds.
typedef struct Glyph {
    const char* text;
    const char* sourceLabel;
    const char* sourceLanguage;
    uint8_t x;
    uint8_t width;
    const char* const* overlay;
} Glyph;

typedef enum ComposeState {
    COMPOSE_PENDING,
    COMPOSE_READY,
    COMPOSE_FAILED,
} ComposeState;

// No label holds these: L is the E of "Enter" without its arms, g the bowl of "Decide"'s d.
static const char* const kCapitalL[LABEL_HEIGHT] = {
    "", "", "", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "#...", "####", "####", "", "", "",
};
static const char* const kSmallG[LABEL_HEIGHT] = {
    "", "", "", "", "", ".###", "##.#", "#..#", "#..#", "#..#", "####", ".###", "...#", "###.", "", "",
};
static const char* const kCircumflex[LABEL_HEIGHT] = {
    "", "", ".##.", "#..#", "", "", "", "", "", "", "", "", "", "", "", "",
};

static const Glyph kGlyphs[] = {
    { " ", NULL, NULL, 0, SPACE_WIDTH, NULL },
    { "E", "Enter", SOURCE_ENG, 13, 4, NULL },
    { "F", "Faster", SOURCE_ENG, 11, 4, NULL },
    { "G", "Grab", SOURCE_ENG, 15, 5, NULL },
    { "L", NULL, NULL, 0, 4, kCapitalL },
    { "N", "Next", SOURCE_ENG, 14, 5, NULL },
    { "P", "PutAway", SOURCE_ENG, 7, 4, NULL },
    { "R", "Return", SOURCE_ENG, 10, 5, NULL },
    { "S", "Save", SOURCE_ENG, 15, 4, NULL },
    { "a", "Attack", SOURCE_ENG, 23, 4, NULL },
    { A_CIRCUMFLEX, "Attack", SOURCE_ENG, 23, 4, kCircumflex },
    { "b", "Climb", SOURCE_ENG, 30, 4, NULL },
    { "c", "Check", SOURCE_ENG, 27, 4, NULL },
    { "d", "Decide", SOURCE_ENG, 29, 4, NULL },
    { "e", "Check", SOURCE_ENG, 22, 4, NULL },
    { "g", NULL, NULL, 0, 4, kSmallG },
    { "h", "Check", SOURCE_ENG, 17, 4, NULL },
    { "i", "Climb", SOURCE_ENG, 22, 1, NULL },
    { "l", "Climb", SOURCE_ENG, 19, 2, NULL },
    { "m", "Climb", SOURCE_ENG, 24, 5, NULL },
    { "n", "Down", SOURCE_ENG, 31, 5, NULL },
    { "o", "Down", SOURCE_ENG, 20, 4, NULL },
    { "p", "Drop", SOURCE_ENG, 29, 4, NULL },
    { "r", "Return", SOURCE_ENG, 30, 3, NULL },
    { "s", "Faster", SOURCE_ENG, 21, 4, NULL },
    { "t", "Return", SOURCE_ENG, 21, 3, NULL },
    { "u", "Jump", SOURCE_ENG, 19, 4, NULL },
    { "v", "Dive", SOURCE_ENG, 24, 4, NULL },
    { "w", "Down", SOURCE_ENG, 25, 5, NULL },
    { "y", "PutAway", SOURCE_ENG, 38, 4, NULL },
    { KANA_U, "PutAway", SOURCE_JPN, 29, 9, NULL },
    { KANA_KU, "Reel", SOURCE_JPN, 25, 8, NULL },
    { KANA_TSU, "Grab", SOURCE_JPN, 8, 9, NULL },
    { KANA_NA, "Throw", SOURCE_JPN, 8, 11, NULL },
    { KANA_HA, "Enter", SOURCE_JPN, 9, 11, NULL },
    { KANA_MA, "Reel", SOURCE_JPN, 15, 9, NULL },
};

// In LANGUAGE_* order, kept to letters OoT's labels hold: "Schweben" (hover), "Nach oben" (upwards) and "Envol";
// the Japanese are uku (float up), mau (soar) and hanatsu (let loose).
static const char* const kWords[RAYMAN_ACTION_COUNT][LANGUAGE_COUNT] = {
    [RAYMAN_ACTION_GLIDE] = { "Glide", "Gleiten", "Planer", KANA_U KANA_KU },
    [RAYMAN_ACTION_FLY] = { "Fly", "Schweben", "Envol", KANA_MA KANA_U },
    [RAYMAN_ACTION_LET_GO] = { "Let go", "Loslassen", "L" A_CIRCUMFLEX "cher", KANA_HA KANA_NA KANA_TSU },
    [RAYMAN_ACTION_SWIM_UP] = { "Swim up", "Nach oben", "Remonter", KANA_U KANA_KU },
};

static const char* const kVanillaLabels[RAYMAN_ACTION_COUNT][LANGUAGE_COUNT] = {
    [RAYMAN_ACTION_JUMP] = VANILLA_LABEL("Jump"),
    [RAYMAN_ACTION_DROP] = VANILLA_LABEL("Drop"),
    [RAYMAN_ACTION_THROW] = VANILLA_LABEL("Throw"),
    [RAYMAN_ACTION_CLIMB] = VANILLA_LABEL("Climb"),
};

static uint8_t sTextures[RAYMAN_ACTION_COUNT][LANGUAGE_COUNT][LABEL_BYTES];
static ComposeState sStates[RAYMAN_ACTION_COUNT][LANGUAGE_COUNT];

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

static const uint8_t* LoadSourceLabel(const Glyph* glyph) {
    char path[PATH_SIZE];

    snprintf(path, sizeof(path), "textures/do_action_static/g%sDoAction%sTex", glyph->sourceLabel,
             glyph->sourceLanguage);
    if (ResourceGetTexSizeByName(path) < LABEL_BYTES) {
        return NULL;
    }
    return ResourceGetDataByName(path);
}

static bool StampGlyph(const Glyph* glyph, int32_t left, bool fill[LABEL_HEIGHT][LABEL_WIDTH]) {
    const uint8_t* source = (glyph->sourceLabel != NULL) ? LoadSourceLabel(glyph) : NULL;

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

static bool IsOutline(bool fill[LABEL_HEIGHT][LABEL_WIDTH], int32_t x, int32_t y) {
    for (int32_t dy = -1; dy <= 1; dy++) {
        for (int32_t dx = -1; dx <= 1; dx++) {
            const int32_t nx = x + dx;
            const int32_t ny = y + dy;

            if (nx >= 0 && nx < LABEL_WIDTH && ny >= 0 && ny < LABEL_HEIGHT && fill[ny][nx]) {
                return true;
            }
        }
    }
    return false;
}

static void EncodeIa4(bool fill[LABEL_HEIGHT][LABEL_WIDTH], uint8_t* ia4) {
    memset(ia4, 0, LABEL_BYTES);
    for (int32_t y = 0; y < LABEL_HEIGHT; y++) {
        for (int32_t x = 0; x < LABEL_WIDTH; x++) {
            const uint8_t texel = fill[y][x] ? IA4_WHITE : (IsOutline(fill, x, y) ? IA4_OUTLINE : 0);

            ia4[(y * LABEL_WIDTH + x) / 2] |= (x % 2 == 0) ? (texel << 4) : texel;
        }
    }
}

// Centred like OoT's own labels, one outline column between letters.
static bool ComposeWord(const char* word, uint8_t* ia4) {
    const Glyph* glyphs[MAX_GLYPHS];
    const int32_t count = SpellWord(word, glyphs);
    bool fill[LABEL_HEIGHT][LABEL_WIDTH] = { 0 };
    int32_t width = (count > 0) ? -GLYPH_GAP : 0;

    for (int32_t index = 0; index < count; index++) {
        width += glyphs[index]->width + GLYPH_GAP;
    }
    if (count == 0 || width > LABEL_WIDTH - 2) {
        return false;
    }

    int32_t left = (LABEL_WIDTH - width) / 2;

    for (int32_t index = 0; index < count; index++) {
        if (!StampGlyph(glyphs[index], left, fill)) {
            return false;
        }
        left += glyphs[index]->width + GLYPH_GAP;
    }
    EncodeIa4(fill, ia4);
    return true;
}

static int32_t GetLanguage(void) {
    return (gSaveContext.language < LANGUAGE_COUNT) ? gSaveContext.language : LANGUAGE_ENG;
}

// A game without Japanese labels (PAL) spells the Japanese words in English.
static const char* GetComposedTexture(RaymanActionLabel label, int32_t language) {
    uint8_t* texture = sTextures[label][language];
    ComposeState* state = &sStates[label][language];

    if (*state == COMPOSE_PENDING) {
        const bool isComposed =
            ComposeWord(kWords[label][language], texture) || ComposeWord(kWords[label][LANGUAGE_ENG], texture);

        *state = isComposed ? COMPOSE_READY : COMPOSE_FAILED;
    }
    return (*state == COMPOSE_READY) ? (const char*)texture : NULL;
}

const char* RaymanHudLabel_GetTexture(RaymanActionLabel label) {
    if (label <= RAYMAN_ACTION_NOTHING || label >= RAYMAN_ACTION_COUNT) {
        return NULL;
    }

    const int32_t language = GetLanguage();

    if (kVanillaLabels[label][language] != NULL) {
        return kVanillaLabels[label][language];
    }
    return GetComposedTexture(label, language);
}
