// Every unlockable as the randomizer and the pause screen see it: its item, name, ROM sprite and seed option.
#ifndef TOOIE_UNLOCK_CATALOG_H
#define TOOIE_UNLOCK_CATALOG_H

#include "tooie_unlocks.h"

#define TOOIE_RANDO_OPTION_PREFIX "banjo_tooie_form.pool."
#define TOOIE_FORMS_MODE_OPTION TOOIE_RANDO_OPTION_PREFIX "forms_mode"
#define TOOIE_TOKEN_SOURCE_OPTION TOOIE_RANDO_OPTION_PREFIX "token_source"
#define TOOIE_MOVESET_MODE_OPTION TOOIE_RANDO_OPTION_PREFIX "moveset_mode"
// Where the menu keeps a seed option's value for the next seed.
#define TOOIE_RANDO_CVAR_PREFIX "gRandoSettings.Mods."
#define TOOIE_RANDO_CVAR_SIZE 96
#define TOOIE_NO_SPRITE (-1)
// Banjo-Kazooie's own sprite, from its ROM (bk_token_icon.h).
#define TOOIE_BK_MUMBO_TOKEN_SPRITE (-2)

typedef enum TooieUnlockCategory {
    TOOIE_CATEGORY_CHARACTERS,
    TOOIE_CATEGORY_HUMBA_FORMS,
    TOOIE_CATEGORY_MUMBO_FORMS,
    TOOIE_CATEGORY_SHOES,
    TOOIE_CATEGORY_MOVES,
    TOOIE_CATEGORY_GLOWBOS,
    TOOIE_CATEGORY_MUMBO_TOKENS,
    TOOIE_CATEGORY_HONEYCOMBS,
    TOOIE_CATEGORY_SWIM,
    TOOIE_CATEGORY_EGG_NESTS,
    TOOIE_CATEGORY_FEATHER_NESTS,
    TOOIE_CATEGORY_COUNT,
} TooieUnlockCategory;

typedef struct TooieUnlockEntry {
    // NULL for what is never an item: the pair, and Golden Goliath, which comes with Mumbo.
    const char* itemKey;
    const char* name;
    // A Banjo-Tooie sprite (bt_get_sprite) or, below zero, one of the values above.
    int32_t spriteId;
    TooieUnlockCategory category;
    // What the Token Shop asks for it; NONE and 0 for what is never sold, which the moveset mode decides instead.
    TooieUnlockCurrency currency;
    int32_t price;
    const char* getItemText;
    // The OoT item that brings it in Story mode (tooie_story.c), or NULL when Story always has it.
    const char* storyItem;
} TooieUnlockEntry;

typedef struct TooieCategoryInfo {
    const char* optionKey;
    const char* label;
    // NULL for the categories the forms and moveset choices replaced: only older seeds use them.
    const char* tooltip;
    // Copies of a counted category's item a seed hides until the player asks for another number, up to maxCopies.
    uint8_t copies;
    uint8_t maxCopies;
    // An option switch the game keeps outside the seed that must be on too (separate health or swim), or NULL.
    const char* requiredCvar;
} TooieCategoryInfo;

const TooieUnlockEntry* TooieUnlockCatalog_GetForm(TooieUnlockForm form);
const TooieUnlockEntry* TooieUnlockCatalog_GetShoe(TooieUnlockShoe shoe);
const TooieUnlockEntry* TooieUnlockCatalog_GetMove(TooieUnlockMove move);
// The single item of a counted category (Glowbo, Mumbo Token, Empty Honeycomb, Banjo Swim, egg or feather nest).
const TooieUnlockEntry* TooieUnlockCatalog_GetCounted(TooieUnlockCategory category);
const TooieCategoryInfo* TooieUnlockCatalog_GetCategory(TooieUnlockCategory category);
// The menu's value of a category's seed option, for the next seed.
const char* TooieUnlockCatalog_GetCategoryCvar(TooieUnlockCategory category);
// The seed option holding how many copies a counted category hides, and its menu value.
const char* TooieUnlockCatalog_GetCountOption(TooieUnlockCategory category);
const char* TooieUnlockCatalog_GetCountCvar(TooieUnlockCategory category);
// A Glowbo, Mumbo Token, Empty Honeycomb or Banjo Swim found: one more on its per-file counter.
void TooieUnlockCatalog_ReceiveCounted(const char* key);
// The seed's option in a randomizer file; off everywhere else.
bool TooieUnlockCatalog_IsShuffled(TooieUnlockCategory category);

#endif
