#include "FleetForeignItems.h"
#include "FleetItemDraw.h"

#include <algorithm>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "soh/Enhancements/randomizer/static_data.h"

extern "C" {
#include "functions.h"
#include "soh/Enhancements/randomizer/item_category_adj.h"
}

namespace {

constexpr const char* kGame = "oot";

struct ForeignItem {
    std::string owner;
    std::string item;
    std::string label;
};

std::unordered_map<std::string, ForeignItem> sItems;
// Entries are never erased: the registry and the frame's display list point into them.
std::unordered_map<std::string, std::string> sIconOwners;

const char* RecordTextboxIcon(const ForeignItem& foreign) {
    const std::string path = FleetItemDraw_ForeignTextboxIconPath(foreign.owner.c_str(), foreign.item.c_str());
    if (path.empty()) {
        return nullptr;
    }
    return sIconOwners.emplace(path, foreign.owner).first->first.c_str();
}

std::string PresentedName(const nlohmann::json& foreign) {
    const std::string fake = foreign.value("fakeItemName", "");
    return fake.empty() ? foreign.at("itemName").get<std::string>() : fake;
}

// Seeds made before friendly names were stored fall back to the raw name.
std::string PresentedLabel(const nlohmann::json& foreign) {
    const bool disguised = !foreign.value("fakeItemName", std::string{}).empty();
    return foreign.value(disguised ? "fakeLabel" : "label", PresentedName(foreign));
}

ForeignItem PresentedItem(const nlohmann::json& foreign) {
    return { foreign.at("itemGame").get<std::string>(), PresentedName(foreign), PresentedLabel(foreign) };
}

GetItemCategory ChestCategory(const std::string& category) {
    static const std::unordered_map<std::string, GetItemCategory> categories = {
        { "major", ITEM_CATEGORY_MAJOR },
        { "mask", ITEM_CATEGORY_MAJOR },
        { "soul", ITEM_CATEGORY_MAJOR },
        { "smallKey", ITEM_CATEGORY_SMALL_KEY },
        { "bossKey", ITEM_CATEGORY_BOSS_KEY },
        { "health", ITEM_CATEGORY_HEALTH },
        { "token", ITEM_CATEGORY_SKULLTULA_TOKEN },
    };
    const auto found = categories.find(category);
    return found != categories.end() ? found->second : ITEM_CATEGORY_LESSER;
}

uint8_t ContainerStyleOf(const std::string& category) {
    static const std::unordered_map<std::string, ContainerStyle> styles = {
        { "mask", CONTAINER_STYLE_MASK },
        { "strayFairy", CONTAINER_STYLE_STRAY_FAIRY },
        { "soul", CONTAINER_STYLE_SOUL },
    };
    const auto found = styles.find(category);
    return found != styles.end() ? found->second : CONTAINER_STYLE_NONE;
}

void DrawForeignItem(PlayState* play, GetItemEntry* entry) {
    const SOHCustomItemDefinition* definition = CustomItemRegistry_FindByRuntimeId(entry->tableId);
    const auto found = definition != nullptr ? sItems.find(definition->key) : sItems.end();
    if (found != sItems.end() &&
        FleetItemDraw_DrawForeign(play, found->second.owner.c_str(), found->second.item.c_str())) {
        return;
    }
    GetItem_Draw(play, GID_RUPEE_BLUE);
}

// Shared bottles whose contents Ocarina of Time has no model for: Majora's Mask draws its own bottle instead.
const std::unordered_map<std::string, ForeignItem> kMmBottles = {
    { "fleet.bottle.chateau", { "mm", "Bottle of Chateau Romani" } },
    { "fleet.bottle.gold_dust", { "mm", "Bottle With Gold Dust" } },
};

void DrawMmBottle(PlayState* play, GetItemEntry* entry, bool* handled) {
    if (*handled) {
        return;
    }
    const SOHCustomItemDefinition* definition = CustomItemRegistry_FindByRuntimeId(entry->tableId);
    const auto found = definition != nullptr ? kMmBottles.find(definition->key) : kMmBottles.end();
    if (found != kMmBottles.end()) {
        *handled = FleetItemDraw_DrawForeign(play, found->second.owner.c_str(), found->second.item.c_str());
    }
}

std::string FoundText(const ForeignItem& foreign, const nlohmann::json& reward) {
    const bool shared = reward.value("shared", false);
    return "You found %y" + foreign.label + (shared ? " (Shared)" : " (MM)") + "%w!&" +
           (shared ? "Both games share it." : "It belongs to Majora's Mask.");
}

uint32_t RandomizerFlags(const nlohmann::json& reward) {
    return reward.value("advancement", false) ? SOH_CUSTOM_ITEM_RANDO_ADVANCEMENT : 0;
}

void Register(const std::string& key, const ForeignItem& foreign, const nlohmann::json& reward) {
    const std::string text = FoundText(foreign, reward);
    SOHCustomItemRandomizer randomizer = {};
    randomizer.structSize = sizeof(randomizer);
    randomizer.flags = RandomizerFlags(reward);
    randomizer.containerStyle = ContainerStyleOf(reward.value("category", ""));
    SOHCustomItemDefinition definition = {};
    definition.structSize = sizeof(definition);
    definition.key = key.c_str();
    definition.randomizer = &randomizer;
    definition.presentationFlags = SOH_ITEM_HIDE_FROM_SAVE_EDITOR | SOH_ITEM_HIDE_FROM_KALEIDO;
    definition.getItemText = text.c_str();
    definition.displayName = foreign.label.c_str();
    definition.iconPath = RecordTextboxIcon(foreign);
    definition.disabledIconSurfaces = ~static_cast<uint32_t>(SOH_ITEM_ICON_TEXTBOX);
    definition.getItemEntry.getItemCategory = ChestCategory(reward.value("category", ""));
    definition.getItemEntry.drawFunc = DrawForeignItem;
    if (!CustomItemRegistry_Register(&definition)) {
        throw std::runtime_error("could not register the foreign item " + key);
    }
}

} // namespace

std::string FleetForeignItems_Key(const nlohmann::json& foreign) {
    return "fleet:" + foreign.at("itemGame").get<std::string>() + ":" + PresentedName(foreign);
}

std::string FleetForeignItems_KeyForCheck(const nlohmann::json& seed, const std::string& check) {
    for (const auto& foreign : seed.at("foreign")) {
        if (foreign.at("checkGame") == kGame && foreign.at("checkName") == check) {
            return FleetForeignItems_Key(foreign);
        }
    }
    return "";
}

// The registry cannot drop an item, so a key an earlier seed registered is kept and told this seed's text.
void FleetForeignItems_Register(const nlohmann::json& seed) {
    static bool isBottleDrawHooked = false;
    if (!isBottleDrawHooked) {
        GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGetItemDraw>(DrawMmBottle);
        isBottleDrawHooked = true;
    }
    std::unordered_set<std::string> seedKeys;
    for (const auto& foreign : seed.at("foreign")) {
        if (foreign.at("checkGame") != kGame) {
            continue;
        }
        const std::string key = FleetForeignItems_Key(foreign);
        if (!seedKeys.insert(key).second) {
            continue;
        }
        const ForeignItem item = PresentedItem(foreign);
        if (sItems.contains(key)) {
            CustomItemRegistry_UpdateSeedPresentation(
                key.c_str(), FoundText(item, foreign).c_str(), RandomizerFlags(foreign),
                ChestCategory(foreign.value("category", "")), ContainerStyleOf(foreign.value("category", "")));
            continue;
        }
        Register(key, item, foreign);
        sItems.emplace(key, item);
    }
}

// One foreign item outside any seed, for fleet-test's review: named and drawn as a check holding it would show it.
std::string FleetForeignItems_RegisterLoose(const std::string& owner, const std::string& item,
                                            const std::string& label) {
    const nlohmann::json foreign = { { "itemGame", owner }, { "itemName", item }, { "label", label } };
    const std::string key = FleetForeignItems_Key(foreign);
    if (!sItems.contains(key)) {
        const ForeignItem loose = PresentedItem(foreign);
        Register(key, loose, foreign);
        sItems.emplace(key, loose);
    }
    return key;
}

std::vector<std::string> FleetForeignItems_ListKeys() {
    std::vector<std::string> keys;
    keys.reserve(sItems.size());
    for (const auto& [key, item] : sItems) {
        keys.push_back(key);
    }
    std::sort(keys.begin(), keys.end());
    return keys;
}

const char* FleetForeignItems_FindIconOwner(const char* iconPath) {
    if (iconPath == nullptr || sIconOwners.empty()) {
        return nullptr;
    }
    const auto found = sIconOwners.find(iconPath);
    return found != sIconOwners.end() ? found->second.c_str() : nullptr;
}
