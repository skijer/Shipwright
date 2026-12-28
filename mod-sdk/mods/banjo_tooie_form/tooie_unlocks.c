#include "tooie_unlocks.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "tooie_story.h"
#include "tooie_unlock_catalog.h"
#include "tooie_unlock_modes.h"

#define BOUGHT_FLAG_PREFIX "banjo_tooie_form.bought."
#define FLAG_KEY_SIZE 64
#define ITEM_KEY_PREFIX "banjo_tooie_form."
#define OVERRIDE_KEY_PREFIX ITEM_KEY_PREFIX "override."
#define OVERRIDE_KEY_SIZE 96
#define PAIR_OVERRIDE_NAME "character.pair"
#define FIRST_SHOE_OVERRIDE TOOIE_UNLOCK_FORM_COUNT
#define FIRST_MOVE_OVERRIDE (FIRST_SHOE_OVERRIDE + TOOIE_UNLOCK_SHOE_COUNT)
#define OVERRIDE_COUNT (FIRST_MOVE_OVERRIDE + TOOIE_UNLOCK_MOVE_COUNT)
// A Gold Skulltula token buys half what a Glowbo or Mumbo Token does: Hyrule hides 100 of them, and every form
// together costs 44.
#define SKULLTULA_PRICE_SCALE 2
// The baby T-Rex is gone: a file that bought it with a Glowbo keeps the daddy for that Glowbo.
#define LEGACY_BABY_TREX_FLAG BOUGHT_FLAG_PREFIX "baby_trex"
#define LEGACY_BABY_TREX_PRICE 1

// Banjo-Tooie's ABILITY_* ids (decomp/include/abilities.h). Diving and fast swimming belong to the swim levels.
static const BtAbility kShoeAbilities[TOOIE_UNLOCK_SHOE_COUNT] = {
    [TOOIE_UNLOCK_SHOE_TURBO_TRAINERS] = 0x11,
    [TOOIE_UNLOCK_SHOE_WADING_BOOTS] = 0x0E,
    [TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES] = 0x26,
    [TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS] = 0x25,
};

static const BtAbility kMoveAbilities[TOOIE_UNLOCK_MOVE_COUNT] = {
    [TOOIE_UNLOCK_MOVE_GRIP_GRAB] = 0x14,
    [TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER] = 0x15,
    [TOOIE_UNLOCK_MOVE_EGG_AIM] = 0x16,
    [TOOIE_UNLOCK_MOVE_FIRE_EGGS] = 0x2C,
    [TOOIE_UNLOCK_MOVE_GRENADE_EGGS] = 0x2D,
    [TOOIE_UNLOCK_MOVE_ICE_EGGS] = 0x2F,
    [TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS] = 0x2E,
    [TOOIE_UNLOCK_MOVE_BILL_DRILL] = 0x19,
    [TOOIE_UNLOCK_MOVE_BEAK_BAYONET] = 0x1A,
    [TOOIE_UNLOCK_MOVE_AIRBORNE_EGG_AIMING] = 0x1B,
    [TOOIE_UNLOCK_MOVE_WING_WHACK] = 0x1D,
    [TOOIE_UNLOCK_MOVE_TALON_TORPEDO] = 0x1E,
    [TOOIE_UNLOCK_MOVE_SUB_AQUA_EGG_AIMING] = 0x1F,
    [TOOIE_UNLOCK_MOVE_SHACK_PACK] = 0x21,
    [TOOIE_UNLOCK_MOVE_GLIDE] = 0x22,
    [TOOIE_UNLOCK_MOVE_SNOOZE_PACK] = 0x23,
    [TOOIE_UNLOCK_MOVE_LEG_SPRING] = 0x24,
    [TOOIE_UNLOCK_MOVE_TAXI_PACK] = 0x27,
    [TOOIE_UNLOCK_MOVE_HATCH] = 0x28,
    [TOOIE_UNLOCK_MOVE_PACK_WHACK] = 0x29,
    [TOOIE_UNLOCK_MOVE_SACK_PACK] = 0x2A,
    [TOOIE_UNLOCK_MOVE_AMAZE_O_GAZE_GOGGLES] = 0x2B,
    [TOOIE_UNLOCK_MOVE_BREEGULL_BASH] = 0x32,
    [TOOIE_UNLOCK_MOVE_BLUE_EGGS] = 0x31,
    [TOOIE_UNLOCK_MOVE_WONDERWING] = 0x12,
    [TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP] = 0x0D,
};

typedef struct CounterInfo {
    const char* key;
    int32_t max;
    TooieUnlockCategory category;
} CounterInfo;

static const CounterInfo kCounters[TOOIE_UNLOCK_COUNTER_COUNT] = {
    [TOOIE_UNLOCK_COUNTER_GLOWBOS] = { "banjo_tooie_form.glowbos", 99, TOOIE_CATEGORY_GLOWBOS },
    [TOOIE_UNLOCK_COUNTER_MUMBO_TOKENS] = { "banjo_tooie_form.mumbo_tokens", 99, TOOIE_CATEGORY_MUMBO_TOKENS },
    [TOOIE_UNLOCK_COUNTER_HONEYCOMBS] = { "banjo_tooie_form.honeycombs", 25, TOOIE_CATEGORY_HONEYCOMBS },
    [TOOIE_UNLOCK_COUNTER_SWIM] = { "banjo_tooie_form.swim", 3, TOOIE_CATEGORY_SWIM },
};

static const SOHModApi* sApi;
// A host without per-file counters or seed options keeps everything unlocked.
static bool sIsTracked;
static char sBoughtFlags[TOOIE_UNLOCK_FORM_COUNT][FLAG_KEY_SIZE];

// The save editor's word on an entry no item of the seed holds, a counter per file.
typedef enum UnlockOverride {
    OVERRIDE_NONE,
    OVERRIDE_GIVEN,
    OVERRIDE_TAKEN,
    OVERRIDE_MAX = OVERRIDE_TAKEN,
} UnlockOverride;

static char sOverrideKeys[OVERRIDE_COUNT][OVERRIDE_KEY_SIZE];
// The loaded file's overrides, read again every frame.
static int32_t sOverrides[OVERRIDE_COUNT];

static bool IsRandomizerFile(void) {
    return gPlayState != NULL && IS_RANDO;
}

bool TooieUnlockCatalog_IsShuffled(TooieUnlockCategory category) {
    const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);

    return sIsTracked && IsRandomizerFile() && sApi->GetRandoOption(info->optionKey) != 0;
}

TooieMovesetMode TooieUnlocks_GetMovesetMode(void) {
    return TooieUnlockModes_GetMoveset();
}

static TooieUnlockCurrency GetOldSeedCurrency(const TooieUnlockEntry* entry) {
    const TooieUnlockCategory tokens =
        (entry->currency == TOOIE_UNLOCK_CURRENCY_GLOWBO) ? TOOIE_CATEGORY_GLOWBOS : TOOIE_CATEGORY_MUMBO_TOKENS;

    return TooieUnlockCatalog_IsShuffled(tokens) ? entry->currency : TOOIE_UNLOCK_CURRENCY_NONE;
}

// What the shop would take for the form, whether or not this file sells it.
static TooieUnlockCurrency GetShopCurrency(const TooieUnlockEntry* entry) {
    if (entry->currency == TOOIE_UNLOCK_CURRENCY_NONE) {
        return TOOIE_UNLOCK_CURRENCY_NONE;
    }
    if (TooieUnlockModes_IsOldSeed()) {
        return GetOldSeedCurrency(entry);
    }
    switch (TooieUnlockModes_GetTokenSource()) {
        case TOOIE_TOKENS_BANJO:
            return entry->currency;
        case TOOIE_TOKENS_SKULLTULA:
            return TOOIE_UNLOCK_CURRENCY_SKULLTULA;
        case TOOIE_TOKENS_MERGED:
            return TOOIE_UNLOCK_CURRENCY_MERGED;
        default:
            assert(!"unknown token source");
            return TOOIE_UNLOCK_CURRENCY_NONE;
    }
}

static TooieUnlockRule GetCategoryRule(TooieUnlockCategory category) {
    return TooieUnlockCatalog_IsShuffled(category) ? TOOIE_UNLOCK_RULE_ITEM : TOOIE_UNLOCK_RULE_ALWAYS;
}

static TooieUnlockRule GetOldSeedFormRule(const TooieUnlockEntry* entry) {
    if (GetShopCurrency(entry) != TOOIE_UNLOCK_CURRENCY_NONE) {
        return TOOIE_UNLOCK_RULE_PURCHASE;
    }
    return GetCategoryRule(entry->category);
}

static TooieUnlockRule GetMovesetRule(void) {
    switch (TooieUnlockModes_GetMoveset()) {
        case TOOIE_MOVESET_FREE:
            return TOOIE_UNLOCK_RULE_ALWAYS;
        case TOOIE_MOVESET_RANDOMIZED:
            return TOOIE_UNLOCK_RULE_ITEM;
        case TOOIE_MOVESET_STORY:
            return TOOIE_UNLOCK_RULE_STORY;
        default:
            assert(!"unknown moveset mode");
            return TOOIE_UNLOCK_RULE_ALWAYS;
    }
}

static TooieUnlockRule GetFormsRule(void) {
    switch (TooieUnlockModes_GetForms()) {
        case TOOIE_FORMS_FREE:
            return TOOIE_UNLOCK_RULE_ALWAYS;
        case TOOIE_FORMS_TOKEN_SHOP:
            return TOOIE_UNLOCK_RULE_PURCHASE;
        case TOOIE_FORMS_RANDOMIZED:
            return TOOIE_UNLOCK_RULE_ITEM;
        default:
            assert(!"unknown forms mode");
            return TOOIE_UNLOCK_RULE_ALWAYS;
    }
}

// The characters Story ties to OoT items.
static bool IsStoryForm(const TooieUnlockEntry* entry) {
    return entry->storyItem != NULL && TooieUnlockModes_GetMoveset() == TOOIE_MOVESET_STORY;
}

// Banjo and Kazooie alone are Banjo-Tooie's Split-Up lesson, so they go with the moves; every other form has a price
// and goes with the forms.
TooieUnlockRule TooieUnlocks_GetFormRule(TooieUnlockForm form) {
    const TooieUnlockEntry* entry = TooieUnlockCatalog_GetForm(form);

    if (form == TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH) {
        return TooieUnlocks_GetFormRule(TOOIE_UNLOCK_FORM_MUMBO);
    }
    if (IsStoryForm(entry)) {
        return TOOIE_UNLOCK_RULE_STORY;
    }
    if (entry->itemKey == NULL || !sIsTracked) {
        return TOOIE_UNLOCK_RULE_ALWAYS;
    }
    if (TooieUnlockModes_IsOldSeed()) {
        return GetOldSeedFormRule(entry);
    }
    return (entry->currency == TOOIE_UNLOCK_CURRENCY_NONE) ? GetMovesetRule() : GetFormsRule();
}

TooieUnlockRule TooieUnlocks_GetShoeRule(TooieUnlockShoe shoe) {
    if (TooieUnlockModes_IsOldSeed()) {
        return GetCategoryRule(TOOIE_CATEGORY_SHOES);
    }
    return GetMovesetRule();
}

// Older seeds hide no Blue Eggs, Wonderwing or Shock Spring Jump, so their files always have them.
static bool IsMoveNewerThanSeed(TooieUnlockMove move) {
    return move >= TOOIE_UNLOCK_MOVE_BLUE_EGGS && TooieUnlockModes_IsOldSeed();
}

TooieUnlockRule TooieUnlocks_GetMoveRule(TooieUnlockMove move) {
    if (IsMoveNewerThanSeed(move)) {
        return TOOIE_UNLOCK_RULE_ALWAYS;
    }
    if (TooieUnlockModes_IsOldSeed()) {
        return GetCategoryRule(TOOIE_CATEGORY_MOVES);
    }
    return GetMovesetRule();
}

static bool IsItemOwned(const TooieUnlockEntry* entry) {
    return entry->itemKey != NULL && sApi->IsCustomItemOwned(entry->itemKey);
}

TooieUnlockCurrency TooieUnlocks_GetFormCurrency(TooieUnlockForm form) {
    if (TooieUnlocks_GetFormRule(form) != TOOIE_UNLOCK_RULE_PURCHASE) {
        return TOOIE_UNLOCK_CURRENCY_NONE;
    }
    return GetShopCurrency(TooieUnlockCatalog_GetForm(form));
}

static bool IsPaidInSkulltulas(TooieUnlockCurrency currency) {
    return currency == TOOIE_UNLOCK_CURRENCY_SKULLTULA || currency == TOOIE_UNLOCK_CURRENCY_MERGED;
}

int32_t TooieUnlocks_GetFormPrice(TooieUnlockForm form) {
    const TooieUnlockEntry* entry = TooieUnlockCatalog_GetForm(form);

    return IsPaidInSkulltulas(GetShopCurrency(entry)) ? entry->price * SKULLTULA_PRICE_SCALE : entry->price;
}

static bool HasBoughtLegacyBabyTrex(void) {
    return sIsTracked && sApi->GetRandoFlag(LEGACY_BABY_TREX_FLAG);
}

static bool IsBought(TooieUnlockForm form) {
    return sApi->GetRandoFlag(sBoughtFlags[form]) ||
           (form == TOOIE_UNLOCK_FORM_DADDY_TREX && HasBoughtLegacyBabyTrex());
}

static bool FollowOverride(int32_t index, bool isUnlockedByMode) {
    switch (sOverrides[index]) {
        case OVERRIDE_GIVEN:
            return true;
        case OVERRIDE_TAKEN:
            return false;
        default:
            return isUnlockedByMode;
    }
}

static void SetOverride(int32_t index, UnlockOverride value) {
    if (sIsTracked) {
        sOverrides[index] = value;
        sApi->SetModCounter(sOverrideKeys[index], value);
    }
}

// Agreeing with the mode needs no word of the editor's own.
static void OverrideMode(int32_t index, bool isUnlockedByMode, bool isUnlocked) {
    if (isUnlocked == isUnlockedByMode) {
        SetOverride(index, OVERRIDE_NONE);
    } else {
        SetOverride(index, isUnlocked ? OVERRIDE_GIVEN : OVERRIDE_TAKEN);
    }
}

bool TooieUnlocks_IsFormUnlocked(TooieUnlockForm form) {
    if (form == TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH) {
        return TooieUnlocks_IsFormUnlocked(TOOIE_UNLOCK_FORM_MUMBO);
    }
    switch (TooieUnlocks_GetFormRule(form)) {
        case TOOIE_UNLOCK_RULE_ALWAYS:
            return form == TOOIE_UNLOCK_FORM_PAIR || FollowOverride(form, true);
        case TOOIE_UNLOCK_RULE_ITEM:
            return IsItemOwned(TooieUnlockCatalog_GetForm(form));
        case TOOIE_UNLOCK_RULE_PURCHASE:
            return IsBought(form);
        case TOOIE_UNLOCK_RULE_STORY:
            return FollowOverride(form, TooieStory_IsFormUnlocked(form));
        default:
            assert(!"unknown unlock rule");
            return true;
    }
}

bool TooieUnlocks_IsShoeUnlocked(TooieUnlockShoe shoe) {
    switch (TooieUnlocks_GetShoeRule(shoe)) {
        case TOOIE_UNLOCK_RULE_ITEM:
            return IsItemOwned(TooieUnlockCatalog_GetShoe(shoe));
        case TOOIE_UNLOCK_RULE_STORY:
            return FollowOverride(FIRST_SHOE_OVERRIDE + shoe, TooieStory_IsShoeUnlocked(shoe));
        default:
            return FollowOverride(FIRST_SHOE_OVERRIDE + shoe, true);
    }
}

bool TooieUnlocks_IsMoveUnlocked(TooieUnlockMove move) {
    switch (TooieUnlocks_GetMoveRule(move)) {
        case TOOIE_UNLOCK_RULE_ITEM:
            return IsItemOwned(TooieUnlockCatalog_GetMove(move));
        case TOOIE_UNLOCK_RULE_STORY:
            return FollowOverride(FIRST_MOVE_OVERRIDE + move, TooieStory_IsMoveUnlocked(move));
        default:
            return FollowOverride(FIRST_MOVE_OVERRIDE + move, true);
    }
}

int32_t TooieUnlocks_GetCounter(TooieUnlockCounter counter) {
    return sIsTracked ? sApi->GetModCounter(kCounters[counter].key) : 0;
}

int32_t TooieUnlocks_GetCounterMax(TooieUnlockCounter counter) {
    return kCounters[counter].max;
}

void TooieUnlocks_SetCounter(TooieUnlockCounter counter, int32_t value) {
    if (sIsTracked) {
        sApi->SetModCounter(kCounters[counter].key, CLAMP(value, 0, kCounters[counter].max));
    }
}

int32_t TooieUnlocks_GetHoneycombPieces(void) {
    return TooieUnlocks_GetCounter(TOOIE_UNLOCK_COUNTER_HONEYCOMBS);
}

int32_t TooieUnlocks_GetSwimLevel(void) {
    return TooieUnlocks_GetCounter(TOOIE_UNLOCK_COUNTER_SWIM);
}

static int32_t CountReceivedCurrency(TooieUnlockCurrency currency) {
    const int32_t glowbos = TooieUnlocks_GetCounter(TOOIE_UNLOCK_COUNTER_GLOWBOS);
    const int32_t mumboTokens = TooieUnlocks_GetCounter(TOOIE_UNLOCK_COUNTER_MUMBO_TOKENS);

    switch (currency) {
        case TOOIE_UNLOCK_CURRENCY_GLOWBO:
            return glowbos;
        case TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN:
            return mumboTokens;
        case TOOIE_UNLOCK_CURRENCY_SKULLTULA:
            return gSaveContext.inventory.gsTokens;
        case TOOIE_UNLOCK_CURRENCY_MERGED:
            return gSaveContext.inventory.gsTokens + glowbos + mumboTokens;
        default:
            return 0;
    }
}

// Spent currency is never stored: what was bought, at its price, comes off what was received.
int32_t TooieUnlocks_GetCurrencyLeft(TooieUnlockCurrency currency) {
    int32_t left = CountReceivedCurrency(currency);

    if (!sIsTracked) {
        return 0;
    }
    if (currency == TOOIE_UNLOCK_CURRENCY_GLOWBO && HasBoughtLegacyBabyTrex()) {
        left -= LEGACY_BABY_TREX_PRICE;
    }
    for (int32_t form = 0; form < TOOIE_UNLOCK_FORM_COUNT; form++) {
        if (TooieUnlocks_GetFormCurrency(form) == currency && sApi->GetRandoFlag(sBoughtFlags[form])) {
            left -= TooieUnlocks_GetFormPrice(form);
        }
    }
    return MAX(left, 0);
}

bool TooieUnlocks_IsCurrencyUsed(TooieUnlockCurrency currency) {
    for (int32_t form = 0; form < TOOIE_UNLOCK_FORM_COUNT; form++) {
        if (TooieUnlocks_GetFormCurrency(form) == currency) {
            return true;
        }
    }
    return false;
}

bool TooieUnlocks_BuyForm(TooieUnlockForm form) {
    const TooieUnlockCurrency currency = TooieUnlocks_GetFormCurrency(form);

    if (currency == TOOIE_UNLOCK_CURRENCY_NONE || IsBought(form) ||
        TooieUnlocks_GetCurrencyLeft(currency) < TooieUnlocks_GetFormPrice(form)) {
        return false;
    }
    sApi->SetRandoFlag(sBoughtFlags[form], true);
    return true;
}

bool TooieUnlocks_CanSetForm(TooieUnlockForm form) {
    const bool isAlwaysPair =
        form == TOOIE_UNLOCK_FORM_PAIR && TooieUnlocks_GetFormRule(form) == TOOIE_UNLOCK_RULE_ALWAYS;

    return sIsTracked && form != TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH && !isAlwaysPair;
}

void TooieUnlocks_SetForm(TooieUnlockForm form, bool isUnlocked) {
    if (!TooieUnlocks_CanSetForm(form)) {
        return;
    }
    switch (TooieUnlocks_GetFormRule(form)) {
        case TOOIE_UNLOCK_RULE_ITEM:
            sApi->SetCustomItemOwned(TooieUnlockCatalog_GetForm(form)->itemKey, isUnlocked);
            return;
        case TOOIE_UNLOCK_RULE_PURCHASE:
            sApi->SetRandoFlag(sBoughtFlags[form], isUnlocked);
            if (form == TOOIE_UNLOCK_FORM_DADDY_TREX) {
                sApi->SetRandoFlag(LEGACY_BABY_TREX_FLAG, false);
            }
            return;
        case TOOIE_UNLOCK_RULE_STORY:
            OverrideMode(form, TooieStory_IsFormUnlocked(form), isUnlocked);
            return;
        default:
            OverrideMode(form, true, isUnlocked);
            return;
    }
}

void TooieUnlocks_SetShoe(TooieUnlockShoe shoe, bool isUnlocked) {
    const int32_t index = FIRST_SHOE_OVERRIDE + shoe;

    switch (TooieUnlocks_GetShoeRule(shoe)) {
        case TOOIE_UNLOCK_RULE_ITEM:
            sApi->SetCustomItemOwned(TooieUnlockCatalog_GetShoe(shoe)->itemKey, isUnlocked);
            return;
        case TOOIE_UNLOCK_RULE_STORY:
            OverrideMode(index, TooieStory_IsShoeUnlocked(shoe), isUnlocked);
            return;
        default:
            OverrideMode(index, true, isUnlocked);
            return;
    }
}

void TooieUnlocks_SetMove(TooieUnlockMove move, bool isUnlocked) {
    const int32_t index = FIRST_MOVE_OVERRIDE + move;

    switch (TooieUnlocks_GetMoveRule(move)) {
        case TOOIE_UNLOCK_RULE_ITEM:
            sApi->SetCustomItemOwned(TooieUnlockCatalog_GetMove(move)->itemKey, isUnlocked);
            return;
        case TOOIE_UNLOCK_RULE_STORY:
            OverrideMode(index, TooieStory_IsMoveUnlocked(move), isUnlocked);
            return;
        default:
            OverrideMode(index, true, isUnlocked);
            return;
    }
}

bool TooieUnlocks_HasOverrides(void) {
    for (int32_t index = 0; index < OVERRIDE_COUNT; index++) {
        if (sOverrides[index] != OVERRIDE_NONE) {
            return true;
        }
    }
    return false;
}

void TooieUnlocks_ClearOverrides(void) {
    for (int32_t index = 0; index < OVERRIDE_COUNT; index++) {
        SetOverride(index, OVERRIDE_NONE);
    }
}

// Counted items are consumables: each copy found adds to its counter and the item counts as new again.
void TooieUnlockCatalog_ReceiveCounted(const char* key) {
    for (int32_t counter = 0; counter < TOOIE_UNLOCK_COUNTER_COUNT; counter++) {
        if (strcmp(key, TooieUnlockCatalog_GetCounted(kCounters[counter].category)->itemKey) == 0) {
            sApi->SetCustomItemOwned(key, false);
            TooieUnlocks_SetCounter(counter, TooieUnlocks_GetCounter(counter) + 1);
            return;
        }
    }
}

// libbt reads one global ability table: the loaded file's unlocks are written into it before Banjo steps.
static void ApplyAbilities(void) {
    for (int32_t shoe = 0; shoe < TOOIE_UNLOCK_SHOE_COUNT; shoe++) {
        bt_set_ability(kShoeAbilities[shoe], TooieUnlocks_IsShoeUnlocked(shoe));
    }
    for (int32_t move = 0; move < TOOIE_UNLOCK_MOVE_COUNT; move++) {
        bt_set_ability(kMoveAbilities[move], TooieUnlocks_IsMoveUnlocked(move));
    }
}

static const TooieUnlockEntry* GetOverriddenEntry(int32_t index) {
    if (index < FIRST_SHOE_OVERRIDE) {
        return TooieUnlockCatalog_GetForm(index);
    }
    if (index < FIRST_MOVE_OVERRIDE) {
        return TooieUnlockCatalog_GetShoe(index - FIRST_SHOE_OVERRIDE);
    }
    return TooieUnlockCatalog_GetMove(index - FIRST_MOVE_OVERRIDE);
}

static void RegisterOverrides(void) {
    for (int32_t index = 0; index < OVERRIDE_COUNT; index++) {
        const char* itemKey = GetOverriddenEntry(index)->itemKey;
        const char* name = (itemKey != NULL) ? itemKey + strlen(ITEM_KEY_PREFIX) : PAIR_OVERRIDE_NAME;

        snprintf(sOverrideKeys[index], OVERRIDE_KEY_SIZE, OVERRIDE_KEY_PREFIX "%s", name);
        sApi->RegisterModCounter(sOverrideKeys[index], OVERRIDE_MAX);
    }
}

static void ReadOverrides(void) {
    for (int32_t index = 0; index < OVERRIDE_COUNT; index++) {
        sOverrides[index] = sApi->GetModCounter(sOverrideKeys[index]);
    }
}

void TooieUnlocks_Register(const SOHModApi* api) {
    sApi = api;
    sIsTracked = SOH_MOD_API_HAS(api, SetModCounter) && SOH_MOD_API_HAS(api, RegisterRandoOption);
    if (!sIsTracked) {
        return;
    }
    for (int32_t form = 0; form < TOOIE_UNLOCK_FORM_COUNT; form++) {
        const char* itemKey = TooieUnlockCatalog_GetForm(form)->itemKey;
        const char* suffix = (itemKey != NULL) ? strrchr(itemKey, '.') + 1 : "none";

        snprintf(sBoughtFlags[form], FLAG_KEY_SIZE, BOUGHT_FLAG_PREFIX "%s", suffix);
        api->RegisterRandoFlag(sBoughtFlags[form]);
    }
    api->RegisterRandoFlag(LEGACY_BABY_TREX_FLAG);
    for (int32_t counter = 0; counter < TOOIE_UNLOCK_COUNTER_COUNT; counter++) {
        api->RegisterModCounter(kCounters[counter].key, kCounters[counter].max);
    }
    RegisterOverrides();
    TooieUnlockModes_Register(api);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, ReadOverrides);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, ApplyAbilities);
}
