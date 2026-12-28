#include "tooie_save_editor.h"

#include <assert.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_drops.h"
#include "tooie_drops_ammo.h"
#include "tooie_editor_icons.h"
#include "tooie_health.h"
#include "tooie_rom.h"
#include "tooie_transform.h"
#include "tooie_unlock_catalog.h"
#include "tooie_unlock_modes.h"

#define CELL_SIZE 54.0f
#define CELL_GAP 6.0f
#define CELL_ROUNDING 6.0f
#define CELL_ICON_MARGIN 5.0f
#define OWNED_EDGE 2.5f
#define MISSING_EDGE 1.0f
#define MISSING_ALPHA 0.25f
// Packed as ModUI takes them: alpha, blue, green, red. The pause page's brown cells and gold edge.
#define CELL_COLOR 0xE0121A22u
#define CELL_HOVER_COLOR 0xF0304560u
#define OWNED_EDGE_COLOR 0xFF30C8FFu
#define MISSING_EDGE_COLOR 0xFF50463Cu
#define COUNT_ICON_SIZE 32.0f
#define COUNT_INPUT_WIDTH 130.0f
// Banjo-Tooie's honeycomb, as its health meter draws it.
#define SPRITE_HEALTH 0xB4D
#define NOTE_SIZE 160
#define TOOLTIP_SIZE 320

typedef enum EntryKind {
    ENTRY_FORM,
    ENTRY_SHOE,
    ENTRY_MOVE,
} EntryKind;

typedef struct Entry {
    EntryKind kind;
    int32_t id;
} Entry;

typedef struct EntryGroup {
    const char* title;
    EntryKind kind;
    int32_t first;
    int32_t end;
} EntryGroup;

static const EntryGroup kGroups[] = {
    { "Characters", ENTRY_FORM, TOOIE_UNLOCK_FORM_PAIR, TOOIE_UNLOCK_FORM_STONY },
    { "Humba Wumba's transformations", ENTRY_FORM, TOOIE_UNLOCK_FORM_STONY, TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH },
    { "Mumbo's transformations", ENTRY_FORM, TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH, TOOIE_UNLOCK_FORM_COUNT },
    { "Shoes", ENTRY_SHOE, 0, TOOIE_UNLOCK_SHOE_COUNT },
    { "Moves", ENTRY_MOVE, 0, TOOIE_UNLOCK_MOVE_COUNT },
};

typedef struct CounterRow {
    const char* label;
    TooieUnlockCategory category;
    TooieUnlockCurrency currency;
} CounterRow;

static const CounterRow kCounterRows[TOOIE_UNLOCK_COUNTER_COUNT] = {
    [TOOIE_UNLOCK_COUNTER_GLOWBOS] = { "Glowbos", TOOIE_CATEGORY_GLOWBOS, TOOIE_UNLOCK_CURRENCY_GLOWBO },
    [TOOIE_UNLOCK_COUNTER_MUMBO_TOKENS] = { "Mumbo Tokens", TOOIE_CATEGORY_MUMBO_TOKENS,
                                            TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN },
    [TOOIE_UNLOCK_COUNTER_HONEYCOMBS] = { "Empty Honeycombs", TOOIE_CATEGORY_HONEYCOMBS },
    [TOOIE_UNLOCK_COUNTER_SWIM] = { "Banjo swim level", TOOIE_CATEGORY_SWIM },
};

typedef struct AmmoRow {
    const char* label;
    BtItem item;
} AmmoRow;

static const AmmoRow kAmmoRows[] = {
    { "Blue Eggs", BT_ITEM_BLUE_EGGS },
    { "Fire Eggs", BT_ITEM_FIRE_EGGS },
    { "Ice Eggs", BT_ITEM_ICE_EGGS },
    { "Grenade Eggs", BT_ITEM_GRENADE_EGGS },
    { "Clockwork Kazooie Eggs", BT_ITEM_CLOCKWORK_KAZOOIE_EGGS },
    { "Red Feathers", BT_ITEM_RED_FEATHERS },
    { "Gold Feathers", BT_ITEM_GOLD_FEATHERS },
};

bool TooieSaveEditor_IsFileLoaded(void) {
    return gPlayState != NULL && gSaveContext.gameMode == GAMEMODE_NORMAL;
}

static const TooieUnlockEntry* GetCatalogEntry(const Entry* entry) {
    switch (entry->kind) {
        case ENTRY_FORM:
            return TooieUnlockCatalog_GetForm(entry->id);
        case ENTRY_SHOE:
            return TooieUnlockCatalog_GetShoe(entry->id);
        case ENTRY_MOVE:
        default:
            return TooieUnlockCatalog_GetMove(entry->id);
    }
}

static TooieUnlockRule GetRule(const Entry* entry) {
    switch (entry->kind) {
        case ENTRY_FORM:
            return TooieUnlocks_GetFormRule(entry->id);
        case ENTRY_SHOE:
            return TooieUnlocks_GetShoeRule(entry->id);
        case ENTRY_MOVE:
        default:
            return TooieUnlocks_GetMoveRule(entry->id);
    }
}

static bool IsUnlocked(const Entry* entry) {
    switch (entry->kind) {
        case ENTRY_FORM:
            return TooieUnlocks_IsFormUnlocked(entry->id);
        case ENTRY_SHOE:
            return TooieUnlocks_IsShoeUnlocked(entry->id);
        case ENTRY_MOVE:
        default:
            return TooieUnlocks_IsMoveUnlocked(entry->id);
    }
}

static void SetUnlocked(const Entry* entry, bool isUnlocked) {
    switch (entry->kind) {
        case ENTRY_FORM:
            TooieUnlocks_SetForm(entry->id, isUnlocked);
            return;
        case ENTRY_SHOE:
            TooieUnlocks_SetShoe(entry->id, isUnlocked);
            return;
        case ENTRY_MOVE:
            TooieUnlocks_SetMove(entry->id, isUnlocked);
            return;
        default:
            assert(!"unknown entry kind");
            return;
    }
}

// Golden Goliath is Mumbo's spell: he has no unlock of his own to change.
static bool IsMumbosSpell(const Entry* entry) {
    return entry->kind == ENTRY_FORM && entry->id == TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH;
}

static bool IsEditable(const Entry* entry) {
    return entry->kind != ENTRY_FORM || TooieUnlocks_CanSetForm(entry->id);
}

static const char* GetPriceUnit(TooieUnlockCurrency currency, int32_t price) {
    const bool isOne = price == 1;

    switch (currency) {
        case TOOIE_UNLOCK_CURRENCY_GLOWBO:
            return isOne ? "Glowbo" : "Glowbos";
        case TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN:
            return isOne ? "Mumbo Token" : "Mumbo Tokens";
        case TOOIE_UNLOCK_CURRENCY_SKULLTULA:
            return isOne ? "Gold Skulltula token" : "Gold Skulltula tokens";
        default:
            return isOne ? "token of any kind" : "tokens of any kind";
    }
}

static void DescribePurchase(TooieUnlockForm form, bool isBought, char* out) {
    const int32_t price = TooieUnlocks_GetFormPrice(form);
    const char* unit = GetPriceUnit(TooieUnlocks_GetFormCurrency(form), price);

    snprintf(out, NOTE_SIZE, "%s: %d %s", isBought ? "Bought" : "For sale", price, unit);
}

static void DescribeStory(const char* storyItem, char* out) {
    if (storyItem == NULL) {
        snprintf(out, NOTE_SIZE, "Story mode always gives it");
        return;
    }
    snprintf(out, NOTE_SIZE, "Story mode gives it with the %s", storyItem);
}

// What decides the entry when the editor does not.
static void DescribeEntry(const Entry* entry, bool isUnlocked, char* out) {
    if (IsMumbosSpell(entry)) {
        snprintf(out, NOTE_SIZE, "Mumbo's spell: always goes with Mumbo");
        return;
    }
    switch (GetRule(entry)) {
        case TOOIE_UNLOCK_RULE_ALWAYS:
            snprintf(out, NOTE_SIZE, IsEditable(entry) ? "Free mode gives it" : "Always there");
            return;
        case TOOIE_UNLOCK_RULE_ITEM:
            snprintf(out, NOTE_SIZE, isUnlocked ? "Found" : "Hidden in the seed");
            return;
        case TOOIE_UNLOCK_RULE_PURCHASE:
            DescribePurchase(entry->id, isUnlocked, out);
            return;
        case TOOIE_UNLOCK_RULE_STORY:
            DescribeStory(GetCatalogEntry(entry)->storyItem, out);
            return;
        default:
            assert(!"unknown unlock rule");
            out[0] = '\0';
            return;
    }
}

static bool IsMissingBkRom(const Entry* entry) {
    if (entry->kind != ENTRY_FORM) {
        return false;
    }

    const int32_t choice = TooieTransform_FindChoice(entry->id);

    return choice >= 0 && !TooieTransform_IsBkFormReady(choice);
}

static const uint8_t* FindEntryIcon(const Entry* entry) {
    switch (entry->kind) {
        case ENTRY_FORM:
            return TooieEditorIcons_FindForm(entry->id);
        case ENTRY_SHOE:
            return TooieEditorIcons_FindShoe(entry->id);
        case ENTRY_MOVE:
        default:
            return TooieEditorIcons_FindMove(entry->id);
    }
}

static void ShowTooltip(const Entry* entry, bool isUnlocked) {
    const char* click = isUnlocked ? "\nClick to take it away" : "\nClick to own it";
    char note[NOTE_SIZE];
    char tooltip[TOOLTIP_SIZE];

    DescribeEntry(entry, isUnlocked, note);
    snprintf(tooltip, sizeof(tooltip), "%s\n%s%s%s", GetCatalogEntry(entry)->name, note,
             IsMissingBkRom(entry) ? "\nNeeds your Banjo-Kazooie ROM to play" : "", IsEditable(entry) ? click : "");
    ModUI_SetTooltip(tooltip);
}

static void DrawCell(const Entry* entry) {
    const bool isUnlocked = IsUnlocked(entry);
    float left;
    float top;

    ModUI_GetCursorScreenPosition(&left, &top);

    const bool isClicked = ModUI_InvisibleButton(GetCatalogEntry(entry)->name, CELL_SIZE, CELL_SIZE, 0);
    const bool isHovered = ModUI_IsItemHovered();
    const TooieEditorSpot spot = { left + CELL_ICON_MARGIN, top + CELL_ICON_MARGIN, CELL_SIZE - 2.0f * CELL_ICON_MARGIN,
                                   isUnlocked ? 1.0f : MISSING_ALPHA };

    if (ModUI_IsItemVisible()) {
        ModUI_DrawRectFilled(left, top, left + CELL_SIZE, top + CELL_SIZE,
                             isHovered && IsEditable(entry) ? CELL_HOVER_COLOR : CELL_COLOR, CELL_ROUNDING);
        TooieEditorIcons_Draw(FindEntryIcon(entry), &spot);
        ModUI_DrawRect(left, top, left + CELL_SIZE, top + CELL_SIZE, isUnlocked ? OWNED_EDGE_COLOR : MISSING_EDGE_COLOR,
                       CELL_ROUNDING, isUnlocked ? OWNED_EDGE : MISSING_EDGE);
    }
    if (isHovered) {
        ShowTooltip(entry, isUnlocked);
    }
    if (isClicked && IsEditable(entry)) {
        SetUnlocked(entry, !isUnlocked);
    }
}

static int32_t CountColumns(void) {
    float width;
    float height;

    ModUI_GetContentRegionAvailable(&width, &height);
    return MAX((int32_t)((width + CELL_GAP) / (CELL_SIZE + CELL_GAP)), 1);
}

static void DrawGroup(const EntryGroup* group) {
    const int32_t columns = CountColumns();

    ModUI_Text(group->title);
    ModUI_PushID(group->title);
    for (int32_t id = group->first; id < group->end; id++) {
        const Entry entry = { group->kind, id };

        if ((id - group->first) % columns != 0) {
            ModUI_SameLine(0.0f, CELL_GAP);
        }
        DrawCell(&entry);
    }
    ModUI_PopID();
}

static void DrawSwitchNote(TooieUnlockCategory category) {
    const char* requiredCvar = TooieUnlockCatalog_GetCategory(category)->requiredCvar;

    if (requiredCvar == NULL || CVarGetInteger(requiredCvar, 0) != 0) {
        return;
    }
    ModUI_TextWrapped(category == TOOIE_CATEGORY_SWIM
                          ? "Does nothing until Separate Banjo Swim is on: Banjo always dives"
                          : "Does nothing until Separate Banjo Health is on: Banjo shares Link's hearts");
}

static void DrawSpendingNote(TooieUnlockCurrency currency) {
    char note[NOTE_SIZE];

    if (currency == TOOIE_UNLOCK_CURRENCY_NONE) {
        return;
    }
    if (TooieUnlocks_IsCurrencyUsed(currency)) {
        snprintf(note, sizeof(note), "%d left to spend", TooieUnlocks_GetCurrencyLeft(currency));
        ModUI_TextWrapped(note);
        return;
    }
    ModUI_TextWrapped(TooieUnlocks_IsCurrencyUsed(TOOIE_UNLOCK_CURRENCY_MERGED)
                          ? "Part of the merged wallet"
                          : "Nothing in this file is paid with them");
}

// A count the player types or steps: true when it changed, `value` then holds it.
static bool DrawCount(const char* label, int32_t spriteId, int32_t* value) {
    TooieEditorSpot spot = { .size = COUNT_ICON_SIZE, .alpha = 1.0f };

    ModUI_GetCursorScreenPosition(&spot.left, &spot.top);
    ModUI_Dummy(COUNT_ICON_SIZE, COUNT_ICON_SIZE);
    if (ModUI_IsItemVisible()) {
        TooieEditorIcons_Draw(TooieEditorIcons_FindSprite(spriteId), &spot);
    }
    ModUI_SameLine(0.0f, -1.0f);
    ModUI_SetNextItemWidth(COUNT_INPUT_WIDTH);
    return ModUI_InputInt(label, value);
}

static void DrawHealth(void) {
    int32_t honeycombs;
    int32_t maxHoneycombs;
    char label[NOTE_SIZE];

    TooieHealth_ReadSaved(&honeycombs, &maxHoneycombs);
    snprintf(label, sizeof(label), "Health, of %d###health", maxHoneycombs);
    if (DrawCount(label, SPRITE_HEALTH, &honeycombs)) {
        TooieHealth_SetSaved(honeycombs);
    }
}

static void DrawAmmo(void) {
    const bool isLimited = TooieDrops_IsAmmoLimited();
    char label[NOTE_SIZE];

    if (!isLimited) {
        ModUI_TextWrapped("Eggs and feathers never run out while Banjo-Tooie Drops is off.");
    }
    ModUI_BeginDisabled(!isLimited);
    for (size_t index = 0; index < ARRAY_COUNT(kAmmoRows); index++) {
        const AmmoRow* row = &kAmmoRows[index];
        const int32_t capacity = TooieDropsAmmo_GetCapacity(row->item);
        int32_t count = bt_get_item_count(row->item);

        snprintf(label, sizeof(label), "%s, of %d", row->label, capacity);
        if (DrawCount(label, TooieDropsAmmo_GetSprite(row->item), &count)) {
            bt_set_item_count(row->item, CLAMP(count, 0, capacity));
        }
    }
    ModUI_EndDisabled();
}

static void DrawCounter(TooieUnlockCounter counter) {
    const CounterRow* row = &kCounterRows[counter];
    int32_t value = TooieUnlocks_GetCounter(counter);

    if (DrawCount(row->label, TooieUnlockCatalog_GetCounted(row->category)->spriteId, &value)) {
        TooieUnlocks_SetCounter(counter, value);
    }
    DrawSwitchNote(row->category);
    DrawSpendingNote(row->currency);
}

static void DrawSkulltulaWallet(void) {
    const bool isMerged = TooieUnlocks_IsCurrencyUsed(TOOIE_UNLOCK_CURRENCY_MERGED);
    const TooieUnlockCurrency wallet = isMerged ? TOOIE_UNLOCK_CURRENCY_MERGED : TOOIE_UNLOCK_CURRENCY_SKULLTULA;
    char line[NOTE_SIZE];

    if (!TooieUnlocks_IsCurrencyUsed(wallet)) {
        return;
    }
    snprintf(line, sizeof(line), "%s left to spend: %d. Gold Skulltula tokens found: %d, the game's own count.",
             isMerged ? "Tokens of any kind" : "Gold Skulltula tokens", TooieUnlocks_GetCurrencyLeft(wallet),
             gSaveContext.inventory.gsTokens);
    ModUI_TextWrapped(line);
}

static void DrawCounters(void) {
    ModUI_Text("Counts");
    DrawHealth();
    for (int32_t counter = 0; counter < TOOIE_UNLOCK_COUNTER_COUNT; counter++) {
        DrawCounter(counter);
    }
    DrawSkulltulaWallet();
    DrawAmmo();
}

static void SetGroup(const EntryGroup* group, bool isUnlocked) {
    for (int32_t id = group->first; id < group->end; id++) {
        const Entry entry = { group->kind, id };

        if (IsEditable(&entry)) {
            SetUnlocked(&entry, isUnlocked);
        }
    }
}

static void SetEverything(bool isUnlocked) {
    for (size_t index = 0; index < ARRAY_COUNT(kGroups); index++) {
        SetGroup(&kGroups[index], isUnlocked);
    }
    for (int32_t counter = 0; counter < TOOIE_UNLOCK_COUNTER_COUNT; counter++) {
        const int32_t all = TooieUnlockCatalog_GetCategory(kCounterRows[counter].category)->copies;

        TooieUnlocks_SetCounter(counter, isUnlocked ? all : 0);
    }
}

static void DrawBulkButtons(void) {
    if (ModUI_Button("Give all", 0.0f, 0.0f)) {
        SetEverything(true);
    }
    ModUI_SameLine(0.0f, -1.0f);
    if (ModUI_Button("Clear all", 0.0f, 0.0f)) {
        SetEverything(false);
    }
    if (!TooieUnlocks_HasOverrides()) {
        return;
    }
    ModUI_SameLine(0.0f, -1.0f);
    if (ModUI_Button("Back to the mode's own", 0.0f, 0.0f)) {
        TooieUnlocks_ClearOverrides();
    }
}

static void DrawSaveEditor(void) {
    ModUI_SeparatorText("Banjo Save Editor");
    if (!TooieSaveEditor_IsFileLoaded()) {
        ModUI_TextWrapped("No file is loaded: load one to edit what Banjo has in it.");
        return;
    }
    TooieRom_LoadOnce();
    ModUI_TextWrapped("Click a picture to own it or take it away: gold edges are owned. Changes apply at once and "
                      "stay when the game saves.");
    DrawBulkButtons();
    for (size_t index = 0; index < ARRAY_COUNT(kGroups); index++) {
        DrawGroup(&kGroups[index]);
    }
    DrawCounters();
}

void TooieSaveEditor_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = column;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "banjo_tooie_form.save_editor";
    widget.onChange = DrawSaveEditor;
    api->RegisterMenuWidget(&widget);
}
