#include "soh/ModApi/ModDungeons/RandoChecks.h"

#include <set>
#include <string>
#include <unordered_map>

#include "soh/ModApi/ModDungeons/DungeonRegistry.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/item_category_adj.h"
#include "soh/Enhancements/randomizer/randomizer.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "variables.h"
}

namespace {

std::unordered_map<std::string, int32_t> sCheckIds;
std::set<int32_t> sApiChecks;
std::set<int32_t> sAwardedChecks;
bool sAreHooksRegistered = false;

bool IsValidDefinition(const SOHRandoCheckDefinition* definition) {
    return definition != nullptr && definition->structSize >= sizeof(SOHRandoCheckDefinition) &&
           definition->key != nullptr && definition->name != nullptr && definition->region != nullptr &&
           definition->optionKey != nullptr && definition->scene >= 0;
}

Rando::ItemLocation* FindShuffledCheck(int32_t check) {
    if (!IS_RANDO || !sApiChecks.contains(check)) {
        return nullptr;
    }
    Rando::ItemLocation* location = Rando::Context::GetInstance()->GetItemLocation(static_cast<RandomizerCheck>(check));
    return location != nullptr && location->GetPlacedRandomizerGet() != RG_NONE ? location : nullptr;
}

// The flag outlives the session: it is what RandoChecks_IsObtained reads after a reload.
void MarkCollected(RandomizerCheck check, RandomizerCheckStatus status) {
    if (status != RCSHOW_COLLECTED || !sAwardedChecks.contains(check)) {
        return;
    }
    sAwardedChecks.erase(check);
    Flags_SetRandomizerInf(static_cast<RandomizerInf>(DungeonRegistry_GetCheckRandomizerInf(check)));
}

void RegisterHooks() {
    if (sAreHooksRegistered) {
        return;
    }
    sAreHooksRegistered = true;
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnRandoSetCheckStatus>(MarkCollected);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnLoadGame>([](int32_t) { sAwardedChecks.clear(); });
}

} // namespace

extern "C" int32_t RandoChecks_Register(const SOHRandoCheckDefinition* definition) {
    if (!IsValidDefinition(definition) || sCheckIds.contains(definition->key)) {
        return -1;
    }
    const RandomizerCheck check = DungeonRegistry_RegisterAwardedCheck(*definition);
    if (check == RC_UNKNOWN_CHECK) {
        return -1;
    }
    RegisterHooks();
    sCheckIds[definition->key] = check;
    sApiChecks.insert(check);
    return check;
}

extern "C" int32_t RandoChecks_GetId(const char* key) {
    const auto found = key != nullptr ? sCheckIds.find(key) : sCheckIds.end();
    return found == sCheckIds.end() ? -1 : found->second;
}

extern "C" bool RandoChecks_IsObtained(int32_t check) {
    if (!IS_RANDO || !sApiChecks.contains(check)) {
        return false;
    }
    return Flags_GetRandomizerInf(static_cast<RandomizerInf>(DungeonRegistry_GetCheckRandomizerInf(check)));
}

extern "C" bool RandoChecks_Award(int32_t check) {
    const Rando::ItemLocation* location = FindShuffledCheck(check);
    if (location == nullptr || location->HasObtained() || RandoChecks_IsObtained(check) ||
        sAwardedChecks.contains(check)) {
        return false;
    }
    sAwardedChecks.insert(check);
    Randomizer_QueueCheck(static_cast<RandomizerCheck>(check));
    return true;
}

extern "C" uint8_t RandoChecks_GetItemCategory(int32_t check) {
    if (FindShuffledCheck(check) == nullptr) {
        return SOH_RANDO_CHECK_NO_CATEGORY;
    }
    const GetItemEntry entry =
        Rando::Context::GetInstance()->GetFinalGIEntry(static_cast<RandomizerCheck>(check), true, GI_NONE);
    return static_cast<uint8_t>(Randomizer_AdjustItemCategory(entry));
}
