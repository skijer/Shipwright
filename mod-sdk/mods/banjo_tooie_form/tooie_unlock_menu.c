#include "tooie_unlock_menu.h"

#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_save_editor.h"
#include "tooie_unlock_modes.h"

#define LINE_SIZE 256
#define ID_SIZE 32
#define FULL_WIDTH (-1.0f)

static const char* GetValueName(TooieUnlockChoice choice, int32_t value) {
    return TooieUnlockModes_GetChoice(choice)->values[value];
}

static void DrawChoice(TooieUnlockChoice choice) {
    const TooieChoiceInfo* info = TooieUnlockModes_GetChoice(choice);
    int32_t value = TooieUnlockModes_GetMenuValue(choice);
    char id[ID_SIZE];

    snprintf(id, sizeof(id), "##unlock_choice%d", choice);
    ModUI_Text(info->label);
    ModUI_SetNextItemWidth(FULL_WIDTH);
    if (ModUI_Combo(id, &value, info->values, info->count)) {
        TooieUnlockModes_SetMenuValue(choice, value);
        CVarSave();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip(info->tooltip);
    }
}

static bool IsMenuSelling(void) {
    return TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_FORMS) == TOOIE_FORMS_TOKEN_SHOP;
}

static void DrawSeedModes(void) {
    const TooieFormsMode forms = TooieUnlockModes_GetForms();
    const char* tokens = GetValueName(TOOIE_CHOICE_TOKENS, TooieUnlockModes_GetTokenSource());
    const bool isSelling = forms == TOOIE_FORMS_TOKEN_SHOP;
    char line[LINE_SIZE];

    if (TooieUnlockModes_IsOldSeed()) {
        ModUI_TextWrapped("This file's seed is older than these choices: it keeps the options it was made with. The "
                          "choices are for the next seed.");
        return;
    }
    snprintf(line, sizeof(line), "This file's seed: forms %s%s%s; moveset %s. The choices above are for the next seed.",
             GetValueName(TOOIE_CHOICE_FORMS, forms), isSelling ? ", " : "", isSelling ? tokens : "",
             GetValueName(TOOIE_CHOICE_MOVESET, TooieUnlockModes_GetMoveset()));
    ModUI_TextWrapped(line);
}

// What the menu asks for and only a seed could give.
static void DrawSeedlessNotes(void) {
    if (TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_FORMS) == TOOIE_FORMS_RANDOMIZED) {
        ModUI_TextWrapped("No forms are hidden in this file, so Randomized forms play as Free here.");
    }
    if (TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_MOVESET) == TOOIE_MOVESET_RANDOMIZED) {
        ModUI_TextWrapped("No moves are hidden in this file, so the Randomized moveset plays as Free here.");
    }
    if (IsMenuSelling() && TooieUnlockModes_GetMenuValue(TOOIE_CHOICE_TOKENS) == TOOIE_TOKENS_BANJO) {
        ModUI_TextWrapped("No Mumbo Tokens or Glowbos are hidden in this file, so the shop takes Gold Skulltula "
                          "tokens too, as Merged does.");
    }
}

static void DrawFileNote(void) {
    if (!TooieSaveEditor_IsFileLoaded()) {
        ModUI_TextWrapped("The next seed takes these choices; a file without a seed follows them right away.");
        return;
    }
    if (TooieUnlockModes_IsFollowingMenu()) {
        DrawSeedlessNotes();
    } else {
        DrawSeedModes();
    }
}

static void DrawUnlockMenu(void) {
    ModUI_SeparatorText("Forms and Moves");
    DrawChoice(TOOIE_CHOICE_FORMS);
    ModUI_BeginDisabled(!IsMenuSelling());
    DrawChoice(TOOIE_CHOICE_TOKENS);
    ModUI_EndDisabled();
    DrawChoice(TOOIE_CHOICE_MOVESET);
    DrawFileNote();
    ModUI_SeparatorText("Randomizer Extras");
}

void TooieUnlockMenu_Register(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    if (!SOH_MOD_API_HAS(api, RegisterRandoOption)) {
        return;
    }
    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = column;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "banjo_tooie_form.unlock_menu";
    widget.onChange = DrawUnlockMenu;
    api->RegisterMenuWidget(&widget);
}
