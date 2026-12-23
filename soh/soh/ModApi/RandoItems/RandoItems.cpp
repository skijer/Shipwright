#include "soh/ModApi/RandoItems/RandoItems.h"
#include "soh/ModApi/ProgressiveItems/ProgressiveItems.h"

#include <algorithm>
#include "soh/Enhancements/randomizer/rng.h"
#include <string>
#include <unordered_map>
#include <vector>

#include <spdlog/spdlog.h>

#include "soh/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "soh/ModApi/RandoOptions/RandoOptions.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/3drando/item_pool.hpp"

extern "C" {
#include "functions.h"
#include "variables.h"
}

namespace {

constexpr int32_t ModRandoGetBase = RG_MAX + 1;

struct ModItem {
    std::string key;
    int32_t randoGet;
    uint16_t flag;
    bool isHostItem;
};

std::vector<ModItem> sItems;
std::unordered_map<std::string, size_t> sKeysToIndex;

const ModItem* Find(int32_t randoGet) {
    if (randoGet < ModRandoGetBase) {
        return nullptr;
    }
    size_t index = static_cast<size_t>(randoGet - ModRandoGetBase);
    return index < sItems.size() ? &sItems[index] : nullptr;
}

const SOHCustomItemRandomizer* GetRandomizerBlock(const ModItem& item) {
    const SOHCustomItemDefinition* definition = CustomItemRegistry_Find(item.key.c_str());
    return definition != nullptr ? definition->randomizer : nullptr;
}

Rando::Item BuildItem(const ModItem& item, const SOHCustomItemDefinition& definition) {
    const SOHCustomItemRandomizer& block = *definition.randomizer;
    bool advancement = (block.flags & SOH_CUSTOM_ITEM_RANDO_ADVANCEMENT) != 0;
    GetItemCategory category = advancement ? ITEM_CATEGORY_MAJOR : ITEM_CATEGORY_LESSER;

    Rando::Item built(static_cast<RandomizerGet>(item.randoGet), Text{ item.key, item.key, item.key },
                      static_cast<ItemType>(block.type), GI_NONE, advancement, LOGIC_NONE, RHT_NONE, ITEM_CUSTOM,
                      OBJECT_INVALID, GID_MAXIMUM, TEXT_RANDOMIZER_CUSTOM_ITEM, 0x80, CHEST_ANIM_LONG, category,
                      MOD_RANDOMIZER, {}, "%g", block.price);
    *built.GetGIEntry() = definition.getItemEntry;
    return built;
}

void BuildRow(const ModItem& item) {
    if (item.isHostItem) {
        return;
    }
    const SOHCustomItemDefinition* definition = CustomItemRegistry_Find(item.key.c_str());
    if (definition == nullptr || definition->randomizer == nullptr) {
        SPDLOG_ERROR("Randomizer item {} lost its definition", item.key);
        return;
    }
    std::vector<Rando::Item>& itemTable = Rando::StaticData::GetItemTable();
    if (itemTable.size() <= static_cast<size_t>(item.randoGet)) {
        itemTable.resize(static_cast<size_t>(item.randoGet) + 1);
    }
    itemTable[item.randoGet] = BuildItem(item, *definition);
    Rando::StaticData::itemNameToEnum[item.key] = static_cast<RandomizerGet>(item.randoGet);
}

struct PoolCopies {
    uint32_t plentiful;
    uint32_t balanced;
    uint32_t scarce;
};

bool HasPlentifulCopy(const SOHCustomItemRandomizer& block) {
    auto ctx = Rando::Context::GetInstance();
    if ((block.flags & SOH_CUSTOM_ITEM_RANDO_DUNGEON_REWARD) != 0) {
        return ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_ANYWHERE);
    }
    if ((block.flags & SOH_CUSTOM_ITEM_RANDO_SONG) != 0) {
        return ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_ANYWHERE);
    }
    return (block.flags & SOH_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY) == 0;
}

PoolCopies CountPoolCopies(const SOHCustomItemRandomizer& block, uint32_t count) {
    const bool dropsWhenScarce = (block.flags & SOH_CUSTOM_ITEM_RANDO_SCARCE_DROP) != 0;
    return { count + (HasPlentifulCopy(block) ? 1u : 0u), count, count - (dropsWhenScarce ? 1u : 0u) };
}

bool IsNativeTwinPooled(const SOHCustomItemRandomizer& block) {
    return block.nativeTwin != 0 &&
           std::find(itemPool.begin(), itemPool.end(), static_cast<RandomizerGet>(block.nativeTwin)) != itemPool.end();
}

void AddModItemToPool(const ModItem& item, const SOHCustomItemRandomizer& block, uint32_t count) {
    const PoolCopies copies = CountPoolCopies(block, count);
    if (block.poolSourceCount == 0) {
        AddItemToPool(static_cast<RandomizerGet>(item.randoGet), copies.plentiful, copies.balanced, copies.scarce,
                      copies.scarce, false);
        return;
    }
    const std::vector<int32_t> sources(block.poolSources, block.poolSources + block.poolSourceCount);
    for (uint32_t i = 0; i < copies.plentiful; ++i) {
        const auto source = static_cast<RandomizerGet>(RandomElement(sources));
        AddItemToPool(source, 1, i < copies.balanced, i < copies.scarce, i < copies.scarce, false);
    }
}

bool IsItemTableBuilt() {
    return Rando::StaticData::GetItemTable().size() >= RG_MAX;
}

} // namespace

static int32_t RegisterItem(const char* key, bool isHostItem) {
    if (key == nullptr || key[0] == '\0') {
        SPDLOG_ERROR("Rejected a randomizer item with no key");
        return 0;
    }
    std::string name = key;
    auto found = sKeysToIndex.find(name);
    if (found != sKeysToIndex.end()) {
        return sItems[found->second].randoGet;
    }

    uint16_t flag = RandoInfCustom_Register(key);
    if (flag == 0) {
        return 0;
    }
    int32_t randoGet = ModRandoGetBase + static_cast<int32_t>(sItems.size());
    sKeysToIndex[name] = sItems.size();
    sItems.push_back({ name, randoGet, flag, isHostItem });
    if (IsItemTableBuilt()) {
        BuildRow(sItems.back());
    }
    return randoGet;
}

int32_t RandoItems_Register(const char* key) {
    return RegisterItem(key, false);
}

int32_t RandoItems_RegisterHostItem(const char* key) {
    return RegisterItem(key, true);
}

void RandoItems_RebuildRow(const char* key) {
    const auto found = key != nullptr ? sKeysToIndex.find(key) : sKeysToIndex.end();
    if (found != sKeysToIndex.end() && IsItemTableBuilt()) {
        BuildRow(sItems[found->second]);
    }
}

int32_t RandoItems_GetRandoGet(const char* key) {
    if (key == nullptr) {
        return 0;
    }
    auto found = sKeysToIndex.find(key);
    return found != sKeysToIndex.end() ? sItems[found->second].randoGet : 0;
}

const char* RandoItems_GetKey(int32_t randoGet) {
    const ModItem* item = Find(randoGet);
    return item != nullptr ? item->key.c_str() : nullptr;
}

bool RandoItems_IsModItem(int32_t randoGet) {
    return Find(randoGet) != nullptr;
}

uint32_t RandoItems_GetCount(void) {
    return static_cast<uint32_t>(sItems.size());
}

int32_t RandoItems_GetAt(uint32_t index) {
    return index < sItems.size() ? sItems[index].randoGet : 0;
}

bool RandoItems_IsOwned(int32_t randoGet, SOHRandoInfBank bank) {
    const ModItem* item = Find(randoGet);
    if (item == nullptr) {
        return false;
    }
    if (bank == SOH_RANDO_INF_SAVE) {
        return CustomItemRegistry_IsOwned(item->key.c_str());
    }
    if (RandoInfCustom_Get(bank, item->flag)) {
        return true;
    }
    return std::any_of(sItems.begin(), sItems.end(), [&](const ModItem& candidate) {
        const SOHCustomPickupVariant* pickup = CustomItemRegistry_GetPickupVariant(candidate.key.c_str());
        return pickup != nullptr && item->key == pickup->itemKey && RandoInfCustom_Get(bank, candidate.flag);
    });
}

void RandoItems_SetOwned(int32_t randoGet, SOHRandoInfBank bank, bool state) {
    const ModItem* item = Find(randoGet);
    if (item == nullptr) {
        return;
    }
    if (bank == SOH_RANDO_INF_SAVE) {
        CustomItemRegistry_SetOwned(item->key.c_str(), state);
        return;
    }
    RandoInfCustom_Set(bank, item->flag, state);
}

void RandoItems_BuildItemTable() {
    for (const ModItem& item : sItems) {
        BuildRow(item);
    }
}

static uint32_t GetSeedPoolCount(const SOHCustomItemRandomizer& block) {
    if (block.poolModeOption != nullptr) {
        const bool isModeMatched = RandoOptions_GetForSeed(block.poolModeOption) == block.poolModeValue;
        if (isModeMatched == block.poolModeInvert) {
            return 0;
        }
    }
    return block.poolCount + (block.poolCountOption != nullptr ? RandoOptions_GetForSeed(block.poolCountOption) : 0);
}

bool RandoItems_IsPooled(const char* key) {
    const SOHCustomItemDefinition* definition = CustomItemRegistry_Find(key);
    return definition != nullptr && definition->randomizer != nullptr && GetSeedPoolCount(*definition->randomizer) > 0;
}

void RandoItems_AddToPool() {
    ProgressiveItems_ConfigurePool();
    for (const ModItem& item : sItems) {
        const SOHCustomItemRandomizer* block = GetRandomizerBlock(item);
        if (block == nullptr) {
            continue;
        }
        const uint32_t count = GetSeedPoolCount(*block);
        if (count == 0 || IsNativeTwinPooled(*block)) {
            continue;
        }
        AddModItemToPool(item, *block, count);
    }
}

void RandoItems_OwnNativeTwin(int32_t nativeItem) {
    for (const ModItem& item : sItems) {
        const SOHCustomItemRandomizer* block = GetRandomizerBlock(item);
        if (block != nullptr && block->nativeTwin != 0 && block->nativeTwin == nativeItem) {
            CustomItemRegistry_SetOwned(item.key.c_str(), true);
        }
    }
}

void RandoItems_DrawAny(int32_t randoGet, Actor* actor) {
    const bool isKnownItem = (randoGet > RG_NONE && randoGet < RG_MAX) || Find(randoGet) != nullptr;
    if (gPlayState == nullptr || !isKnownItem) {
        return;
    }
    const GetItemEntry entry = Rando::StaticData::RetrieveItem(static_cast<RandomizerGet>(randoGet)).GetGIEntry_Copy();
    if (actor != nullptr) {
        EnItem00_CustomItemsParticles(actor, gPlayState, entry);
    }
    GetItemEntry_Draw(gPlayState, entry);
}
