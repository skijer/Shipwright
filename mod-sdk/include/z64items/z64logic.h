#ifndef UNBOUND_Z64LOGIC_H
#define UNBOUND_Z64LOGIC_H

#include "soh/ModApi/ModApi.h"

typedef struct {
    const char* key;
    int32_t requiredItem;
    bool needsMagic;
} Z64LogicSource;

static const SOHModApi* sZ64LogicApi;

static inline bool Z64Logic_Init(const SOHModApi* api) {
    if (!SOH_MOD_API_HAS(api, GrantLogic) || !SOH_MOD_API_HAS(api, GrantLogicCapability) ||
        !SOH_MOD_API_HAS(api, GetRandoItem) || !SOH_MOD_API_HAS(api, LogicCanUseItem) ||
        !SOH_MOD_API_HAS(api, LogicHasItem) || !SOH_MOD_API_HAS(api, LogicHasCapability)) {
        return false;
    }
    sZ64LogicApi = api;
    return true;
}

// An item outside the pool has no rando entry; the simulation starts from the save, so its ownership stands.
static inline bool Z64Logic_HasKey(const char* key) {
    const int32_t item = sZ64LogicApi->GetRandoItem(key);
    if (item > 0) {
        return sZ64LogicApi->LogicCanUseItem(item);
    }
    return sZ64LogicApi->IsCustomItemOwned(key);
}

static inline bool Z64Logic_DoesSourceHold(void* userData) {
    const Z64LogicSource* source = (const Z64LogicSource*)userData;
    if (!Z64Logic_HasKey(source->key)) {
        return false;
    }
    if (source->requiredItem != 0 && !sZ64LogicApi->LogicHasItem(source->requiredItem)) {
        return false;
    }
    return !source->needsMagic || sZ64LogicApi->LogicHasItem(RG_MAGIC_SINGLE);
}

// Assumes Z64Logic_Init succeeded and the source outlives the mod; capabilities ends with NULL.
static inline void Z64Logic_GrantCapabilities(const Z64LogicSource* source, const char* const* capabilities) {
    for (uint32_t i = 0; capabilities[i] != NULL; i++) {
        sZ64LogicApi->GrantLogicCapability(source->key, capabilities[i], Z64Logic_DoesSourceHold, (void*)source);
    }
}

static inline SOHLogicSelector Z64Logic_SelectAny(void) {
    SOHLogicSelector selector = { 0 };
    selector.structSize = sizeof(selector);
    selector.checkType = SOH_LOGIC_ANY;
    selector.region = SOH_LOGIC_ANY;
    selector.scene = SOH_LOGIC_ANY;
    selector.entranceTo = SOH_LOGIC_ANY;
    selector.logicEvent = SOH_LOGIC_ANY;
    return selector;
}

static inline void Z64Logic_GrantScoped(const Z64LogicSource* source, const SOHLogicGrant* scope) {
    SOHLogicGrant grant = *scope;
    grant.structSize = sizeof(grant);
    grant.owner = source->key;
    grant.condition = Z64Logic_DoesSourceHold;
    grant.userData = (void*)source;
    sZ64LogicApi->GrantLogic(&grant);
}

static inline void Z64Logic_GrantTorchLighting(const Z64LogicSource* source) {
    SOHLogicSelector torches = Z64Logic_SelectAny();
    torches.capability = "HasFireSourceWithTorch";
    SOHLogicGrant scope = { 0 };
    scope.kind = SOH_LOGIC_GRANT_ITEM;
    scope.value = RG_STICKS;
    scope.include = &torches;
    scope.includeCount = 1;
    Z64Logic_GrantScoped(source, &scope);
}

// OoT's boulders and rocks already ask for BlastOrSmash, so the grant needs no narrower scope.
static inline void Z64Logic_GrantBoulderSmashing(const Z64LogicSource* source) {
    const char* const capabilities[] = { "BlastOrSmash", NULL };
    Z64Logic_GrantCapabilities(source, capabilities);
}

#endif
