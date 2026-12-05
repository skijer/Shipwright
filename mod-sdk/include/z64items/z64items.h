#ifndef UNBOUND_Z64ITEMS_H
#define UNBOUND_Z64ITEMS_H

#include "soh/ModApi/ModApi.h"

#include <string.h>

#define Z64ITEMS_MELEE_NONE 0
#define Z64ITEMS_MELEE_MASTER_SWORD 1
#define Z64ITEMS_MELEE_KOKIRI_SWORD 2
#define Z64ITEMS_MELEE_BIGGORON_SWORD 3
#define Z64ITEMS_MELEE_DEKU_STICK 4
#define Z64ITEMS_MELEE_HAMMER 5

static inline bool Z64Items_IsKeyIn(const char* key, const char* const* keys, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (strcmp(key, keys[i]) == 0) {
            return true;
        }
    }
    return false;
}

static inline SOHCustomItemDefinition Z64Items_Define(const char* key, const char* iconPath,
                                                      const char* itemNameTexturePath) {
    SOHCustomItemDefinition definition = { 0 };
    definition.structSize = sizeof(definition);
    definition.key = key;
    definition.iconPath = iconPath;
    definition.namePath = itemNameTexturePath;
    return definition;
}

static inline void Z64Items_SetTextbox(SOHCustomItemDefinition* definition, const char* getItemText) {
    definition->getItemText = getItemText;
}

static inline void Z64Items_SetPauseText(SOHCustomItemDefinition* definition, const char* pauseText) {
    definition->pauseText = pauseText;
}

static inline bool Z64Items_UpdateText(const SOHModApi* api, const char* key, SOHItemTextKind kind,
                                       const char* text) {
    return SOH_MOD_API_HAS(api, SetCustomItemText) && api->SetCustomItemText(key, kind, text);
}

static inline void Z64Items_SetHeldModel(SOHCustomItemDefinition* definition, const char* displayListPath,
                                         uint8_t modelGroup) {
    definition->heldModelPath = displayListPath;
    definition->modelGroup = modelGroup;
}

static inline void Z64Items_SetGetItemModel(SOHCustomItemDefinition* definition, const char* displayListPath) {
    definition->getItemModelPath = displayListPath;
}

static inline void Z64Items_SetFirstPersonModel(SOHCustomItemDefinition* definition, const char* displayListPath) {
    definition->firstPersonModelPath = displayListPath;
}

static inline void Z64Items_KeepHeld(const SOHModApi* api) {
    if (SOH_MOD_API_HAS(api, KeepCustomItemHeld)) {
        api->KeepCustomItemHeld();
    }
}

static inline void Z64Items_SetMeleeWeapon(SOHCustomItemDefinition* definition, uint8_t vanillaWeapon) {
    definition->meleeWeapon = vanillaWeapon;
}

static inline void Z64Items_SetAmmo(SOHCustomItemDefinition* definition, SOHCustomItemAmmoFunc getAmmo) {
    definition->getAmmo = getAmmo;
}

static inline void Z64Items_SetAction(SOHCustomItemDefinition* definition, SOHCustomItemInitFunc init,
                                      SOHCustomItemUpdateFunc upperAction) {
    definition->init = init;
    definition->update = upperAction;
}

static inline void Z64Items_SetCanUse(SOHCustomItemDefinition* definition, SOHCustomItemCanUseFunc canUse) {
    definition->canUse = canUse;
}

static inline void Z64Items_SetHeldCallbacks(SOHCustomItemDefinition* definition, SOHCustomItemPlayerFunc use,
                                             SOHCustomItemPlayerFunc putAway, SOHCustomItemPlayerFunc drawHeld) {
    definition->use = use;
    definition->putAway = putAway;
    definition->drawHeld = drawHeld;
}

static inline void Z64Items_SetButtons(SOHCustomItemDefinition* definition, uint32_t buttonFlags) {
    definition->flags |= SOH_CUSTOM_ITEM_EQUIPPABLE | buttonFlags;
}

static inline void Z64Items_SetAge(SOHCustomItemDefinition* definition, SOHCustomItemAge age) {
    definition->ageRequirement = (uint8_t)age;
}

// The game copies the keys when the item registers; until then the array must stay alive.
static inline void Z64Items_SetAllowedForms(SOHCustomItemDefinition* definition, const char* const* formKeys,
                                            uint32_t formKeyCount) {
    definition->allowedForms = formKeys;
    definition->allowedFormCount = formKeyCount;
}

static inline void Z64Items_SetEquipAge(SOHCustomEquipDefinition* definition, SOHCustomItemAge age) {
    definition->ageRequirement = (uint8_t)age;
}

static inline void Z64Items_SetEquipAllowedForms(SOHCustomEquipDefinition* definition, const char* const* formKeys,
                                                 uint32_t formKeyCount) {
    definition->allowedForms = formKeys;
    definition->allowedFormCount = formKeyCount;
}

static inline void Z64Items_SetReplaces(SOHCustomItemDefinition* definition, uint16_t vanillaItem) {
    definition->flags |= SOH_CUSTOM_ITEM_REPLACES_VANILLA;
    definition->replacesItem = vanillaItem;
}

static inline void Z64Items_SetVanillaMode(SOHCustomItemDefinition* definition, SOHVanillaItemMode mode,
                                           int32_t randoItem) {
    definition->vanillaMode = (uint8_t)mode;
    definition->randoItem = randoItem;
}

static inline void Z64Items_SetPlacement(SOHCustomItemDefinition* definition, uint8_t page, uint8_t slot,
                                         int32_t wheelPriority) {
    definition->preferredPage = page;
    definition->preferredSlot = slot;
    definition->priority = wheelPriority;
}

static inline void Z64Items_SetLogic(SOHCustomItemDefinition* definition, const SOHCustomItemRandomizer* logic) {
    definition->randomizer = logic;
}

static inline bool Z64Items_Register(const SOHModApi* api, const SOHCustomItemDefinition* definition) {
    return SOH_MOD_API_HAS(api, RegisterCustomItem) && api->RegisterCustomItem(definition);
}

// For an item several mods define alike (an enemy family's soul): whichever mod loads first registers it.
static inline bool Z64Items_RegisterShared(const SOHModApi* api, const SOHCustomItemDefinition* definition) {
    bool isRegistered = SOH_MOD_API_HAS(api, FindCustomItem) && api->FindCustomItem(definition->key) != NULL;

    return isRegistered || Z64Items_Register(api, definition);
}

// Saves own items, and seeds place them, by key: a renamed item keeps its old key registered and hidden. It stays a
// randomizer item that never joins a pool, so an older seed can still place it; ownership moves to the new key.
static inline bool Z64Items_RegisterLegacyKey(const SOHModApi* api, const SOHCustomItemDefinition* current,
                                              const char* legacyKey) {
    SOHCustomItemDefinition legacy = *current;
    SOHCustomItemRandomizer placeableOnly;
    legacy.key = legacyKey;
    legacy.presentationFlags |= SOH_ITEM_HIDE_FROM_KALEIDO | SOH_ITEM_HIDE_FROM_SAVE_EDITOR;
    if (current->randomizer != NULL) {
        placeableOnly = *current->randomizer;
        placeableOnly.poolCount = 0;
        placeableOnly.poolCountOption = NULL;
        placeableOnly.poolSources = NULL;
        placeableOnly.poolSourceCount = 0;
        legacy.randomizer = &placeableOnly;
    }
    return Z64Items_Register(api, &legacy);
}

static inline void Z64Items_MigrateLegacyKey(const SOHModApi* api, const char* legacyKey, const char* key) {
    if (legacyKey == NULL || !api->IsCustomItemOwned(legacyKey)) {
        return;
    }
    api->SetCustomItemOwned(key, true);
    api->SetCustomItemOwned(legacyKey, false);
}

// For an OnCustomItemOwnedChange hook: an old seed's item becomes the renamed one the moment it is received.
static inline void Z64Items_ForwardLegacyKey(const SOHModApi* api, const char* changedKey, bool owned,
                                             const char* legacyKey, const char* key) {
    if (owned && legacyKey != NULL && strcmp(changedKey, legacyKey) == 0) {
        Z64Items_MigrateLegacyKey(api, legacyKey, key);
    }
}

// acquisitionKey is what the seed stores; itemKey must already be registered.
static inline SOHCustomPickupVariant Z64Items_DefinePickup(const char* itemKey, const char* variantKey,
                                                         const char* acquisitionKey) {
    SOHCustomPickupVariant pickup = { 0 };
    pickup.structSize = sizeof(pickup);
    pickup.key = acquisitionKey;
    pickup.itemKey = itemKey;
    pickup.variantKey = variantKey;
    return pickup;
}

static inline bool Z64Items_RegisterPickup(const SOHModApi* api, const SOHCustomPickupVariant* pickup) {
    return SOH_MOD_API_HAS(api, RegisterPickupVariant) && api->RegisterPickupVariant(pickup);
}

static inline const char* Z64Items_Texture(const SOHModApi* api, const char* key, SOHItemIconSurface surface) {
    return SOH_MOD_API_HAS(api, ResolveCustomItemTexture) ? api->ResolveCustomItemTexture(key, surface) : NULL;
}

#endif
