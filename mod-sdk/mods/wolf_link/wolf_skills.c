#include "wolf_skills.h"

#include <assert.h>
#include <stdio.h>

#include "z64itemdraw.h"
#include "wolf_senses.h"
#include "wolf_skills_label.h"

#define POOL_MASTER_OPTION "wolf_link.pool"
#define DETRANSFORM_BUTTON_CVAR "gMods.WolfLink.DetransformButton"
#define DETRANSFORM_WITHOUT_ITEM_CVAR "gMods.WolfLink.DetransformWithoutItem"
#define CRYSTAL_BUTTON_CHOICE 0
#define FIRST_C_BUTTON_INDEX 1
#define NO_BUTTON_INDEX (-1)
#define LABEL_SIZE 64
#define REMOVED_FLAG_PREFIX "wolf_link.removed."
#define OTR_PREFIX_LENGTH 7
#define TOOLTIP_SIZE 640
#define ITEM_TEXT_SIZE 320

typedef struct {
    const char* name;
    const char* summary;
    const char* itemKey;
    const char* icon;
    const char* poolOption;
    // NULL for a skill that acts by itself, with no button.
    const char* buttonCvar;
    WolfButton defaultButton;
    // The get-item text either side of the bound button's name.
    const char* textBeforeButton;
    const char* textAfterButton;
} WolfSkillInfo;

typedef struct {
    char pool[LABEL_SIZE];
    char poolCvar[LABEL_SIZE];
    char poolTooltip[TOOLTIP_SIZE];
    char buttonLabel[LABEL_SIZE];
    char itemText[ITEM_TEXT_SIZE];
    char removedFlag[LABEL_SIZE];
} WolfSkillLabels;

static const ALIGN_ASSET(2) char sSensesIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWolfSensesTex";
static const ALIGN_ASSET(2) char sDigIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWolfDigTex";
static const ALIGN_ASSET(2) char sHowlIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWolfHowlTex";
static const ALIGN_ASSET(2) char sHangBiteIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWolfHangBiteTex";
static const ALIGN_ASSET(2) char sMidnaChargeIconTex[] = "__OTR__textures/icon_item_custom/gItemIconWolfMidnaChargeTex";

const char* const kWolfButtonNames[WOLF_BUTTON_COUNT + 1] = {
    "C-Down", "C-Left", "C-Right", "C-Up", "D-Pad Down", "L", "D-Pad Up", "D-Pad Left", "D-Pad Right", "None",
};
static const char* const kDetransformChoices[WOLF_BUTTON_COUNT + 2] = {
    "Crystal's button", "C-Down",     "C-Left",      "C-Right", "C-Up", "D-Pad Down", "L",
    "D-Pad Up",         "D-Pad Left", "D-Pad Right", "None",
};
static const uint16_t kButtons[WOLF_BUTTON_COUNT + 1] = {
    BTN_CDOWN, BTN_CLEFT, BTN_CRIGHT, BTN_CUP, BTN_DDOWN, BTN_L, BTN_DUP, BTN_DLEFT, BTN_DRIGHT, 0,
};
#ifdef S2H_MOD
#define RANDO_OPTION_CVAR_PREFIX "gRando.ModOptions."
// The ModApi item button behind each choice: C-Left, C-Down, C-Right, then D-Right, D-Left, D-Down, D-Up from 5.
static const int8_t kItemButtonIndices[WOLF_BUTTON_COUNT + 1] = {
    2, 1, 3, NO_BUTTON_INDEX, 7, NO_BUTTON_INDEX, 8, 6, 5, NO_BUTTON_INDEX,
};
static const char* const kButtonTextNames[WOLF_BUTTON_COUNT + 1] = {
    "%y\xB7%w", "%y\xB8%w", "%y\xB9%w",   "%y\xB6%w",    "%yD-Down%w",
    "%y\xB3%w", "%yD-Up%w", "%yD-Left%w", "%yD-Right%w", "%yits button%w",
};
#else
#define RANDO_OPTION_CVAR_PREFIX "gRandoSettings.Mods."
// The save's item button (C-Left, C-Down, C-Right, D-Up, D-Down, D-Left, D-Right) behind each choice.
static const int8_t kItemButtonIndices[WOLF_BUTTON_COUNT + 1] = {
    2, 1, 3, NO_BUTTON_INDEX, 5, NO_BUTTON_INDEX, 4, 6, 7, NO_BUTTON_INDEX,
};
static const char* const kButtonTextNames[WOLF_BUTTON_COUNT + 1] = {
    "%y\xA6%w", "%y\xA7%w", "%y\xA8%w",   "%y\xA5%w",    "%yD-Down%w",
    "%y\xA2%w", "%yD-Up%w", "%yD-Left%w", "%yD-Right%w", "%yits button%w",
};
#endif
static const char* const kOffOn[] = { "Off", "On" };
static const char kPoolEffect[] =
    "On: the seed hides it, and in a randomizer file the wolf has it only once Link finds it. Off: the wolf has it "
    "as soon as Link has the Shadow Crystal. Outside the randomizer the Shadow Crystal brings every skill. Needs "
    "\"Wolf skills in item pool\".";
static const char kMasterTooltip[] =
    "Lets the options below put the wolf's skills in the seed. Off: no skill is in the seed, and the wolf has every "
    "skill once Link has the Shadow Crystal, as outside the randomizer.";

static const WolfSkillInfo kSkills[WOLF_SKILL_COUNT] = {
    [WOLF_SKILL_SENSES] = {
        .name = "Wolf Senses",
        .summary = "Wolf Senses: its button (C-Left by default) opens the wolf's senses, which show what eyes "
                   "cannot see and the scents it can follow; press again to close them.",
        .itemKey = "nei.wolf_link.senses",
        .icon = sSensesIconTex,
        .poolOption = "wolf_link.pool.senses",
        .buttonCvar = "gMods.WolfLink.SensesButton",
        .defaultButton = WOLF_BUTTON_C_LEFT,
        .textBeforeButton = "You got the %rWolf Senses%w!&As the wolf, press ",
        .textAfterButton = " to&sense what eyes cannot see.",
    },
    [WOLF_SKILL_DIG] = {
        .name = "Wolf Dig",
        .summary = "Wolf Dig: its button (C-Right by default) digs the ground in front of the wolf. Soft soil "
                   "wakes, hidden grottos open and the wolf dives in, loose earth turns up rupees and more, and "
                   "the graveyard keeps a reward for the first dig.",
        .itemKey = "nei.wolf_link.dig",
        .icon = sDigIconTex,
        .poolOption = "wolf_link.pool.dig",
        .buttonCvar = "gMods.WolfLink.DigButton",
        .defaultButton = WOLF_BUTTON_C_RIGHT,
        .textBeforeButton = "You got %rWolf Dig%w!&As the wolf, press ",
        .textAfterButton = " to dig.&Soft soil and hidden grottos&wait under the ground.",
    },
    [WOLF_SKILL_HOWL] = {
        .name = "Wolf Howl",
        .summary = "Wolf Howl: its button (C-Down by default) sits the wolf down to howl. The notes are the "
                   "ocarina's, so the songs Link knows work as they do on the ocarina.",
        .itemKey = "nei.wolf_link.howl",
        .icon = sHowlIconTex,
        .poolOption = "wolf_link.pool.howl",
        .buttonCvar = "gMods.WolfLink.HowlButton",
        .defaultButton = WOLF_BUTTON_C_DOWN,
        .textBeforeButton = "You got %rWolf Howl%w!&As the wolf, press ",
        .textAfterButton = " to&howl the ocarina's songs.",
    },
    [WOLF_SKILL_HANG_BITE] = {
        .name = "Hang-Bite",
        .summary = "Hang-Bite: always on. When the wolf's targeted leap bites a large enemy or a Poe, the wolf "
                   "hangs on its back and keeps biting while A is mashed.",
        .itemKey = "nei.wolf_link.hang_bite",
        .icon = sHangBiteIconTex,
        .poolOption = "wolf_link.pool.hang_bite",
        .defaultButton = WOLF_BUTTON_NONE,
        .textBeforeButton = "You got the %rHang-Bite%w!&As the wolf, leap at a large&enemy while targeting it "
                            "to&latch onto its back.",
        .textAfterButton = "",
    },
    [WOLF_SKILL_MIDNA_CHARGE] = {
        .name = "Midna's Charge",
        .summary = "Midna's Charge: always on. Holding B as the wolf raises Midna's dome; every enemy inside is "
                   "marked, and letting go leaps at each of them in turn with a jump attack's force.",
        .itemKey = "nei.wolf_link.midna_charge",
        .icon = sMidnaChargeIconTex,
        .poolOption = "wolf_link.pool.midna_charge",
        .defaultButton = WOLF_BUTTON_NONE,
        .textBeforeButton = "You got %rMidna's Charge%w!&As the wolf, hold %bB%w to raise&Midna's dome, then let go "
                            "to&strike every enemy inside.",
        .textAfterButton = "",
    },
};

static const WolfButtonWord kSkillWords[WOLF_SKILL_COUNT] = {
    [WOLF_SKILL_SENSES] = WOLF_WORD_SENSE,      [WOLF_SKILL_DIG] = WOLF_WORD_DIG,
    [WOLF_SKILL_HOWL] = WOLF_WORD_HOWL,         [WOLF_SKILL_HANG_BITE] = WOLF_WORD_NONE,
    [WOLF_SKILL_MIDNA_CHARGE] = WOLF_WORD_NONE,
};

static WolfSkillLabels sLabels[WOLF_SKILL_COUNT];
static SOHCustomItemRandomizer sLogic[WOLF_SKILL_COUNT];
static bool sIsDetransformRequested;

static bool HasButton(WolfSkill skill) {
    return kSkills[skill].buttonCvar != NULL;
}

static WolfButton ToButton(int32_t choice, WolfButton fallback) {
    return (choice >= 0 && choice <= WOLF_BUTTON_NONE) ? (WolfButton)choice : fallback;
}

static WolfButton GetChosenButton(WolfSkill skill) {
    if (!HasButton(skill)) {
        return WOLF_BUTTON_NONE;
    }
    return ToButton(CVarGetInteger(kSkills[skill].buttonCvar, kSkills[skill].defaultButton),
                    kSkills[skill].defaultButton);
}

// "Crystal's button" leaves the detransform to the crystal item itself.
static WolfButton GetDetransformButton(void) {
    const int32_t choice = CVarGetInteger(DETRANSFORM_BUTTON_CVAR, CRYSTAL_BUTTON_CHOICE);

    if (choice == CRYSTAL_BUTTON_CHOICE) {
        return WOLF_BUTTON_NONE;
    }
    return ToButton(choice - 1, WOLF_BUTTON_NONE);
}

static bool IsItemButtonActive(int8_t index) {
    return index >= FIRST_C_BUTTON_INDEX &&
           (index < WOLF_FIRST_DPAD_SLOT || CVarGetInteger(WOLF_DPAD_ITEMS_CVAR, 0) != 0);
}

// The button the Shadow Crystal is equipped to and usable from, or WOLF_BUTTON_NONE.
static WolfButton GetCrystalButton(void) {
    if (!SOH_MOD_API_HAS(gApi, GetEquippedCustomItem)) {
        return WOLF_BUTTON_NONE;
    }
    for (int32_t button = 0; button < WOLF_BUTTON_COUNT; button++) {
        const int8_t index = kItemButtonIndices[button];
        const char* key = IsItemButtonActive(index) ? gApi->GetEquippedCustomItem((uint8_t)index) : NULL;

        if (key != NULL && strcmp(key, WOLF_CRYSTAL_KEY) == 0) {
            return (WolfButton)button;
        }
    }
    return WOLF_BUTTON_NONE;
}

// A skill on the crystal's button yields it to the crystal.
static WolfButton GetSkillButton(WolfSkill skill, WolfButton crystalButton) {
    const WolfButton button = GetChosenButton(skill);

    return (button == crystalButton) ? WOLF_BUTTON_NONE : button;
}

static bool IsInSeedPool(WolfSkill skill) {
    return SOH_MOD_API_HAS(gApi, GetRandoOption) && gApi->GetRandoOption(POOL_MASTER_OPTION) != 0 &&
           gApi->GetRandoOption(kSkills[skill].poolOption) != 0;
}

static bool HasRandoFlags(void) {
    return SOH_MOD_API_HAS(gApi, GetRandoFlag) && SOH_MOD_API_HAS(gApi, SetRandoFlag);
}

static bool IsSkillRemoved(WolfSkill skill) {
    return HasRandoFlags() && gApi->GetRandoFlag(sLabels[skill].removedFlag);
}

bool IsWolfSkillOwned(WolfSkill skill) {
    assert(skill >= 0 && skill < WOLF_SKILL_COUNT);
    if (gApi->IsCustomItemOwned(kSkills[skill].itemKey)) {
        return true;
    }
    if (IsSkillRemoved(skill)) {
        return false;
    }
    if (WOLF_IS_RANDO && IsInSeedPool(skill)) {
        return false;
    }
    return gApi->IsCustomItemOwned(WOLF_CRYSTAL_KEY);
}

static bool IsPadFreeForSkills(PlayState* play, Player* player) {
    return play->msgCtx.msgMode == MSGMODE_NONE && !(player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING);
}

static bool WasButtonPressed(PlayState* play, WolfButton button) {
    return button != WOLF_BUTTON_NONE && (play->state.input[0].press.button & kButtons[button]) != 0;
}

bool WasWolfSkillPressed(PlayState* play, WolfSkill skill) {
    Player* player = GET_PLAYER(play);
    const WolfButton button = GetSkillButton(skill, GetCrystalButton());

    return gIsWolf && WasButtonPressed(play, button) && IsPadFreeForSkills(play, player) && IsWolfSkillOwned(skill);
}

static bool CanDetransformFromButton(void) {
    return CVarGetInteger(DETRANSFORM_WITHOUT_ITEM_CVAR, 0) != 0 || GetCrystalButton() != WOLF_BUTTON_NONE;
}

static uint16_t GetReservedButtons(void) {
    const WolfButton crystalButton = GetCrystalButton();
    const WolfButton detransformButton = GetDetransformButton();
    uint16_t buttons = 0;

    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        buttons |= kButtons[GetSkillButton(skill, crystalButton)];
    }
    if (detransformButton != crystalButton) {
        buttons |= kButtons[detransformButton];
    }
    return buttons;
}

static void HideReservedButtons(Player* player, Input* input) {
    if (!gIsWolf) {
        return;
    }

    const uint16_t reserved = GetReservedButtons();

    input->cur.button &= ~reserved;
    input->press.button &= ~reserved;
}

static bool WasDetransformPressed(PlayState* play) {
    const WolfButton button = GetDetransformButton();

    return button != GetCrystalButton() && WasButtonPressed(play, button) && CanDetransformFromButton();
}

// Runs outside the form's update, where the crystal item itself would start the change back to Link.
static void DetransformOnRequest(WOLF_PLAYER_UPDATE_PARAMS) {
    PlayState* play = gPlayState;
    const bool isRequested = sIsDetransformRequested;

    sIsDetransformRequested = false;
    if (!isRequested || play == NULL || !gIsWolf) {
        return;
    }

    Player* player = GET_PLAYER(play);

    if (CanUseShadowCrystal(player, play)) {
        UseShadowCrystal(play, player);
    }
}

// The minimap reads L from the raw pad after the player updates, so a skill on L must not also toggle it.
static void TakeLFromMinimap(PlayState* play) {
    if (GetReservedButtons() & BTN_L) {
        play->state.input[0].press.button &= ~BTN_L;
    }
}

static void UpdateSkillButtons(PlayState* play, WolfBody* body) {
    Player* player = body->player;

    if (player == NULL || !gIsWolf) {
        return;
    }
    if (WasWolfSkillPressed(play, WOLF_SKILL_SENSES) && CanToggleWolfSenses(play)) {
        ToggleWolfSenses(play);
    }
    if (IsPadFreeForSkills(play, player) && WasDetransformPressed(play)) {
        sIsDetransformRequested = true;
    }
    TakeLFromMinimap(play);
}

static bool IsSkillUsable(PlayState* play, WolfSkill skill) {
    if (skill == WOLF_SKILL_SENSES) {
        return CanToggleWolfSenses(play);
    }
    return gWolf.ownsPlayer && IsFreeProc(gWolf.proc);
}

// The button shows its word; the icon stands in where the game's textures lack a letter.
static const char* GetButtonTexture(WolfButtonWord word, const char* icon) {
    const char* texture = GetWolfButtonWordTexture(word);
    return (texture != NULL) ? texture : icon;
}

s32 GetWolfButtonBindings(PlayState* play, WolfButtonBinding* bindings, s32 capacity) {
    const WolfButton crystalButton = GetCrystalButton();
    const WolfButton detransformButton = GetDetransformButton();
    s32 count = 0;

    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT && count < capacity; skill++) {
        const WolfButton button = GetSkillButton(skill, crystalButton);

        if (button != WOLF_BUTTON_NONE && IsWolfSkillOwned(skill)) {
            bindings[count++] = (WolfButtonBinding){ kItemButtonIndices[button],
                                                     GetButtonTexture(kSkillWords[skill], kSkills[skill].icon),
                                                     IsSkillUsable(play, skill) };
        }
    }
    if (count < capacity && detransformButton != WOLF_BUTTON_NONE && detransformButton != crystalButton &&
        CanDetransformFromButton()) {
        Player* player = GET_PLAYER(play);

        bindings[count++] =
            (WolfButtonBinding){ kItemButtonIndices[detransformButton], GetButtonTexture(WOLF_WORD_LINK, sIconTex),
                                 CanUseShadowCrystal(player, play) };
    }
    return count;
}

static void FormatItemText(WolfSkill skill) {
    const WolfSkillInfo* info = &kSkills[skill];
    const char* buttonName = HasButton(skill) ? kButtonTextNames[GetChosenButton(skill)] : "";
    const int32_t length = snprintf(sLabels[skill].itemText, ITEM_TEXT_SIZE, "%s%s%s", info->textBeforeButton,
                                    buttonName, info->textAfterButton);

    assert(length > 0 && length < ITEM_TEXT_SIZE);
}

// The player may have moved the skill to another button since the text was registered.
static void PrepareTextbox(Actor* actor, PlayState* play, GetItemEntry* entry, const char** key) {
    if (*key == NULL) {
        return;
    }
    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        if (HasButton(skill) && strcmp(*key, kSkills[skill].itemKey) == 0) {
            FormatItemText(skill);
            Z64Items_UpdateText(gApi, kSkills[skill].itemKey, SOH_ITEM_TEXT_GET_ITEM, sLabels[skill].itemText);
        }
    }
}

static void DrawSensesItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sSensesIconTex);
}

static void DrawDigItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sDigIconTex);
}

static void DrawHowlItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sHowlIconTex);
}

static void DrawHangBiteItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sHangBiteIconTex);
}

static void DrawMidnaChargeItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sMidnaChargeIconTex);
}

static void (*const kItemDraws[WOLF_SKILL_COUNT])(PlayState*, GetItemEntry*) = {
    [WOLF_SKILL_SENSES] = DrawSensesItem,
    [WOLF_SKILL_DIG] = DrawDigItem,
    [WOLF_SKILL_HOWL] = DrawHowlItem,
    [WOLF_SKILL_HANG_BITE] = DrawHangBiteItem,
    [WOLF_SKILL_MIDNA_CHARGE] = DrawMidnaChargeItem,
};

static void RegisterSkillItem(WolfSkill skill) {
    const WolfSkillInfo* info = &kSkills[skill];
    SOHCustomItemRandomizer* logic = &sLogic[skill];
    SOHCustomItemDefinition definition = Z64Items_Define(info->itemKey, info->icon, NULL);

    *logic = (SOHCustomItemRandomizer){
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = info->itemKey,
        .hintKey = info->itemKey,
        .progressionGroup = "",
        .poolCountOption = info->poolOption,
        .poolModeOption = POOL_MASTER_OPTION,
        .poolModeValue = 1,
    };
    FormatItemText(skill);
    definition.displayName = info->name;
    definition.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    definition.getItemEntry.drawFunc = kItemDraws[skill];
    Z64Items_SetTextbox(&definition, sLabels[skill].itemText);
    Z64Items_SetLogic(&definition, logic);
    if (!Z64Items_Register(gApi, &definition)) {
        gApi->Log(info->itemKey);
    }
}

static void RegisterPoolOption(const char* key, const char* label, const char* tooltip) {
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    option.key = key;
    option.label = label;
    option.tooltip = tooltip;
    option.values = kOffOn;
    option.valueCount = ARRAY_COUNT(kOffOn);
    option.defaultValue = 1;
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    gApi->RegisterRandoOption(&option);
}

static void WriteLabels(void) {
    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        const WolfSkillInfo* info = &kSkills[skill];
        WolfSkillLabels* labels = &sLabels[skill];

        snprintf(labels->pool, LABEL_SIZE, "%s in pool", info->name);
        snprintf(labels->poolCvar, LABEL_SIZE, RANDO_OPTION_CVAR_PREFIX "%s", info->poolOption);
        snprintf(labels->poolTooltip, TOOLTIP_SIZE, "%s\n\n%s", info->summary, kPoolEffect);
        snprintf(labels->buttonLabel, LABEL_SIZE, "%s Button", info->name);
        snprintf(labels->removedFlag, LABEL_SIZE, REMOVED_FLAG_PREFIX "%s", info->itemKey);
    }
}

void InitWolfSkills(void) {
    WriteLabels();
    if (SOH_MOD_API_HAS(gApi, RegisterRandoOption)) {
        RegisterPoolOption(POOL_MASTER_OPTION, "Wolf skills in item pool", kMasterTooltip);
        for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
            RegisterPoolOption(kSkills[skill].poolOption, sLabels[skill].pool, sLabels[skill].poolTooltip);
        }
    }
    if (SOH_MOD_API_HAS(gApi, SetCustomItemOwned)) {
        for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
            RegisterSkillItem(skill);
        }
    }
    if (SOH_MOD_API_HAS(gApi, RegisterRandoFlag)) {
        for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
            gApi->RegisterRandoFlag(sLabels[skill].removedFlag);
        }
    }
    RegisterWolfFrameHook(UpdateSkillButtons);
    SOH_REGISTER_HOOK(gApi, OnPlayerFilterInput, HideReservedButtons);
    SOH_REGISTER_HOOK(gApi, OnResolveCustomGetItem, PrepareTextbox);
    SOH_REGISTER_HOOK(gApi, OnPlayerUpdate, DetransformOnRequest);
    InitWolfSkillsHud();
}

SOHModMenuWidget MakeWolfMenuWidget(WolfMenuColumn column, SOHModMenuWidgetType type, const char* label) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = WOLF_MENU_SECTION;
    widget.sidebar = WOLF_MENU_SIDEBAR;
    widget.column = (uint8_t)column;
    widget.type = type;
    widget.label = label;
    return widget;
}

void RegisterWolfSkillPoolMenu(void) {
    SOHModMenuWidget master =
        MakeWolfMenuWidget(WOLF_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, "Wolf skills in item pool");

    master.cvar = RANDO_OPTION_CVAR_PREFIX POOL_MASTER_OPTION;
    master.defaultInt = 1;
    master.tooltip = kMasterTooltip;
    gApi->RegisterMenuWidget(&master);
    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        SOHModMenuWidget widget = MakeWolfMenuWidget(WOLF_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, sLabels[skill].pool);

        widget.cvar = sLabels[skill].poolCvar;
        widget.defaultInt = 1;
        widget.tooltip = sLabels[skill].poolTooltip;
        gApi->RegisterMenuWidget(&widget);
    }
}

static void RegisterButtonCombo(const char* label, const char* cvar, int32_t defaultChoice, const char* tooltip) {
    SOHModMenuWidget widget = MakeWolfMenuWidget(WOLF_MENU_CONFIG, SOH_MOD_MENU_COMBOBOX, label);

    widget.cvar = cvar;
    widget.values = kWolfButtonNames;
    widget.valueCount = ARRAY_COUNT(kWolfButtonNames);
    widget.defaultInt = defaultChoice;
    widget.tooltip = tooltip;
    gApi->RegisterMenuWidget(&widget);
}

static void RegisterDetransformWidgets(void) {
    SOHModMenuWidget button = MakeWolfMenuWidget(WOLF_MENU_CONFIG, SOH_MOD_MENU_COMBOBOX, "Detransform Button");
    SOHModMenuWidget withoutItem =
        MakeWolfMenuWidget(WOLF_MENU_CONFIG, SOH_MOD_MENU_CHECKBOX, "Detransform without item");

    button.cvar = DETRANSFORM_BUTTON_CVAR;
    button.values = kDetransformChoices;
    button.valueCount = ARRAY_COUNT(kDetransformChoices);
    button.defaultInt = CRYSTAL_BUTTON_CHOICE;
    button.tooltip = "The button that turns the wolf back into Link. Crystal's button: the Shadow Crystal does it "
                     "from the button it is equipped to, as it turned Link into the wolf. Any other button does "
                     "it too, while the crystal is on a button or \"Detransform without item\" is on.";
    gApi->RegisterMenuWidget(&button);
    withoutItem.cvar = DETRANSFORM_WITHOUT_ITEM_CVAR;
    withoutItem.tooltip = "The Detransform Button turns the wolf back into Link even when the Shadow Crystal is "
                          "not on any button. Turning into the wolf still takes the crystal. Needs a Detransform "
                          "Button other than \"Crystal's button\".";
    gApi->RegisterMenuWidget(&withoutItem);
}

void RegisterWolfSkillButtonMenu(void) {
    for (int32_t skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        if (HasButton(skill)) {
            RegisterButtonCombo(sLabels[skill].buttonLabel, kSkills[skill].buttonCvar, kSkills[skill].defaultButton,
                                kSkills[skill].summary);
        }
    }
    RegisterDetransformWidgets();
}

void SetWolfSkillOwned(WolfSkill skill, bool isOwned) {
    assert(skill >= 0 && skill < WOLF_SKILL_COUNT);
    gApi->SetCustomItemOwned(kSkills[skill].itemKey, isOwned);
    if (HasRandoFlags()) {
        gApi->SetRandoFlag(sLabels[skill].removedFlag, !isOwned);
    }
}

const char* GetWolfSkillName(WolfSkill skill) {
    return kSkills[skill].name;
}

const char* GetWolfSkillSummary(WolfSkill skill) {
    return kSkills[skill].summary;
}

const char* GetWolfSkillIconPath(WolfSkill skill) {
    return kSkills[skill].icon + OTR_PREFIX_LENGTH;
}

bool HasWolfSkillButton(WolfSkill skill) {
    return HasButton(skill);
}

WolfButton GetWolfSkillButton(WolfSkill skill) {
    return HasButton(skill) ? GetChosenButton(skill) : WOLF_BUTTON_NONE;
}

void SetWolfSkillButton(WolfSkill skill, WolfButton button) {
    if (!HasButton(skill)) {
        return;
    }
    CVarSetInteger(kSkills[skill].buttonCvar, button);
    CVarSave();
}
