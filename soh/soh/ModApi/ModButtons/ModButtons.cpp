#include "soh/ModApi/ModButtons/ModButtons.h"

#include <algorithm>
#include <array>
#include <optional>

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/spdlog.h>

#include "soh/OTRGlobals.h"

namespace {

constexpr size_t FirstNumber = 3;
constexpr std::array<uint32_t, 6> SlotMasks = { BTN_CUSTOM_MODIFIER3, BTN_CUSTOM_MODIFIER4, BTN_CUSTOM_MODIFIER5,
                                                BTN_CUSTOM_MODIFIER6, BTN_CUSTOM_MODIFIER7, BTN_CUSTOM_MODIFIER8 };

std::vector<ModModifierButton> sButtons;

std::string GetName(size_t slot) {
    return "M" + std::to_string(slot + FirstNumber);
}

std::string GetOwnerCvar(size_t slot) {
    return "gMods.ModifierButtons." + GetName(slot);
}

std::string GetOwner(size_t slot) {
    return CVarGetString(GetOwnerCvar(slot).c_str(), "");
}

bool IsTaken(size_t slot) {
    return std::any_of(sButtons.begin(), sButtons.end(),
                       [slot](const ModModifierButton& button) { return button.mask == SlotMasks[slot]; });
}

template <typename Predicate> std::optional<size_t> FindFreeSlot(Predicate isWanted) {
    for (size_t slot = 0; slot < SlotMasks.size(); ++slot) {
        if (!IsTaken(slot) && isWanted(slot)) {
            return slot;
        }
    }
    return std::nullopt;
}

// A removed mod keeps its slot until another mod has no other left.
std::optional<size_t> ChooseSlot(const std::string& key) {
    auto slot = FindFreeSlot([&key](size_t candidate) { return GetOwner(candidate) == key; });
    if (!slot.has_value()) {
        slot = FindFreeSlot([](size_t candidate) { return GetOwner(candidate).empty(); });
    }
    return slot.has_value() ? slot : FindFreeSlot([](size_t) { return true; });
}

} // namespace

uint32_t ModButtons_Register(const char* key, const char* label) {
    if (key == nullptr || key[0] == '\0' || label == nullptr) {
        return 0;
    }
    for (const ModModifierButton& button : sButtons) {
        if (button.key == key) {
            return button.mask;
        }
    }
    const std::optional<size_t> slot = ChooseSlot(key);
    if (!slot.has_value()) {
        SPDLOG_ERROR("[ModButtons] No modifier button left for '{}'", key);
        return 0;
    }
    CVarSetString(GetOwnerCvar(*slot).c_str(), key);
    CVarSave();
    sButtons.push_back({ key, GetName(*slot), label, SlotMasks[*slot] });
    return SlotMasks[*slot];
}

const std::vector<ModModifierButton>& ModButtons_GetAll() {
    return sButtons;
}
