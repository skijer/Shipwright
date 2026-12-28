#include "tooie_item.h"

#include <string.h>

#include "z64itemdraw.h"
#include "z64items.h"

#include "tooie_fx.h"
#include "tooie_item_icons.h"
#include "tooie_jiggy_morph.h"
#include "tooie_rom.h"
#include "tooie_unlock_catalog.h"

// The retired banjo_mask mod's mask: saves and seeds that hold it get this item instead.
#define LEGACY_MASK_KEY "banjo_mask.mask"
#define ITEM_PAGE 1
#define ITEM_SLOT 19
#define SHUFFLE_OPTION_KEY TOOIE_RANDO_OPTION_PREFIX "banjo_kazooie"
#define SHUFFLE_OPTION_CVAR "gRandoSettings.Mods." SHUFFLE_OPTION_KEY
#define SHUFFLE_OPTION_LABEL "Shuffle Banjo&Kazooie"
#define SHUFFLE_OPTION_TOOLTIP \
    "Places the Banjo&Kazooie item somewhere in the seed. Off: Banjo-Tooie Mode hands it over."
#define JIGGY_SCALE 0.35f

typedef struct ItemButton {
    uint16_t button;
    uint8_t itemButton;
} ItemButton;

static const ItemButton kItemButtons[] = {
    { BTN_CLEFT, 1 }, { BTN_CDOWN, 2 }, { BTN_CRIGHT, 3 }, { BTN_DUP, 4 },
    { BTN_DDOWN, 5 }, { BTN_DLEFT, 6 }, { BTN_DRIGHT, 7 },
};

static const char* const kOffOn[] = { "Off", "On" };

static const ALIGN_ASSET(2) char sNameTex[] = "__OTR__textures/banjo_tooie_form/gTooieBanjoKazooieNameTex";

static const SOHCustomItemRandomizer sLogic = {
    .structSize = sizeof(SOHCustomItemRandomizer),
    .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
    .poolCount = 1,
    .logicKey = TOOIE_ITEM_KEY,
    .hintKey = TOOIE_ITEM_KEY,
    .progressionGroup = "",
    .poolModeOption = SHUFFLE_OPTION_KEY,
    .poolModeValue = 1,
};

static const SOHModApi* sApi;
static bool sHasLegacyKey;
static bool sHasShuffleOption;

static bool IsItemKey(const char* key) {
    return strcmp(key, TOOIE_ITEM_KEY) == 0 || (sHasLegacyKey && strcmp(key, LEGACY_MASK_KEY) == 0);
}

static void DrawJiggy(PlayState* play, GetItemEntry* entry) {
    if (bt_is_rom_loaded()) {
        TooieFx_DrawGetItemModel(play, TOOIE_JIGGY_MODEL, JIGGY_SCALE);
        return;
    }
    Z64Items_DrawIconBillboard(play, TooieItemIcons_GetPath(TOOIE_JIGGY_SPRITE));
}

static bool CanWearItem(Player* player, PlayState* play) {
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !(player->stateFlags1 & PLAYER_STATE1_IN_WATER) &&
           TooieRom_LoadOnce();
}

static void WearItem(PlayState* play, Player* player) {
    TooieJiggyMorph_Toggle();
}

// The new item takes the old mask's buttons before the mask goes, or unowning it would empty them.
static void ReplaceLegacyMask(void) {
    sApi->SetCustomItemOwned(TOOIE_ITEM_KEY, true);
    for (size_t index = 0; index < ARRAY_COUNT(kItemButtons); index++) {
        const char* key = sApi->GetEquippedCustomItem(kItemButtons[index].itemButton);

        if (key != NULL && strcmp(key, LEGACY_MASK_KEY) == 0) {
            sApi->EquipCustomItem(kItemButtons[index].itemButton, TOOIE_ITEM_KEY);
        }
    }
    sApi->SetCustomItemOwned(LEGACY_MASK_KEY, false);
}

static void MigrateOnLoad(int32_t fileNum) {
    if (sHasLegacyKey && sApi->IsCustomItemOwned(LEGACY_MASK_KEY)) {
        ReplaceLegacyMask();
    }
    if (sApi->IsCustomItemOwned(TOOIE_ITEM_KEY)) {
        TooieRom_LoadOnce();
    }
}

// An older seed still places the mask; receiving it hands over this item instead.
static void FollowOwnership(const char* key, bool owned) {
    if (!owned) {
        return;
    }
    if (sHasLegacyKey && strcmp(key, LEGACY_MASK_KEY) == 0) {
        ReplaceLegacyMask();
        return;
    }
    if (strcmp(key, TOOIE_ITEM_KEY) == 0) {
        TooieRom_LoadOnce();
    }
}

static void RegisterShuffleOption(void) {
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    if (!SOH_MOD_API_HAS(sApi, RegisterRandoOption)) {
        return;
    }
    option.key = SHUFFLE_OPTION_KEY;
    option.label = SHUFFLE_OPTION_LABEL;
    option.tooltip = SHUFFLE_OPTION_TOOLTIP;
    option.values = kOffOn;
    option.valueCount = ARRAY_COUNT(kOffOn);
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    sApi->RegisterRandoOption(&option);
    sHasShuffleOption = true;
}

static SOHCustomItemDefinition DefineItem(void) {
    SOHCustomItemDefinition item =
        Z64Items_Define(TOOIE_ITEM_KEY, TooieItemIcons_GetPath(TOOIE_JIGGY_SPRITE), sNameTex);

    item.displayName = "Banjo&Kazooie";
    Z64Items_SetButtons(&item, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    item.flags |= SOH_CUSTOM_ITEM_INSTANT | SOH_CUSTOM_ITEM_WEARABLE;
    Z64Items_SetPlacement(&item, ITEM_PAGE, ITEM_SLOT, 0);
    // The textbox turns every '&' into a line break, so the text spells the name out.
    Z64Items_SetTextbox(&item, "You got %rBanjo and Kazooie%w!&A Jiggy from Spiral Mountain.^"
                               "Wear it with %y\xA1%w to become Banjo,&with Kazooie in his backpack.");
    Z64Items_SetPauseText(&item, "%rBanjo and Kazooie&%wPress %y\xA1%w to become Banjo and Kazooie.&"
                                 "Press it again to be yourself.");
    item.getItemEntry.drawFunc = DrawJiggy;
    Z64Items_SetCanUse(&item, CanWearItem);
    Z64Items_SetAction(&item, WearItem, NULL);
    Z64Items_SetLogic(&item, &sLogic);
    return item;
}

void TooieItem_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, ToggleForm) || !SOH_MOD_API_HAS(api, FindCustomItem)) {
        return;
    }

    const SOHCustomItemDefinition item = DefineItem();

    RegisterShuffleOption();
    if (!Z64Items_Register(api, &item)) {
        api->Log(TOOIE_ITEM_KEY);
        return;
    }
    // The retired banjo_mask, when still installed, keeps its own mask.
    sHasLegacyKey =
        api->FindCustomItem(LEGACY_MASK_KEY) == NULL && Z64Items_RegisterLegacyKey(api, &item, LEGACY_MASK_KEY);
    SOH_REGISTER_HOOK(api, OnLoadGame, MigrateOnLoad);
    SOH_REGISTER_HOOK(api, OnCustomItemOwnedChange, FollowOwnership);
}

void TooieItem_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    if (!sHasShuffleOption) {
        return;
    }
    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = column;
    widget.type = SOH_MOD_MENU_CHECKBOX;
    widget.label = SHUFFLE_OPTION_LABEL;
    widget.cvar = SHUFFLE_OPTION_CVAR;
    widget.tooltip = SHUFFLE_OPTION_TOOLTIP;
    api->RegisterMenuWidget(&widget);
}

void TooieItem_Grant(void) {
    if (SOH_MOD_API_HAS(sApi, SetCustomItemOwned)) {
        sApi->SetCustomItemOwned(TOOIE_ITEM_KEY, true);
    }
}

void TooieItem_TakeOffWithButton(Input* input) {
    for (size_t index = 0; index < ARRAY_COUNT(kItemButtons); index++) {
        const ItemButton* entry = &kItemButtons[index];

        if (!(input->press.button & entry->button)) {
            continue;
        }

        const char* key = sApi->GetEquippedCustomItem(entry->itemButton);

        if (key == NULL || !IsItemKey(key)) {
            continue;
        }
        input->press.button &= ~entry->button;
        input->cur.button &= ~entry->button;
        TooieJiggyMorph_Toggle();
        return;
    }
}
