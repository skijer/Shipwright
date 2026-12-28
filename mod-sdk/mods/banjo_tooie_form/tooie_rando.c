#include "tooie_rando.h"

#include <stdio.h>
#include <string.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "z64itemdraw.h"
#include "z64items.h"

#include "tooie_drops.h"
#include "tooie_fx.h"
#include "tooie_item_icons.h"
#include "tooie_rom.h"
#include "tooie_unlock_catalog.h"
#include "tooie_unlock_modes.h"

#define MAX_ITEMS (TOOIE_UNLOCK_FORM_COUNT + TOOIE_UNLOCK_SHOE_COUNT + TOOIE_UNLOCK_MOVE_COUNT + TOOIE_CATEGORY_COUNT)
#define GLOWBO_SCALE 0.1f
// "0" to the largest maxCopies of a category.
#define COUNT_NAME_COUNT 51
#define COUNT_NAME_SIZE 4
#define COUNT_LABEL_SIZE 48
#define COUNT_INPUT_WIDTH 130.0f

static const char* const kOffOn[] = { "Off", "On" };

static const SOHModApi* sApi;
static SOHCustomItemRandomizer sLogic[MAX_ITEMS];
static uint32_t sItemCount;
static bool sHasOptions;

static bool IsCounted(const char* key, TooieUnlockCategory category) {
    return strcmp(key, TooieUnlockCatalog_GetCounted(category)->itemKey) == 0;
}

static bool DrawCountedModel(PlayState* play, const char* key) {
    if (!bt_is_rom_loaded()) {
        return false;
    }
    if (IsCounted(key, TOOIE_CATEGORY_GLOWBOS)) {
        TooieFx_DrawGetItemModel(play, TOOIE_GLOWBO_MODEL, GLOWBO_SCALE);
        return true;
    }
    if (IsCounted(key, TOOIE_CATEGORY_EGG_NESTS)) {
        TooieDrops_DrawEggNestItem(play);
        return true;
    }
    if (IsCounted(key, TOOIE_CATEGORY_FEATHER_NESTS)) {
        TooieDrops_DrawFeatherNestItem(play);
        return true;
    }
    return false;
}

// One draw for every item: the registry keeps each item's runtime id in its entry's tableId.
static void DrawItem(PlayState* play, GetItemEntry* entry) {
    const SOHCustomItemDefinition* item = sApi->FindCustomItemByRuntimeId(entry->tableId);

    if (item == NULL || DrawCountedModel(play, item->key)) {
        return;
    }
    Z64Items_DrawIconBillboard(play, item->iconPath);
}

// What the Token Shop could sell goes with the forms choice; the rest are the moveset's.
static void GateByMode(SOHCustomItemRandomizer* logic, const TooieUnlockEntry* entry) {
    const bool isSellable = entry->currency != TOOIE_UNLOCK_CURRENCY_NONE;

    logic->poolCount = 1;
    logic->poolModeOption = isSellable ? TOOIE_FORMS_MODE_OPTION : TOOIE_MOVESET_MODE_OPTION;
    logic->poolModeValue = isSellable ? (int32_t)TOOIE_FORMS_RANDOMIZED : (int32_t)TOOIE_MOVESET_RANDOMIZED;
}

static void GateCounted(SOHCustomItemRandomizer* logic, TooieUnlockCategory category) {
    const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);

    logic->poolCount = 0;
    logic->poolCountOption = TooieUnlockCatalog_GetCountOption(category);
    logic->poolModeOption = info->optionKey;
    logic->poolModeValue = 1;
}

static SOHCustomItemRandomizer* MakeLogic(const TooieUnlockEntry* entry) {
    SOHCustomItemRandomizer* logic = &sLogic[sItemCount++];

    *logic = (SOHCustomItemRandomizer){
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = entry->itemKey,
        .hintKey = entry->itemKey,
        .progressionGroup = "",
    };
    return logic;
}

static void RegisterItem(const TooieUnlockEntry* entry, const SOHCustomItemRandomizer* logic,
                         SOHCustomItemStateFunc onReceive) {
    SOHCustomItemDefinition item = Z64Items_Define(entry->itemKey, TooieItemIcons_GetPath(entry->spriteId), NULL);

    item.displayName = entry->name;
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    item.getItemEntry.drawFunc = DrawItem;
    item.onReceive = onReceive;
    Z64Items_SetTextbox(&item, entry->getItemText);
    Z64Items_SetLogic(&item, logic);
    if (!Z64Items_Register(sApi, &item)) {
        sApi->Log(entry->itemKey);
    }
}

static void RegisterUnlockItem(const TooieUnlockEntry* entry) {
    if (entry->itemKey == NULL) {
        return;
    }

    SOHCustomItemRandomizer* logic = MakeLogic(entry);

    GateByMode(logic, entry);
    RegisterItem(entry, logic, NULL);
}

static SOHCustomItemStateFunc FindCountedReceiver(TooieUnlockCategory category) {
    switch (category) {
        case TOOIE_CATEGORY_EGG_NESTS:
            return TooieDrops_ReceiveEggNest;
        case TOOIE_CATEGORY_FEATHER_NESTS:
            return TooieDrops_ReceiveFeatherNest;
        default:
            return TooieUnlockCatalog_ReceiveCounted;
    }
}

static void RegisterItems(void) {
    for (int32_t form = 0; form < TOOIE_UNLOCK_FORM_COUNT; form++) {
        RegisterUnlockItem(TooieUnlockCatalog_GetForm(form));
    }
    for (int32_t shoe = 0; shoe < TOOIE_UNLOCK_SHOE_COUNT; shoe++) {
        RegisterUnlockItem(TooieUnlockCatalog_GetShoe(shoe));
    }
    for (int32_t move = 0; move < TOOIE_UNLOCK_MOVE_COUNT; move++) {
        RegisterUnlockItem(TooieUnlockCatalog_GetMove(move));
    }
    for (int32_t category = TOOIE_CATEGORY_GLOWBOS; category < TOOIE_CATEGORY_COUNT; category++) {
        const TooieUnlockEntry* entry = TooieUnlockCatalog_GetCounted(category);
        SOHCustomItemRandomizer* logic = MakeLogic(entry);

        GateCounted(logic, category);
        RegisterItem(entry, logic, FindCountedReceiver(category));
    }
}

static const char* const* GetCountNames(void) {
    static char sNames[COUNT_NAME_COUNT][COUNT_NAME_SIZE];
    static const char* sPointers[COUNT_NAME_COUNT];

    for (int32_t count = 0; count < COUNT_NAME_COUNT; count++) {
        snprintf(sNames[count], COUNT_NAME_SIZE, "%d", count);
        sPointers[count] = sNames[count];
    }
    return sPointers;
}

static void RegisterCountOption(TooieUnlockCategory category) {
    static char sLabels[TOOIE_CATEGORY_COUNT][COUNT_LABEL_SIZE];
    const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    snprintf(sLabels[category], COUNT_LABEL_SIZE, "%s hidden", info->label);
    option.key = TooieUnlockCatalog_GetCountOption(category);
    option.label = sLabels[category];
    option.tooltip = info->tooltip;
    option.values = GetCountNames();
    option.valueCount = info->maxCopies + 1;
    option.defaultValue = info->copies;
    option.widget = SOH_MOD_RANDO_WIDGET_SLIDER;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    sApi->RegisterRandoOption(&option);
}

static void RegisterOptions(void) {
    for (int32_t category = 0; category < TOOIE_CATEGORY_COUNT; category++) {
        const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);
        SOHModRandoOption option = { sizeof(SOHModRandoOption) };

        option.key = info->optionKey;
        option.label = info->label;
        option.tooltip = info->tooltip;
        option.values = kOffOn;
        option.valueCount = ARRAY_COUNT(kOffOn);
        option.defaultValue = 0;
        option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
        option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
        sApi->RegisterRandoOption(&option);
        if (category >= TOOIE_CATEGORY_GLOWBOS) {
            RegisterCountOption(category);
        }
    }
    sHasOptions = true;
}

// Honeycombs and swim levels mean nothing while Banjo shares Link's health and swimming: the seed never gets them.
static void ClearOptionsWithoutTheirSwitch(void) {
    for (int32_t category = 0; category < TOOIE_CATEGORY_COUNT; category++) {
        const char* requiredCvar = TooieUnlockCatalog_GetCategory(category)->requiredCvar;
        const char* optionCvar = TooieUnlockCatalog_GetCategoryCvar(category);

        if (requiredCvar != NULL && CVarGetInteger(requiredCvar, 0) == 0 && CVarGetInteger(optionCvar, 0) != 0) {
            CVarSetInteger(optionCvar, 0);
        }
    }
}

// The get-item textbox shows the icon: the ROM is read, and the icons painted, before the first one opens.
static void PaintIconsForTextbox(Actor* actor, PlayState* play, GetItemEntry* entry, const char** key) {
    if (*key == NULL || strncmp(*key, "banjo_tooie_form.", strlen("banjo_tooie_form.")) != 0) {
        return;
    }
    if (TooieRom_LoadOnce()) {
        TooieItemIcons_PaintOnce();
    }
}

void TooieRando_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterRandoOption) || !SOH_MOD_API_HAS(api, FindCustomItemByRuntimeId)) {
        return;
    }
    RegisterOptions();
    RegisterItems();
    SOH_REGISTER_HOOK(api, OnResolveCustomGetItem, PaintIconsForTextbox);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, TooieItemIcons_PaintOnce);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, ClearOptionsWithoutTheirSwitch);
}

// The shop's choice decides whether its tokens are hidden; the others hide none at 0.
static bool FollowsShop(TooieUnlockCategory category) {
    return category == TOOIE_CATEGORY_GLOWBOS || category == TOOIE_CATEGORY_MUMBO_TOKENS;
}

static int32_t ReadCount(TooieUnlockCategory category) {
    const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);

    if (CVarGetInteger(TooieUnlockCatalog_GetCategoryCvar(category), 0) == 0) {
        return 0;
    }
    return CLAMP(CVarGetInteger(TooieUnlockCatalog_GetCountCvar(category), info->copies), 0, info->maxCopies);
}

static void WriteCount(TooieUnlockCategory category, int32_t count) {
    const int32_t kept = CLAMP(count, 0, TooieUnlockCatalog_GetCategory(category)->maxCopies);

    CVarSetInteger(TooieUnlockCatalog_GetCountCvar(category), kept);
    if (!FollowsShop(category)) {
        CVarSetInteger(TooieUnlockCatalog_GetCategoryCvar(category), kept > 0);
    }
    CVarSave();
}

static bool CanHide(TooieUnlockCategory category) {
    const char* requiredCvar = TooieUnlockCatalog_GetCategory(category)->requiredCvar;

    if (FollowsShop(category)) {
        return CVarGetInteger(TooieUnlockCatalog_GetCategoryCvar(category), 0) != 0;
    }
    return requiredCvar == NULL || CVarGetInteger(requiredCvar, 0) != 0;
}

static void DrawCountInput(TooieUnlockCategory category) {
    const TooieCategoryInfo* info = TooieUnlockCatalog_GetCategory(category);
    int32_t count = ReadCount(category);

    ModUI_BeginDisabled(!CanHide(category));
    ModUI_SetNextItemWidth(COUNT_INPUT_WIDTH);
    if (ModUI_InputInt(info->label, &count)) {
        WriteCount(category, count);
    }
    ModUI_EndDisabled();
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip(info->tooltip);
    }
}

static void DrawCounts(void) {
    ModUI_TextWrapped("How many of each the next seed hides (0: none):");
    for (int32_t category = TOOIE_CATEGORY_GLOWBOS; category < TOOIE_CATEGORY_COUNT; category++) {
        DrawCountInput(category);
    }
}

// Only the counted extras are choices of their own; the unlock menu above holds the rest.
void TooieRando_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    if (!sHasOptions) {
        return;
    }
    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = column;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "banjo_tooie_form.rando_counts";
    widget.onChange = DrawCounts;
    api->RegisterMenuWidget(&widget);
}
