// The three choices that decide how forms and moves are won. A seed fixes them for its file; any other file follows
// the menu, where what only a seed could hide falls back to something playable.
#ifndef TOOIE_UNLOCK_MODES_H
#define TOOIE_UNLOCK_MODES_H

#include "tooie_unlocks.h"

typedef enum TooieFormsMode {
    TOOIE_FORMS_FREE,
    TOOIE_FORMS_TOKEN_SHOP,
    TOOIE_FORMS_RANDOMIZED,
    TOOIE_FORMS_COUNT,
} TooieFormsMode;

typedef enum TooieTokenSource {
    TOOIE_TOKENS_BANJO,
    TOOIE_TOKENS_SKULLTULA,
    TOOIE_TOKENS_MERGED,
    TOOIE_TOKENS_COUNT,
} TooieTokenSource;

typedef enum TooieUnlockChoice {
    TOOIE_CHOICE_FORMS,
    TOOIE_CHOICE_TOKENS,
    TOOIE_CHOICE_MOVESET,
    TOOIE_CHOICE_COUNT,
} TooieUnlockChoice;

typedef struct TooieChoiceInfo {
    // The seed option; its menu value is TooieUnlockModes_GetMenuValue.
    const char* optionKey;
    const char* label;
    const char* tooltip;
    const char* const* values;
    int32_t count;
} TooieChoiceInfo;

void TooieUnlockModes_Register(const SOHModApi* api);

TooieFormsMode TooieUnlockModes_GetForms(void);
TooieTokenSource TooieUnlockModes_GetTokenSource(void);
TooieMovesetMode TooieUnlockModes_GetMoveset(void);
// A seed made before these choices that shuffled something of Banjo's: its old category options still rule.
bool TooieUnlockModes_IsOldSeed(void);
// The loaded file obeys the menu's choices now, rather than its seed's.
bool TooieUnlockModes_IsFollowingMenu(void);

const TooieChoiceInfo* TooieUnlockModes_GetChoice(TooieUnlockChoice choice);
int32_t TooieUnlockModes_GetMenuValue(TooieUnlockChoice choice);
void TooieUnlockModes_SetMenuValue(TooieUnlockChoice choice, int32_t value);

#endif
