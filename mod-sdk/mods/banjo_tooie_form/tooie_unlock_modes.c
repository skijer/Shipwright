#include "tooie_unlock_modes.h"

#include <assert.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_unlock_catalog.h"

// The last value is never offered: it is what a file saved before the choice existed reads.
#define OLD_SEED_LABEL "Older seed's options"

static const char* const kFormsModes[] = { "Free", "Token Shop", "Randomized", OLD_SEED_LABEL };
static const char* const kTokenSources[] = { "Mumbo Tokens and Glowbos", "Gold Skulltula tokens", "Merged: all of them",
                                             OLD_SEED_LABEL };
static const char* const kMovesetModes[] = { "Free", "Randomized", "Story", OLD_SEED_LABEL };

static const TooieChoiceInfo kChoices[TOOIE_CHOICE_COUNT] = {
    [TOOIE_CHOICE_FORMS] = { TOOIE_FORMS_MODE_OPTION, "Banjo-Tooie forms",
                             "Mumbo, Dragon Kazooie, Humba Wumba's transformations and Mumbo's.\n"
                             "Free: always there.\n"
                             "Token Shop: buy them with tokens on the pause menu's Equipment page.\n"
                             "Randomized: each is an item in the seed.",
                             kFormsModes, TOOIE_FORMS_COUNT },
    [TOOIE_CHOICE_TOKENS] = { TOOIE_TOKEN_SOURCE_OPTION, "Banjo-Tooie shop tokens",
                              "What the Token Shop takes.\n"
                              "Mumbo Tokens and Glowbos: they join the seed; Mumbo sells for his tokens, Humba "
                              "Wumba for Glowbos.\n"
                              "Gold Skulltula tokens: the game's own; every form costs double.\n"
                              "Merged: one wallet of all three that buys anything, at the Skulltula prices.\n"
                              "Buying never lowers your Gold Skulltula count.",
                              kTokenSources, TOOIE_TOKENS_COUNT },
    [TOOIE_CHOICE_MOVESET] = { TOOIE_MOVESET_MODE_OPTION, "Banjo-Tooie moveset",
                               "Banjo alone, Kazooie alone, the shoes and the moves.\n"
                               "Free: Banjo knows everything.\n"
                               "Randomized: each is an item in the seed; the pair is always there.\n"
                               "Story: Banjo starts alone and Link's items bring the rest: the Kokiri Sword the pair, "
                               "the slingshot eggs, the hammer Bill Drill, the hookshot Claw Clamber Boots...\n"
                               "Items only unlock: each move keeps its own controls.",
                               kMovesetModes, TOOIE_MOVESET_COUNT },
};

// The checkboxes the choices replaced, still read from seeds made with them.
static const TooieUnlockCategory kRetiredCategories[] = {
    TOOIE_CATEGORY_CHARACTERS, TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_CATEGORY_MUMBO_FORMS,
    TOOIE_CATEGORY_SHOES,      TOOIE_CATEGORY_MOVES,
};

// The loaded file's modes, read again every frame.
typedef struct FileModes {
    bool isOldSeed;
    bool isFollowingMenu;
    int32_t forms;
    int32_t tokens;
    int32_t moveset;
} FileModes;

static const SOHModApi* sApi;
static FileModes sModes;
static char sChoiceCvars[TOOIE_CHOICE_COUNT][TOOIE_RANDO_CVAR_SIZE];

static int32_t ReadCategoryCvar(TooieUnlockCategory category) {
    return CVarGetInteger(TooieUnlockCatalog_GetCategoryCvar(category), 0);
}

static void WriteCategoryCvar(TooieUnlockCategory category, int32_t value) {
    if (ReadCategoryCvar(category) != value) {
        CVarSetInteger(TooieUnlockCatalog_GetCategoryCvar(category), value);
    }
}

const TooieChoiceInfo* TooieUnlockModes_GetChoice(TooieUnlockChoice choice) {
    assert(choice >= 0 && choice < TOOIE_CHOICE_COUNT);
    return &kChoices[choice];
}

static bool IsChosen(TooieUnlockChoice choice) {
    const int32_t value = CVarGetInteger(sChoiceCvars[choice], -1);

    return value >= 0 && value < kChoices[choice].count;
}

int32_t TooieUnlockModes_GetMenuValue(TooieUnlockChoice choice) {
    return IsChosen(choice) ? CVarGetInteger(sChoiceCvars[choice], 0) : 0;
}

// Glowbos and Mumbo Tokens are pooled by options of their own, which follow the shop.
static void PoolShopTokens(void) {
    const bool isPaidInTokens = TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_FORMS) == TOOIE_FORMS_TOKEN_SHOP &&
                                TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_TOKENS) != TOOIE_TOKENS_SKULLTULA;

    WriteCategoryCvar(TOOIE_CATEGORY_GLOWBOS, isPaidInTokens);
    WriteCategoryCvar(TOOIE_CATEGORY_MUMBO_TOKENS, isPaidInTokens);
}

static TooieFormsMode GuessFormsMode(void) {
    if (ReadCategoryCvar(TOOIE_CATEGORY_GLOWBOS) != 0 || ReadCategoryCvar(TOOIE_CATEGORY_MUMBO_TOKENS) != 0) {
        return TOOIE_FORMS_TOKEN_SHOP;
    }
    if (ReadCategoryCvar(TOOIE_CATEGORY_HUMBA_FORMS) != 0 || ReadCategoryCvar(TOOIE_CATEGORY_MUMBO_FORMS) != 0) {
        return TOOIE_FORMS_RANDOMIZED;
    }
    return TOOIE_FORMS_FREE;
}

static TooieMovesetMode GuessMovesetMode(void) {
    const bool isAnyShuffled = ReadCategoryCvar(TOOIE_CATEGORY_CHARACTERS) != 0 ||
                               ReadCategoryCvar(TOOIE_CATEGORY_SHOES) != 0 ||
                               ReadCategoryCvar(TOOIE_CATEGORY_MOVES) != 0;

    return isAnyShuffled ? TOOIE_MOVESET_RANDOMIZED : TOOIE_MOVESET_FREE;
}

static bool IsAnyRetiredCvarOn(void) {
    for (size_t index = 0; index < ARRAY_COUNT(kRetiredCategories); index++) {
        if (ReadCategoryCvar(kRetiredCategories[index]) != 0) {
            return true;
        }
    }
    return false;
}

// Old checkboxes, from a config or a preset, become the choice nearest to them and are cleared.
static void AdoptOldCvars(void) {
    const bool isReplacing = IsAnyRetiredCvarOn();

    if (isReplacing || !IsChosen(TOOIE_CHOICE_FORMS)) {
        CVarSetInteger(sChoiceCvars[TOOIE_CHOICE_FORMS], GuessFormsMode());
    }
    if (isReplacing || !IsChosen(TOOIE_CHOICE_MOVESET)) {
        CVarSetInteger(sChoiceCvars[TOOIE_CHOICE_MOVESET], GuessMovesetMode());
    }
    if (!IsChosen(TOOIE_CHOICE_TOKENS)) {
        CVarSetInteger(sChoiceCvars[TOOIE_CHOICE_TOKENS], TOOIE_TOKENS_BANJO);
    }
    for (size_t index = 0; index < ARRAY_COUNT(kRetiredCategories); index++) {
        WriteCategoryCvar(kRetiredCategories[index], 0);
    }
}

static void SyncSeedOptions(void) {
    AdoptOldCvars();
    PoolShopTokens();
}

static bool IsRandomizerFile(void) {
    return gPlayState != NULL && IS_RANDO;
}

static bool IsSeedWithoutChoices(void) {
    return sApi->GetRandoOption(TOOIE_FORMS_MODE_OPTION) >= TOOIE_FORMS_COUNT;
}

static bool HasShuffledOldCategory(void) {
    for (size_t index = 0; index < ARRAY_COUNT(kRetiredCategories); index++) {
        if (TooieUnlockCatalog_IsShuffled(kRetiredCategories[index])) {
            return true;
        }
    }
    return TooieUnlockCatalog_IsShuffled(TOOIE_CATEGORY_GLOWBOS) ||
           TooieUnlockCatalog_IsShuffled(TOOIE_CATEGORY_MUMBO_TOKENS);
}

static int32_t ReadMenuFormsMode(void) {
    const int32_t chosen = TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_FORMS);

    return (chosen == TOOIE_FORMS_RANDOMIZED) ? TOOIE_FORMS_FREE : chosen;
}

// Without a seed Hyrule holds no Mumbo Token or Glowbo, so Gold Skulltula tokens always pay too.
static int32_t ReadMenuTokenSource(void) {
    const int32_t chosen = TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_TOKENS);

    return (chosen == TOOIE_TOKENS_BANJO) ? TOOIE_TOKENS_MERGED : chosen;
}

static int32_t ReadMenuMovesetMode(void) {
    const int32_t chosen = TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_MOVESET);

    return (chosen == TOOIE_MOVESET_RANDOMIZED) ? TOOIE_MOVESET_FREE : chosen;
}

static FileModes ReadMenuModes(void) {
    return (FileModes){ .isFollowingMenu = true,
                        .forms = ReadMenuFormsMode(),
                        .tokens = ReadMenuTokenSource(),
                        .moveset = ReadMenuMovesetMode() };
}

static FileModes ReadSeedModes(void) {
    return (FileModes){ .forms = sApi->GetRandoOption(kChoices[TOOIE_CHOICE_FORMS].optionKey),
                        .tokens = sApi->GetRandoOption(kChoices[TOOIE_CHOICE_TOKENS].optionKey),
                        .moveset = sApi->GetRandoOption(kChoices[TOOIE_CHOICE_MOVESET].optionKey) };
}

// An older seed's categories rule one by one; these are the modes nearest to them.
static FileModes ReadOldSeedModes(void) {
    const bool isSelling = TooieUnlockCatalog_IsShuffled(TOOIE_CATEGORY_GLOWBOS) ||
                           TooieUnlockCatalog_IsShuffled(TOOIE_CATEGORY_MUMBO_TOKENS);
    const bool areMovesShuffled = TooieUnlockCatalog_IsShuffled(TOOIE_CATEGORY_MOVES);

    return (FileModes){ .isOldSeed = true,
                        .forms = isSelling ? TOOIE_FORMS_TOKEN_SHOP : TOOIE_FORMS_RANDOMIZED,
                        .tokens = TOOIE_TOKENS_BANJO,
                        .moveset = areMovesShuffled ? TOOIE_MOVESET_RANDOMIZED : TOOIE_MOVESET_FREE };
}

// An older seed that hid nothing of Banjo's never decided how he is unlocked, so the menu does.
static FileModes ReadFileModes(void) {
    if (!IsRandomizerFile()) {
        return ReadMenuModes();
    }
    if (!IsSeedWithoutChoices()) {
        return ReadSeedModes();
    }
    return HasShuffledOldCategory() ? ReadOldSeedModes() : ReadMenuModes();
}

static void Refresh(void) {
    SyncSeedOptions();
    sModes = ReadFileModes();
}

void TooieUnlockModes_SetMenuValue(TooieUnlockChoice choice, int32_t value) {
    CVarSetInteger(sChoiceCvars[choice], CLAMP(value, 0, kChoices[choice].count - 1));
    Refresh();
}

bool TooieUnlockModes_IsOldSeed(void) {
    return sModes.isOldSeed;
}

bool TooieUnlockModes_IsFollowingMenu(void) {
    return sModes.isFollowingMenu;
}

TooieFormsMode TooieUnlockModes_GetForms(void) {
    return (TooieFormsMode)sModes.forms;
}

TooieTokenSource TooieUnlockModes_GetTokenSource(void) {
    return (TooieTokenSource)sModes.tokens;
}

TooieMovesetMode TooieUnlockModes_GetMoveset(void) {
    return (TooieMovesetMode)sModes.moveset;
}

static void RegisterChoice(TooieUnlockChoice choice) {
    const TooieChoiceInfo* info = &kChoices[choice];
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    option.key = info->optionKey;
    option.label = info->label;
    option.tooltip = info->tooltip;
    option.values = info->values;
    option.valueCount = info->count + 1;
    option.defaultValue = (uint8_t)info->count;
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    sApi->RegisterRandoOption(&option);
}

void TooieUnlockModes_Register(const SOHModApi* api) {
    sApi = api;
    for (int32_t choice = 0; choice < TOOIE_CHOICE_COUNT; choice++) {
        snprintf(sChoiceCvars[choice], TOOIE_RANDO_CVAR_SIZE, TOOIE_RANDO_CVAR_PREFIX "%s", kChoices[choice].optionKey);
    }
    SyncSeedOptions();
    for (int32_t choice = 0; choice < TOOIE_CHOICE_COUNT; choice++) {
        RegisterChoice(choice);
    }
    Refresh();
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, Refresh);
}
