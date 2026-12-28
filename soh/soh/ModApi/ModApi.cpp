#include "ModApi.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fast/Fast3dWindow.h>
#include <fast/interpreter.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"

#include "variables.h"
#include <libultraship/libultraship.h>
#include "soh/ResourceManagerHelpers.h"
#include "soh/unbound/UnboundAudio.h"
#include "soh/ModApi/ModDungeons/DungeonRegistry.h"
#include "soh/ModApi/ModDungeons/ModDungeonsHost.h"
#include "soh/ModApi/Forms/FormModel.h"
#include "soh/ModApi/ModPermissions/ModPermissions.h"
#include "soh/ModApi/ModQuests/ModQuests.h"
#include "soh/ModApi/ModStore/ModStore.h"
#include "soh/ModApi/ModCounters/ModCounters.h"
#include "soh/ModApi/ModButtons/ModButtons.h"
#include "soh/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "soh/ModApi/ActorRegistry/ActorRegistry.h"
#include "soh/ActorDB.h"
#include <fstream>
#include <nlohmann/json.hpp>

extern "C" PlayState* gPlayState;
extern "C" bool Anchor_GetPlayerColor(const Actor* actor, Color_RGB8* color);

namespace {

// isAwake: NULL, or the flag of the registering mod's quest, which its callbacks run under.
struct HookBinders {
    void (*global)(void* callback, const bool* isAwake);
    void (*forId)(int32_t id, void* callback, const bool* isAwake);
    void (*forPtr)(uintptr_t ptr, void* callback, const bool* isAwake);
};

template <typename Hook, typename Callback> typename Hook::fn GateOnQuest(Callback callback, const bool* isAwake) {
    if (isAwake == nullptr) {
        return callback;
    }
    return [callback, isAwake](auto&&... args) {
        if (*isAwake) {
            callback(std::forward<decltype(args)>(args)...);
        }
    };
}

// OnModQuestAwake always runs, so a sleeping quest's mod can put back what it wrote into the game's tables.
const bool* GetCallerAwakeFlag(const void* caller, const char* hookName) {
    const ModIdentity* mod = ModPermissions_FindCaller(caller);
    if (mod == nullptr || std::strcmp(hookName, "OnModQuestAwake") == 0) {
        return nullptr;
    }
    return ModQuests_GetAwakeFlag(mod->name);
}

std::string sCurrentMod;
std::unordered_set<std::string> sReportedMissing;
bool sRegisteringModUsesNetwork = false;
constexpr const char* AppShortName = "soh";
constexpr const char* RegistryFileName = "nocturne-registry.json";

std::string TextOrEmpty(const char* text) {
    return text != nullptr ? text : "";
}

nlohmann::json DescribeItems() {
    nlohmann::json items = nlohmann::json::array();
    for (uint32_t index = 0; index < CustomItemRegistry_GetCount(); index++) {
        const SOHCustomItemDefinition* item = CustomItemRegistry_GetAt(index);
        if (item == nullptr || item->key == nullptr) {
            continue;
        }
        items.push_back({ { "key", item->key },
                          { "owner", CustomItemRegistry_GetOwner(item->key) },
                          { "icon", TextOrEmpty(item->iconPath) },
                          { "name", TextOrEmpty(item->namePath) },
                          { "displayName", TextOrEmpty(item->displayName) },
                          { "pauseText", TextOrEmpty(item->pauseText) },
                          { "getItemText", TextOrEmpty(item->getItemText) },
                          { "heldModel", TextOrEmpty(item->heldModelPath) },
                          { "getItemModel", TextOrEmpty(item->getItemModelPath) },
                          { "flags", item->flags },
                          { "page", item->preferredPage },
                          { "slot", item->preferredSlot },
                          { "age", item->ageRequirement },
                          { "replacesItem", item->replacesItem },
                          { "hasAction", item->update != nullptr || item->use != nullptr } });
    }
    return items;
}

nlohmann::json DescribeActors() {
    nlohmann::json actors = nlohmann::json::array();
    for (const SOHRegisteredActor& actor : ActorRegistry_List()) {
        const ActorDB::Entry& entry = ActorDB::Instance->RetrieveEntry(actor.actorId);
        actors.push_back({ { "key", actor.key },
                           { "owner", actor.owner },
                           { "description", entry.desc },
                           { "category", entry.entry.category },
                           { "objectId", entry.entry.objectId } });
    }
    return actors;
}

int32_t DumpRegistryCommand(std::shared_ptr<Ship::Console>, std::vector<std::string> args, std::string* output) {
    std::filesystem::path path =
        args.size() > 1
            ? std::filesystem::path(args[1])
            : std::filesystem::path(Ship::Context::GetPathRelativeToAppDirectory(RegistryFileName, AppShortName));
    const bool written = ModApi_WriteRegistry(path);
    if (output != nullptr) {
        *output = written ? "Wrote " + path.string() : "Cannot write " + path.string();
    }
    return written ? 0 : 1;
}

void RegisterRegistryDumpCommand() {
    Ship::Context::GetRawInstance()->GetConsole()->AddCommand(
        "registry_dump", { DumpRegistryCommand,
                           "Writes the items and actor types mods registered as JSON (default: nocturne-registry.json)",
                           { { "path", Ship::ArgumentType::TEXT, true } } });
}

uint8_t HasResource(const char* path) {
    if (path == nullptr || path[0] == '\0') {
        return 0;
    }
    std::string name = path;
    if (name.rfind("__OTR__", 0) == 0) {
        name = name.substr(7);
    }
    auto archives = Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager();

    return archives != nullptr && archives->HasFile(name);
}

std::unordered_map<std::string, void*> sServices;

bool PublishService(const char* name, void* function) {
    if (name == nullptr || name[0] == '\0' || function == nullptr) {
        return false;
    }
    const bool published = sServices.emplace(name, function).second;
    if (!published) {
        SPDLOG_ERROR("[ModApi] Mod '{}' tried to publish '{}', which another mod already provides", sCurrentMod, name);
    }
    return published;
}

void* FindService(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    auto service = sServices.find(name);
    return service == sServices.end() ? nullptr : service->second;
}

void LogFromMod(const char* message) {
    if (message == nullptr) {
        return;
    }
    SPDLOG_INFO("[{}] {}", sCurrentMod.empty() ? "mod" : sCurrentMod, message);
}

uint64_t HashText(uint64_t hash, const std::string& text) {
    for (unsigned char value : text) {
        hash ^= value;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string Hex(uint64_t value) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result(16, '0');
    for (size_t i = 0; i < result.size(); ++i) {
        result[result.size() - i - 1] = digits[value & 0xF];
        value >>= 4;
    }
    return result;
}

struct DrawHookOwner {
    std::string mod;
    bool usesNetwork;
};

bool DeclaresNetwork(const ModIdentity* mod) {
    return mod != nullptr &&
           std::find(mod->declared.begin(), mod->declared.end(), ModPermission::Network) != mod->declared.end();
}

DrawHookOwner RegisteringDrawHookOwner() {
    return DrawHookOwner{ sCurrentMod, sRegisteringModUsesNetwork };
}

bool MayModDrawOnPlayer(const DrawHookOwner& owner) {
    if (!FormModel_IsDrawingOtherPlayer() || owner.usesNetwork) {
        return true;
    }
    if (owner.mod.empty()) {
        return false;
    }
    const char* formKey = FormModel_GetDrawnOtherPlayerFormKey();
    const char* heldKey = CustomItemRegistry_GetHeldKey();
    const bool ownsForm = formKey != nullptr && FormRegistry_GetOwner(formKey) == owner.mod;
    const bool ownsHeldItem = heldKey != nullptr && CustomItemRegistry_GetOwner(heldKey) == owner.mod;
    return ownsForm || ownsHeldItem;
}

void GateDrawingOnOtherPlayers(std::unordered_map<std::string, HookBinders>& entries) {
    entries["OnPlayerResolveLimbDraw"].global = [](void* callback, const bool* isAwake) {
        auto modCallback = (SOHCb_OnPlayerResolveLimbDraw)callback;
        GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveLimbDraw>(
            GateOnQuest<GameInteractor::OnPlayerResolveLimbDraw>(
                [modCallback, owner = RegisteringDrawHookOwner()](Player* player, int32_t limbIndex, Gfx** dList,
                                                                  Gfx* limbDList, Vec3f* pos) {
                    if (MayModDrawOnPlayer(owner)) {
                        modCallback(player, limbIndex, dList, limbDList, pos);
                    }
                },
                isAwake));
    };
    entries["OnPlayerPostLimbDraw"].global = [](void* callback, const bool* isAwake) {
        auto modCallback = (SOHCb_OnPlayerPostLimbDraw)callback;
        GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerPostLimbDraw>(
            GateOnQuest<GameInteractor::OnPlayerPostLimbDraw>(
                [modCallback, owner = RegisteringDrawHookOwner()](PlayState* play, Player* player, int32_t limbIndex) {
                    if (MayModDrawOnPlayer(owner)) {
                        modCallback(play, player, limbIndex);
                    }
                },
                isAwake));
    };
    entries["OnPlayerResolveFaceTextures"].global = [](void* callback, const bool* isAwake) {
        auto modCallback = (SOHCb_OnPlayerResolveFaceTextures)callback;
        GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveFaceTextures>(
            GateOnQuest<GameInteractor::OnPlayerResolveFaceTextures>(
                [modCallback, owner = RegisteringDrawHookOwner()](const char** eyes, const char** mouth) {
                    if (MayModDrawOnPlayer(owner)) {
                        modCallback(eyes, mouth);
                    }
                },
                isAwake));
    };
}

std::unordered_map<std::string, HookBinders> BuildHookEntries() {
    std::unordered_map<std::string, HookBinders> entries;

#define DEFINE_HOOK(name, args)                                                           \
    entries[#name] = {                                                                    \
        [](void* callback, const bool* isAwake) {                                         \
            GameInteractor::Instance->RegisterGameHook<GameInteractor::name>(             \
                GateOnQuest<GameInteractor::name>((SOHCb_##name)callback, isAwake));      \
        },                                                                                \
        [](int32_t id, void* callback, const bool* isAwake) {                             \
            GameInteractor::Instance->RegisterGameHookForID<GameInteractor::name>(        \
                id, GateOnQuest<GameInteractor::name>((SOHCb_##name)callback, isAwake));  \
        },                                                                                \
        [](uintptr_t ptr, void* callback, const bool* isAwake) {                          \
            GameInteractor::Instance->RegisterGameHookForPtr<GameInteractor::name>(       \
                ptr, GateOnQuest<GameInteractor::name>((SOHCb_##name)callback, isAwake)); \
        },                                                                                \
    };
#include "soh/Enhancements/game-interactor/GameInteractor_HookTable.h"
#undef DEFINE_HOOK

    GateDrawingOnOtherPlayers(entries);
    return entries;
}

const std::unordered_map<std::string, HookBinders>& HookEntries() {
    static const auto entries = BuildHookEntries();
    return entries;
}

void ReportMissingHook(const char* name) {
    std::string owner = sCurrentMod.empty() ? "unknown" : sCurrentMod;
    std::string key = owner + '\n' + name;
    if (sReportedMissing.insert(key).second) {
        SPDLOG_ERROR("[ModApi] Mod '{}' requested hook '{}', which was not found", owner, name);
    }
}

const HookBinders* FindHookBinders(const char* name, void* callback) {
    if (name == nullptr || callback == nullptr) {
        return nullptr;
    }
    auto entry = HookEntries().find(name);
    if (entry == HookEntries().end()) {
        ReportMissingHook(name);
        return nullptr;
    }
    return &entry->second;
}

bool BindGlobalHook(const char* name, void* callback, const void* caller, bool runsWhileAsleep) {
    const HookBinders* binders = FindHookBinders(name, callback);
    if (binders == nullptr) {
        return false;
    }
    sRegisteringModUsesNetwork = DeclaresNetwork(ModPermissions_FindCaller(caller));
    binders->global(callback, runsWhileAsleep ? nullptr : GetCallerAwakeFlag(caller, name));
    sRegisteringModUsesNetwork = false;
    return true;
}

bool RegisterHookByName(const char* name, void* callback) {
    return BindGlobalHook(name, callback, MOD_CALLER_ADDRESS(), false);
}

bool RegisterPersistentHookByName(const char* name, void* callback) {
    return BindGlobalHook(name, callback, MOD_CALLER_ADDRESS(), true);
}

const char* GetDeclaredQuest() {
    const ModIdentity* mod = ModPermissions_FindCaller(MOD_CALLER_ADDRESS());
    return mod != nullptr ? ModQuests_GetQuestOfMod(mod->name) : nullptr;
}

bool RegisterHookForIdByName(const char* name, int32_t id, void* callback) {
    const HookBinders* binders = FindHookBinders(name, callback);
    if (binders == nullptr) {
        return false;
    }
    binders->forId(id, callback, GetCallerAwakeFlag(MOD_CALLER_ADDRESS(), name));
    return true;
}

bool RegisterHookForPtrByName(const char* name, uintptr_t ptr, void* callback) {
    const HookBinders* binders = FindHookBinders(name, callback);
    if (binders == nullptr) {
        return false;
    }
    binders->forPtr(ptr, callback, GetCallerAwakeFlag(MOD_CALLER_ADDRESS(), name));
    return true;
}

bool BindVB(GIVanillaBehavior flag, SOHVbCallback callback, const void* caller) {
    if (callback == nullptr) {
        return false;
    }

    const bool* isAwake = GetCallerAwakeFlag(caller, "");
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnModVanillaBehavior>(
        flag, [callback, isAwake](GIVanillaBehavior, bool* should, va_list originalArgs) {
            if (isAwake != nullptr && !*isAwake) {
                return;
            }
            va_list args;
            va_copy(args, originalArgs);
            callback(should, args);
            va_end(args);
        });
    return true;
}

bool RegisterVB(GIVanillaBehavior flag, SOHVbCallback callback) {
    return BindVB(flag, callback, MOD_CALLER_ADDRESS());
}

const std::unordered_map<std::string, GIVanillaBehavior>& VanillaBehaviorEntries() {
    static const std::unordered_map<std::string, GIVanillaBehavior> entries = {
#define UNBOUND_BEHAVIOR(name) { #name, name },
#include "VanillaBehaviorNames.inc"
#undef UNBOUND_BEHAVIOR
    };
    return entries;
}

bool HasVanillaBehavior(const char* name) {
    return name != nullptr && VanillaBehaviorEntries().contains(name);
}

bool RegisterVBByName(const char* name, SOHVbCallback callback) {
    if (name == nullptr || callback == nullptr) {
        return false;
    }
    const auto entry = VanillaBehaviorEntries().find(name);
    return entry != VanillaBehaviorEntries().end() && BindVB(entry->second, callback, MOD_CALLER_ADDRESS());
}

const char* GetHostGame() {
    return "oot";
}

bool HasHook(const char* name) {
    return name != nullptr && HookEntries().contains(name);
}

void SetCelShadingRamp(float center, float softness, float highlight, float shadow, bool debugBands) {
    if (!std::isfinite(center) || !std::isfinite(softness) || !std::isfinite(highlight) || !std::isfinite(shadow)) {
        return;
    }
    auto* context = Ship::Context::GetRawInstance();
    if (!context) {
        return;
    }
    auto window = std::dynamic_pointer_cast<Fast::Fast3dWindow>(context->GetWindow());
    if (!window) {
        return;
    }
    auto interpreter = window->GetInterpreterWeak().lock();
    if (!interpreter) {
        return;
    }
    auto* renderer = interpreter->GetCurrentRenderingAPI();
    if (renderer) {
        renderer->SetToonRamp(std::clamp(center, 0.0f, 1.0f), std::clamp(softness, 0.001f, 0.5f),
                              std::clamp(highlight, 0.0f, 2.0f), std::clamp(shadow, 0.0f, 1.0f),
                              debugBands ? 1.0f : 0.0f);
    }
}

SOHModApi BuildTable() {
    SOHModApi api = {};
    api.tableSize = sizeof(SOHModApi);
    api.RegisterProgressiveChain = ProgressiveItems_Register;
    api.GetProgressiveLevel = ProgressiveItems_GetLevel;
    api.GetNextProgressiveItem = ProgressiveItems_GetNextItem;
    api.RegisterHookByName = RegisterHookByName;
    api.RegisterVB = RegisterVB;
    api.HasHook = HasHook;
    api.RegisterCustomItem = CustomItemRegistry_Register;
    api.FindCustomItem = CustomItemRegistry_Find;
    api.GetCustomItemRuntimeId = CustomItemRegistry_GetRuntimeId;
    api.FindCustomItemByRuntimeId = CustomItemRegistry_FindByRuntimeId;
    api.GetCustomItemCount = CustomItemRegistry_GetCount;
    api.GetCustomItemAt = CustomItemRegistry_GetAt;
    api.SetCustomItemOwned = CustomItemRegistry_SetOwned;
    api.IsCustomItemOwned = CustomItemRegistry_IsOwned;
    api.EquipCustomItem = CustomItemRegistry_Equip;
    api.UnequipCustomItem = CustomItemRegistry_Unequip;
    api.GetEquippedCustomItem = CustomItemRegistry_GetEquippedKey;
    api.SelectPauseCustomItem = CustomItemRegistry_SelectPauseItem;
    api.BindActorCustomItem = CustomItemRegistry_BindActor;
    api.UnbindActorCustomItem = CustomItemRegistry_UnbindActor;
    api.GetActorCustomItem = CustomItemRegistry_GetActorItem;
    api.GiveCustomItem = CustomItemRegistry_Give;
    api.RegisterMenuWidget = ModMenu_RegisterWidget;
    api.StorageHas = ModStorage_Has;
    api.StorageGetSize = ModStorage_GetSize;
    api.StorageGet = ModStorage_Get;
    api.StorageSet = ModStorage_Set;
    api.StorageRemove = ModStorage_Remove;
    api.StorageGetString = ModStorage_GetString;
    api.StorageSetString = ModStorage_SetString;
    api.RegisterMenuSidebar = ModMenu_RegisterSidebar;
    api.RegisterMenuWidgetAt = ModMenu_RegisterWidgetAt;
    api.RegisterItemPool = KaleidoItemManager_RegisterPool;
    api.GetItemPoolCount = KaleidoItemManager_GetPoolCount;
    api.GetItemPoolKey = KaleidoItemManager_GetPoolKey;
    api.GetItemPoolSize = KaleidoItemManager_GetPoolSize;
    api.GetItemPoolEntry = KaleidoItemManager_GetPoolEntry;
    api.GetItemPlacement = KaleidoItemManager_GetPlacement;
    api.SetItemPlacement = KaleidoItemManager_SetPlacement;
    api.ResolveCustomItemTexture = CustomItemRegistry_ResolveTexture;
    api.IsCustomItemEditorVisible = CustomItemRegistry_IsEditorVisible;
    api.FindCustomItemReplacement = CustomItemRegistry_FindReplacement;
    api.IsCustomItemAgeAllowed = CustomItemRegistry_IsAgeAllowed;
    api.IsCustomItemFormAllowed = CustomItemRegistry_IsFormAllowed;
    api.GetSlotItemCount = KaleidoItemManager_GetSlotItemCount;
    api.GetSlotItemAt = KaleidoItemManager_GetSlotItemAt;
    api.RegisterHookForIdByName = RegisterHookForIdByName;
    api.RegisterHookForPtrByName = RegisterHookForPtrByName;
    api.RegisterForm = FormRegistry_Register;
    api.FindForm = FormRegistry_Find;
    api.SetActiveForm = FormRegistry_SetActive;
    api.GetActiveForm = FormRegistry_GetActiveKey;
    api.IsFormActive = FormRegistry_IsActive;
    api.IsFormSuspended = FormRegistry_IsSuspended;
    api.GetNetPlayerColor = Anchor_GetPlayerColor;
    api.RegisterModCounter = ModCounters_Register;
    api.GetModCounter = ModCounters_Get;
    api.SetModCounter = ModCounters_Set;
    api.BlockPlayerInput = PlayerInput_Block;
    api.ReleasePlayerInput = PlayerInput_Release;
    api.ShowTextbox = CustomItemRegistry_ShowTextbox;
    api.RequestTimeControl = TimeControl_Request;
    api.ReleaseTimeControl = TimeControl_Release;
    api.GetWorldSpeed = TimeControl_GetWorldSpeed;
    api.ToggleForm = FormRegistry_Toggle;
    api.BlockVanillaItem = VanillaItems_Block;
    api.GetVanillaItemCustomKey = VanillaItems_GetCustomKey;
    api.GrantLogicCapability = RandoLogic_GrantCapability;
    api.GrantLogic = RandoLogic_Grant;
    api.RegisterLogicRule = RandoLogic_RegisterRule;
    api.RemoveLogicOwner = RandoLogic_RemoveOwner;
    api.LogicCanUseItem = RandoLogic_CanUseItem;
    api.LogicHasItem = RandoLogic_HasLogicItem;
    api.LogicIsChild = RandoLogic_IsChild;
    api.LogicIsAdult = RandoLogic_IsAdult;
    api.LogicIsAtDay = RandoLogic_IsAtDay;
    api.LogicIsAtNight = RandoLogic_IsAtNight;
    api.LogicHasCapability = RandoLogic_HasCapability;
    api.GetRandoItem = RandoItems_GetRandoGet;
    api.RegisterRandoFlag = RandoInfCustom_Register;
    api.GetRandoFlag = RandoInfCustom_GetByKey;
    api.SetRandoFlag = RandoInfCustom_SetByKey;
    api.KeepCustomItemHeld = CustomItemRegistry_HoldHeld;
    api.RequestHazard = Timers_RequestHazard;
    api.ReleaseHazard = Timers_ReleaseHazard;
    api.GetHazard = Timers_GetHazard;
    api.StartCountdown = Timers_StartCountdown;
    api.StopCountdown = Timers_StopCountdown;
    api.GetCountdown = Timers_GetCountdown;
    api.IsCountdownRunning = Timers_IsCountdownRunning;
    api.RegisterActor = ActorRegistry_Register;
    api.GetActorId = ActorRegistry_GetId;
    api.HasResource = HasResource;
    api.SetCustomItemText = CustomItemRegistry_SetText;
    api.RegisterAudioMix = AudioMix_Register;
    api.RegisterRandoOption = RandoOptions_Register;
    api.GetRandoOption = RandoOptions_Get;
    api.ExportArchiveFiles = O2rExtractor_ExportFiles;
    api.Log = LogFromMod;
    api.RegisterCustomEquipment = CustomEquipRegistry_Register;
    api.GetWornEquipment = CustomEquipRegistry_GetWorn;
    api.IsEquipmentWorn = CustomEquipRegistry_IsWorn;
    api.IsEquipmentOwned = CustomEquipRegistry_IsOwned;
    api.SetEquipmentOwned = CustomEquipRegistry_SetOwned;
    api.WearEquipment = CustomEquipRegistry_Wear;
    api.TakeOffEquipment = CustomEquipRegistry_TakeOff;
    api.IsEquipmentToggleOn = CustomEquipRegistry_IsToggleOn;
    api.SetEquipmentToggle = CustomEquipRegistry_SetToggle;
    api.RegisterAudioMixInGroup = AudioMix_RegisterInGroup;
    api.RegisterSequence = Unbound_RegisterSequence;
    api.RegisterSoundFont = Unbound_RegisterSoundFont;
    api.GetSequenceId = Unbound_SequenceIdForPath;
    api.RegisterLayoutPage = ModLayout_RegisterPage;
    api.PlaceLayoutItem = ModLayout_PlaceItem;
    api.RegisterLayoutVanilla = ModLayout_RegisterVanilla;
    api.PublishService = PublishService;
    api.FindService = FindService;
    api.RegisterMessage = ModMessages_Register;
    api.GetMessageId = ModMessages_GetId;
    api.OpenMicrophone = Microphone_Open;
    api.ReadMicrophone = Microphone_Read;
    api.CloseMicrophone = Microphone_Close;
    api.PickUserFile = UserFiles_Pick;
    api.FreeUserFile = UserFiles_Free;
    api.OpenUserFile = UserFiles_Open;
    api.ReadUserFile = UserFiles_Read;
    api.CloseUserFile = UserFiles_Close;
    api.SaveToModsFolder = UserFiles_SaveToMods;
    api.ReadModsFolderFiles = UserFiles_ReadMods;
    api.ReadArchiveFiles = O2rExtractor_ReadFiles;
    api.AskPlayer = ModDialogs_Ask;
    api.TellPlayer = ModDialogs_Tell;
    api.RequestRestart = ModDialogs_RequestRestart;
    api.RegisterBoss = BossRegistry_Register;
    api.GetBossSlot = BossRegistry_GetSlot;
    api.GetSceneBoss = BossRegistry_GetSceneBoss;
    api.GetBossSlotScene = BossRegistry_GetSlotScene;
    api.ReportBossDefeated = BossRegistry_ReportDefeated;
    api.RegisterPickupVariant = CustomItemRegistry_RegisterPickupVariant;
    api.GetPickupVariant = CustomItemRegistry_GetPickupVariant;
    api.SetLabel = ModLabels_Set;
    api.SetTimeSplits = ModLabels_SetTimeSplits;
    api.SetTimeSplitGroup = ModLabels_SetTimeSplitGroup;
    api.ClearTimeSplitGroups = ModLabels_ClearTimeSplitGroups;
    api.SetItemIcon = ModLabels_SetItemIcon;
    api.ListArchiveFiles = O2rExtractor_ListFiles;
    api.MountUserArchive = UserFiles_MountArchive;
    api.RegisterNetChannel = ModNetwork_RegisterChannel;
    api.SendNet = ModNetwork_Send;
    api.SetNetPeerState = ModNetwork_SetPeerState;
    api.ClearNetPeerState = ModNetwork_ClearPeerState;
    api.GetNetPeerState = ModNetwork_GetPeerState;
    api.SetNetRoomState = ModNetwork_SetRoomState;
    api.ClearNetRoomState = ModNetwork_ClearRoomState;
    api.GetNetRoomState = ModNetwork_GetRoomState;
    api.IsNetConnected = ModNetwork_IsConnected;
    api.IsNetHost = ModNetwork_IsHost;
    api.GetNetOwnClientId = ModNetwork_GetOwnClientId;
    api.GetNetPeerCount = ModNetwork_GetPeerCount;
    api.GetNetPeerAt = ModNetwork_GetPeerAt;
    api.FindNetPeer = ModNetwork_FindPeer;
    api.GetNetPeerIdForActor = ModNetwork_GetPeerIdForActor;
    api.RequestNetTeleport = ModNetwork_RequestTeleport;
    api.SummonNetPeer = ModNetwork_SummonPeer;
    api.StartNetRoomCountdown = ModNetwork_StartRoomCountdown;
    api.StopNetRoomCountdown = ModNetwork_StopRoomCountdown;
    api.SetCustomItemWorn = CustomItemRegistry_SetWorn;
    api.IsCustomItemWorn = CustomItemRegistry_IsWorn;
    api.SetCelShadingRamp = SetCelShadingRamp;
    api.GetQuest = ModQuests_GetActive;
    api.GetDeclaredQuest = GetDeclaredQuest;
    api.RegisterPersistentHookByName = RegisterPersistentHookByName;
    api.RequestLens = Lens_Request;
    api.ReleaseLens = Lens_Release;
    api.IsGamepadConnected = ModGamepad_IsConnected;
    api.GetGamepadButtons = ModGamepad_GetButtons;
    api.GetGamepadStick = ModGamepad_GetStick;
    api.RequestMusicDuck = MusicDuck_Request;
    api.ReleaseMusicDuck = MusicDuck_Release;
    api.SetCustomItemIconPath = CustomItemRegistry_SetIconPath;
    api.SetCustomItemNamePath = CustomItemRegistry_SetNamePath;
    api.HasModArchiveFile = UserFiles_HasModArchiveFile;
    api.HasVanillaBehavior = HasVanillaBehavior;
    api.RegisterVBByName = RegisterVBByName;
    api.GetHostGame = GetHostGame;
    api.RegisterModifierButton = ModButtons_Register;
    api.GetShownLayoutPage = ModLayout_GetShownPage;
    api.DrawPlayerPreview = ModLayout_DrawPlayerPreview;
    api.RegisterRandoCheck = RandoChecks_Register;
    api.GetRandoCheckId = RandoChecks_GetId;
    api.IsRandoCheckObtained = RandoChecks_IsObtained;
    api.AwardRandoCheck = RandoChecks_Award;
    api.GetRandoCheckItemCategory = RandoChecks_GetItemCategory;
    api.DrawRandoItem = RandoItems_DrawAny;
    api.RegisterOcarinaSong = OcarinaSongRegistry_Register;
    api.FindOcarinaSong = OcarinaSongRegistry_FindByItem;
    return api;
}

} // namespace

void ModApi_Init() {
    ProgressiveItems_Init();
    ModStorage_Init();
    RandoInfCustom_Init();
    ModCounters_Init();
    CustomItemRegistry_Init();
    CustomEquipRegistry_Init();
    KaleidoEquipManager_Init();
    AudioMix_Init();
    KaleidoItemManager_Init();
    KaleidoQuestManager_Init();
    if (Ship::Context::GetRawInstance()->GetWindow() != nullptr) {
        ModLayout_Init();
    }
    PlayerInput_Init();
    FormRegistry_Init();
    VanillaItems_Init();
    TimeControl_Init();
    Timers_Init();
    Lens_Init();
    MusicDuck_Init();
    if (Ship::Context::GetRawInstance()->GetWindow() != nullptr) {
        Microphone_Init();
    }
    BossRegistry_Init();
    DungeonRegistry_Init();
    ModNetwork_Init();
    ModQuests_Init();
    ModLoader_LoadMods();
    ModQuests_FinishLoading();
    if (Ship::Context::GetRawInstance()->GetWindow() != nullptr) {
        ModStore_Init();
    }
    DungeonRegistry_Load();
    RegisterRegistryDumpCommand();
    ModApi_WriteRegistry(Ship::Context::GetPathRelativeToAppDirectory(RegistryFileName, AppShortName));
}

bool ModApi_WriteRegistry(const std::filesystem::path& path) {
    std::ofstream file(path);
    if (!file) {
        SPDLOG_ERROR("[ModApi] Cannot write the mod registry to {}", path.string());
        return false;
    }
    // Item messages contain native game glyph bytes, which are not necessarily UTF-8; only this JSON is sanitised.
    file << nlohmann::json{ { "items", DescribeItems() }, { "actors", DescribeActors() } }.dump(
        1, ' ', false, nlohmann::json::error_handler_t::replace);
    return true;
}

std::string ModApi_GetCurrentMod() {
    return sCurrentMod;
}

const SOHModApi* ModApi_Get() {
    static const SOHModApi api = BuildTable();
    return &api;
}

void ModApi_SetCurrentMod(const std::string& name) {
    sCurrentMod = name;
    CustomItemRegistry_SetCurrentMod(name);
    CustomEquipRegistry_SetCurrentMod(name);
    BossRegistry_SetCurrentMod(name);
    ModNetwork_SetCurrentMod(name);
    FormRegistry_SetCurrentMod(name);
}

void ModApi_ClearCurrentMod() {
    sCurrentMod.clear();
    CustomItemRegistry_ClearCurrentMod();
    CustomEquipRegistry_SetCurrentMod(std::string());
    BossRegistry_SetCurrentMod(std::string());
    ModNetwork_SetCurrentMod(std::string());
    FormRegistry_SetCurrentMod(std::string());
}

bool ModApi_HasHook(const char* name) {
    return HasHook(name);
}

bool ModApi_PublishHostService(const char* name, void* function) {
    return PublishService(name, function);
}

std::string ModApi_GetCatalogFingerprint() {
    std::vector<std::string> entries;
    entries.reserve(HookEntries().size());

    for (const auto& [name, binder] : HookEntries()) {
        entries.push_back(name);
    }

    std::sort(entries.begin(), entries.end());
    uint64_t hash = 1469598103934665603ULL;
    for (const auto& entry : entries) {
        hash = HashText(hash, entry);
    }
    hash = HashText(hash, gGitCommitHash);
    hash = HashText(hash, __DATE__);
    hash = HashText(hash, __TIME__);
    return Hex(hash);
}
