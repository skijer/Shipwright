#include "tooie_character.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_crawl.h"
#include "tooie_transform.h"
#include "tooie_unlocks.h"

#define TOOIE_CHARACTER_CVAR "gMods.BanjoTooieForm.Character"

typedef struct CharacterChoice {
    const char* label;
    BtCharacter character;
    bool isDragonKazooie;
    TooieUnlockForm unlock;
} CharacterChoice;

static const CharacterChoice kChoices[] = {
    { "Banjo & Kazooie", BT_CHARACTER_BANJO_KAZOOIE, false, TOOIE_UNLOCK_FORM_PAIR },
    { "Banjo", BT_CHARACTER_BANJO, false, TOOIE_UNLOCK_FORM_BANJO },
    { "Kazooie", BT_CHARACTER_KAZOOIE, false, TOOIE_UNLOCK_FORM_KAZOOIE },
    { "Dragon Kazooie", BT_CHARACTER_KAZOOIE, true, TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE },
};

#define CHOICE_COUNT ARRAY_COUNT(kChoices)
#define PAIR_CHOICE 0
#define BANJO_CHOICE 1

static const char* sChoiceLabels[CHOICE_COUNT];
static int32_t sAppliedChoice = PAIR_CHOICE;

// Humba Wumba's magic needs the pair, so a transformation borrows it in Story before Kazooie has joined.
static bool IsBorrowingPair(void) {
    const int32_t transformation = TooieTransform_GetRequestedChoice();

    return transformation != PAIR_CHOICE &&
           transformation != TooieTransform_FindChoice(TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE);
}

static int32_t GetFallbackChoice(void) {
    const bool canPlayPair = TooieUnlocks_IsFormUnlocked(TOOIE_UNLOCK_FORM_PAIR) || IsBorrowingPair();

    return canPlayPair ? PAIR_CHOICE : BANJO_CHOICE;
}

// In Story the dragon waits for Kazooie herself: Dragon Kazooie alone would play her before the bow is found.
static bool CanPlay(int32_t choice) {
    const bool needsKazooie = kChoices[choice].isDragonKazooie && TooieUnlocks_GetMovesetMode() == TOOIE_MOVESET_STORY;

    return TooieUnlocks_IsFormUnlocked(kChoices[choice].unlock) &&
           (!needsKazooie || TooieUnlocks_IsFormUnlocked(TOOIE_UNLOCK_FORM_KAZOOIE));
}

static int32_t ReadRequestedChoice(void) {
    const int32_t choice = CVarGetInteger(TOOIE_CHARACTER_CVAR, PAIR_CHOICE);
    const bool isKnown = choice >= 0 && choice < (int32_t)CHOICE_COUNT;

    return (isKnown && CanPlay(choice)) ? choice : GetFallbackChoice();
}

// Banjo packs himself alone into a crawlspace.
static int32_t FindPlayedChoice(void) {
    return TooieCrawl_IsPackingBanjo() ? BANJO_CHOICE : ReadRequestedChoice();
}

static bool IsAloneChoice(int32_t choice) {
    return kChoices[choice].character != BT_CHARACTER_BANJO_KAZOOIE;
}

// Clockwork Kazooie or Humba's sequence holds the player: the switch waits for them to finish.
static bool CanSwitchCharacter(const BtBanjo* banjo) {
    return bt_banjo_get_partner(banjo) == NULL && !TooieTransform_IsTransforming();
}

static void SwitchCharacter(BtBanjo* banjo, int32_t choice) {
    bt_set_dragon_kazooie(kChoices[choice].isDragonKazooie);
    if (bt_banjo_set_character(banjo, kChoices[choice].character)) {
        sAppliedChoice = choice;
    }
}

// A new instance (scene, respawn) starts as the pair, so the choice is put back on it like a switch.
void TooieCharacter_Apply(PlayState* play, Player* player, BtBanjo* banjo, bool isFreshBanjo) {
    const int32_t requested = FindPlayedChoice();

    if (isFreshBanjo) {
        sAppliedChoice = PAIR_CHOICE;
    }
    if (requested != sAppliedChoice && CanSwitchCharacter(banjo)) {
        SwitchCharacter(banjo, requested);
    }
    if (IsAloneChoice(sAppliedChoice)) {
        TooieTransform_KeepPair();
        return;
    }
    TooieTransform_Apply(play, player, banjo, isFreshBanjo);
}

bool TooieCharacter_IsAlone(void) {
    return IsAloneChoice(ReadRequestedChoice()) || IsAloneChoice(sAppliedChoice);
}

int32_t TooieCharacter_GetChoice(void) {
    return sAppliedChoice;
}

int32_t TooieCharacter_GetRequestedChoice(void) {
    return ReadRequestedChoice();
}

int32_t TooieCharacter_FindChoice(TooieUnlockForm form) {
    for (int32_t choice = 0; choice < (int32_t)CHOICE_COUNT; choice++) {
        if (kChoices[choice].unlock == form) {
            return choice;
        }
    }
    return -1;
}

void TooieCharacter_Request(int32_t choice) {
    CVarSetInteger(TOOIE_CHARACTER_CVAR, choice);
}

static void DrawCharacterMenu(void) {
    int32_t choice = ReadRequestedChoice();

    ModUI_Text("Character");
    if (ModUI_Combo("##Character", &choice, sChoiceLabels, CHOICE_COUNT)) {
        CVarSetInteger(TOOIE_CHARACTER_CVAR, choice);
        CVarSave();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip("Who you play, for good, as after a Split-Up.\n"
                         "Banjo & Kazooie: every move of the pair.\n"
                         "Banjo: Pack Whack, Sack, Shack, Snooze and Taxi Pack; no eggs, no flight, no shoes.\n"
                         "Kazooie: Wing Whack, Hatch, Leg Spring, Glide, eggs and shoes.\n"
                         "Dragon Kazooie: Kazooie's moves as the dragon; hold B to breathe fire, fire eggs never "
                         "run out.\n"
                         "Humba Wumba only transforms the pair.");
    }
}

void TooieCharacter_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    for (uint32_t choice = 0; choice < CHOICE_COUNT; choice++) {
        sChoiceLabels[choice] = kChoices[choice].label;
    }
    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "Character";
    widget.onChange = DrawCharacterMenu;
    api->RegisterMenuWidget(&widget);
}
