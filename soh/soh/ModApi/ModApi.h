#ifndef SOH_MOD_API_H
#define SOH_MOD_API_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#include <memory>
extern "C" {
#endif
#include "z64.h"
#ifdef __cplusplus
}
#endif

#include "soh/Enhancements/game-interactor/vanilla-behavior/GIVanillaBehavior.h"
#include "soh/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "soh/ModApi/CustomEquipRegistry/CustomEquipRegistry.h"
#include "soh/ModApi/VanillaItems/VanillaItems.h"
#include "soh/ModApi/ModStorage/ModStorage.h"
#include "soh/ModApi/ProgressiveItems/ProgressiveItems.h"
#include "soh/ModApi/ModMenu/ModMenu.h"
#include "soh/ModApi/Forms/FormRegistry.h"
#include "soh/ModApi/Player/PlayerHookTypes.h"
#include "soh/ModApi/TimeControl/TimeControl.h"
#include "soh/ModApi/AudioMix/AudioMix.h"
#include "soh/ModApi/Timers/Timers.h"
#include "soh/ModApi/Lens/Lens.h"
#include "soh/ModApi/PlayerInput/PlayerInput.h"
#include "soh/ModApi/RandoLogic/RandoLogic.h"
#include "soh/ModApi/RandoInfCustom/RandoInfCustom.h"
#include "soh/ModApi/RandoItems/RandoItems.h"
#include "soh/ModApi/RandoOptions/RandoOptions.h"
#include "soh/ModApi/O2rExtractor/O2rExtractor.h"
#include "soh/ModApi/ActorRegistry/ActorRegistry.h"
#include "soh/ModApi/ModMessages/ModMessages.h"
#include "soh/ModApi/Layout/ModLayout.h"
#include "soh/ModApi/Microphone/Microphone.h"
#include "soh/ModApi/UserFiles/UserFiles.h"
#include "soh/ModApi/ModDialogs/ModDialogs.h"
#include "soh/ModApi/ModDungeons/BossRegistry.h"
#include "soh/ModApi/Labels/ModLabels.h"
#include "soh/ModApi/Network/ModNetwork.h"
#include "soh/ModApi/ModGamepad/ModGamepad.h"
#include "soh/ModApi/MusicDuck/MusicDuck.h"
#include "soh/ModApi/ModDungeons/RandoChecks.h"
#include "soh/ModApi/OcarinaSongs/OcarinaSongRegistry.h"

#ifdef _WIN32
#define SOH_MOD_EXPORT __declspec(dllexport)
#else
#define SOH_MOD_EXPORT __attribute__((visibility("default")))
#endif

// SOH_CheckHook_<name> only passes a callback whose type matches the hook, so a wrong signature fails to compile.
#define DEFINE_HOOK(name, args)                                              \
    typedef void(*SOHCb_##name) args;                                        \
    static inline SOHCb_##name SOH_CheckHook_##name(SOHCb_##name callback) { \
        return callback;                                                     \
    }
#include "soh/Enhancements/game-interactor/GameInteractor_HookTable.h"
#undef DEFINE_HOOK

typedef void (*SOHVbCallback)(bool* should, va_list args);

// Mods built before requiredBehaviors stop at requiredHookCount: the host reads structSize to tell.
typedef struct {
    uint32_t structSize;
    const char* const* requiredHooks;
    uint32_t requiredHookCount;
    const char* const* requiredBehaviors;
    uint32_t requiredBehaviorCount;
} SOHModRequirements;

typedef struct {
    uint32_t tableSize;
    bool (*RegisterHookByName)(const char* name, void* callback);
    bool (*RegisterVB)(GIVanillaBehavior flag, SOHVbCallback callback);
    bool (*HasHook)(const char* name);
    bool (*RegisterCustomItem)(const SOHCustomItemDefinition* definition);
    const SOHCustomItemDefinition* (*FindCustomItem)(const char* key);
    uint16_t (*GetCustomItemRuntimeId)(const char* key);
    const SOHCustomItemDefinition* (*FindCustomItemByRuntimeId)(uint16_t runtimeId);
    uint32_t (*GetCustomItemCount)(void);
    const SOHCustomItemDefinition* (*GetCustomItemAt)(uint32_t index);
    bool (*SetCustomItemOwned)(const char* key, bool owned);
    bool (*IsCustomItemOwned)(const char* key);
    bool (*EquipCustomItem)(uint8_t button, const char* key);
    void (*UnequipCustomItem)(uint8_t button);
    const char* (*GetEquippedCustomItem)(uint8_t button);
    bool (*SelectPauseCustomItem)(const char* key);
    bool (*BindActorCustomItem)(Actor* actor, const char* key);
    void (*UnbindActorCustomItem)(Actor* actor);
    const char* (*GetActorCustomItem)(Actor* actor);
    bool (*GiveCustomItem)(PlayState* play, const char* key);
    bool (*RegisterMenuWidget)(const SOHModMenuWidget* widget);
    bool (*StorageHas)(const char* mod, const char* key);
    uint32_t (*StorageGetSize)(const char* mod, const char* key);
    uint32_t (*StorageGet)(const char* mod, const char* key, void* output, uint32_t capacity);
    bool (*StorageSet)(const char* mod, const char* key, const void* data, uint32_t size);
    bool (*StorageRemove)(const char* mod, const char* key);
    uint32_t (*StorageGetString)(const char* mod, const char* key, char* output, uint32_t capacity);
    bool (*StorageSetString)(const char* mod, const char* key, const char* value);
    bool (*RegisterMenuSidebar)(const char* section, const char* sidebar, const char* selectionCvar, uint8_t columns);
    bool (*RegisterMenuWidgetAt)(const SOHModMenuWidget* widget, const char* anchor, bool after);
    bool (*RegisterItemPool)(const char* key, const SOHItemPoolEntry* entries, uint32_t count);
    uint32_t (*GetItemPoolCount)(void);
    const char* (*GetItemPoolKey)(uint32_t index);
    uint32_t (*GetItemPoolSize)(const char* key);
    bool (*GetItemPoolEntry)(const char* key, uint32_t index, SOHItemPoolEntry* entry);
    bool (*GetItemPlacement)(const char* key, SOHCustomItemPlacement* placement);
    bool (*SetItemPlacement)(const char* key, const SOHCustomItemPlacement* placement);
    const char* (*ResolveCustomItemTexture)(const char* key, SOHItemIconSurface surface);
    bool (*IsCustomItemEditorVisible)(const char* key);
    const SOHCustomItemDefinition* (*FindCustomItemReplacement)(uint16_t vanillaItem);
    bool (*IsCustomItemAgeAllowed)(const char* key);
    uint32_t (*GetSlotItemCount)(uint16_t page, uint8_t slot);
    const char* (*GetSlotItemAt)(uint16_t page, uint8_t slot, uint32_t index);
    bool (*RegisterHookForIdByName)(const char* name, int32_t id, void* callback);
    bool (*RegisterHookForPtrByName)(const char* name, uintptr_t ptr, void* callback);
    bool (*RegisterForm)(const SOHFormDefinition* definition);
    const SOHFormDefinition* (*FindForm)(const char* key);
    bool (*SetActiveForm)(const char* key);
    const char* (*GetActiveForm)(void);
    bool (*IsFormActive)(const char* key);
    bool (*BlockPlayerInput)(const char* owner, uint16_t buttons, bool blockStick);
    void (*ReleasePlayerInput)(const char* owner);
    bool (*ShowTextbox)(PlayState* play, const char* text, bool autoFormat);
    bool (*RequestTimeControl)(const char* owner, int32_t priority, float worldSpeed, bool freezeClock);
    void (*ReleaseTimeControl)(const char* owner);
    float (*GetWorldSpeed)(void);
    bool (*ToggleForm)(const char* key);
    bool (*BlockVanillaItem)(uint16_t vanillaItem, int32_t randoItem);
    const char* (*GetVanillaItemCustomKey)(uint16_t vanillaItem);
    bool (*GrantLogicCapability)(const char* owner, const char* capability, SOHLogicCondition condition,
                                 void* userData);
    bool (*RegisterLogicRule)(const SOHLogicRule* rule);
    void (*RemoveLogicOwner)(const char* name);
    bool (*LogicCanUseItem)(int32_t randoGet);
    bool (*LogicHasItem)(int32_t randoGet);
    bool (*LogicIsChild)(void);
    bool (*LogicIsAdult)(void);
    bool (*LogicIsAtDay)(void);
    bool (*LogicIsAtNight)(void);
    bool (*LogicHasCapability)(const char* capability);
    int32_t (*GetRandoItem)(const char* key);
    uint16_t (*RegisterRandoFlag)(const char* key);
    bool (*GetRandoFlag)(const char* key);
    void (*SetRandoFlag)(const char* key, bool state);
    bool (*RequestHazard)(const char* owner, int32_t priority, int16_t hazard, uint8_t requiredTunic);
    void (*ReleaseHazard)(const char* owner);
    int16_t (*GetHazard)(void);
    bool (*StartCountdown)(const char* owner, uint16_t seconds);
    void (*StopCountdown)(const char* owner);
    uint16_t (*GetCountdown)(const char* owner);
    bool (*IsCountdownRunning)(const char* owner);
    void (*KeepCustomItemHeld)(void);
    int16_t (*RegisterActor)(const SOHActorDefinition* definition);
    int16_t (*GetActorId)(const char* key);
    uint8_t (*HasResource)(const char* path);
    bool (*SetCustomItemText)(const char* key, SOHItemTextKind kind, const char* text);
    bool (*RegisterAudioMix)(SOHAudioMixFunc callback);
    bool (*RegisterRandoOption)(const SOHModRandoOption* option);
    uint8_t (*GetRandoOption)(const char* key);
    uint32_t (*ExportArchiveFiles)(const char* searchMask, const char* destinationDir);
    void (*Log)(const char* message);
    bool (*RegisterCustomEquipment)(const SOHCustomEquipDefinition* definition);
    const char* (*GetWornEquipment)(uint8_t slot);
    bool (*IsEquipmentWorn)(const char* key);
    bool (*IsEquipmentOwned)(const char* key);
    bool (*SetEquipmentOwned)(const char* key, bool owned);
    bool (*WearEquipment)(const char* key);
    void (*TakeOffEquipment)(uint8_t slot);
    bool (*IsEquipmentToggleOn)(const char* key);
    bool (*SetEquipmentToggle)(const char* key, bool on);
    bool (*RegisterAudioMixInGroup)(SOHAudioMixFunc callback, uint8_t group, const char* volumeCvar);
    uint16_t (*RegisterSequence)(const char* path);
    int32_t (*RegisterSoundFont)(const char* path);
    uint16_t (*GetSequenceId)(const char* path);
    bool (*RegisterLayoutPage)(const SOHLayoutPage* page);
    bool (*PlaceLayoutItem)(const char* itemKey, const char* pageKey, uint8_t cell);
    bool (*RegisterLayoutVanilla)(const SOHLayoutVanilla* entry);
    bool (*PublishService)(const char* name, void* function);
    void* (*FindService)(const char* name);
    uint16_t (*RegisterMessage)(const SOHModMessage* message);
    uint16_t (*GetMessageId)(const char* key);
    SOHMicrophoneStatus (*OpenMicrophone)(uint32_t sampleRate);
    uint32_t (*ReadMicrophone)(float* samples, uint32_t capacity);
    void (*CloseMicrophone)(void);
    bool (*PickUserFile)(const char* title, const char* filterName, const char* filterPatterns, SOHUserFile* file);
    void (*FreeUserFile)(SOHUserFile* file);
    bool (*SaveToModsFolder)(const char* fileName, const void* data, uint64_t size);
    uint32_t (*ReadArchiveFiles)(const char* searchMask, SOHArchiveFileFunc visit, void* userData);
    bool (*AskPlayer)(const char* title, const char* message);
    void (*TellPlayer)(const char* title, const char* message);
    bool (*RequestRestart)(const char* reason);
    bool (*RegisterBoss)(const SOHBossDefinition* definition);
    int32_t (*GetBossSlot)(const char* key);
    const char* (*GetSceneBoss)(int16_t sceneNum);
    int16_t (*GetBossSlotScene)(int32_t slot);
    void (*ReportBossDefeated)(Actor* boss);
    bool (*RegisterPickupVariant)(const SOHCustomPickupVariant* variant);
    const SOHCustomPickupVariant* (*GetPickupVariant)(const char* key);
    bool (*SetLabel)(SOHLabelKind kind, int32_t language, int32_t index, const char* name);
    bool (*SetTimeSplits)(const SOHTimeSplit* splits, uint32_t count);
    bool (*SetTimeSplitGroup)(uint32_t id, const uint32_t* members, uint32_t count);
    void (*ClearTimeSplitGroups)(void);
    bool (*SetItemIcon)(uint32_t item, uint32_t source);
    uint32_t (*ListArchiveFiles)(const char* searchMask, SOHArchivePathFunc visit, void* userData);
    bool (*MountUserArchive)(const char* title);
    bool (*RegisterNetChannel)(const char* channel, uint16_t version, SOHNetMessageFunc onMessage);
    bool (*SendNet)(const char* channel, uint32_t to, const void* data, uint32_t size);
    bool (*SetNetPeerState)(const char* channel, const void* data, uint32_t size);
    void (*ClearNetPeerState)(const char* channel);
    uint32_t (*GetNetPeerState)(uint32_t clientId, const char* channel, void* output, uint32_t capacity);
    bool (*SetNetRoomState)(const char* channel, const void* data, uint32_t size);
    void (*ClearNetRoomState)(const char* channel);
    uint32_t (*GetNetRoomState)(const char* channel, void* output, uint32_t capacity);
    bool (*IsNetConnected)(void);
    bool (*IsNetHost)(void);
    uint32_t (*GetNetOwnClientId)(void);
    uint32_t (*GetNetPeerCount)(void);
    bool (*GetNetPeerAt)(uint32_t index, SOHNetPeer* peer);
    bool (*FindNetPeer)(uint32_t clientId, SOHNetPeer* peer);
    uint32_t (*GetNetPeerIdForActor)(const Actor* actor);
    bool (*RequestNetTeleport)(uint32_t clientId);
    bool (*SummonNetPeer)(uint32_t clientId);
    bool (*StartNetRoomCountdown)(const char* owner, uint16_t seconds);
    void (*StopNetRoomCountdown)(const char* owner);
    bool (*SetCustomItemWorn)(const char* key, bool worn);
    bool (*IsCustomItemWorn)(const char* key);
    void (*SetCelShadingRamp)(float center, float softness, float highlight, float shadow, bool debugBands);
    bool (*RegisterProgressiveChain)(const SOHProgressiveChain* chain);
    uint16_t (*GetProgressiveLevel)(const char* key, SOHRandoInfBank bank);
    const char* (*GetNextProgressiveItem)(const char* key, SOHRandoInfBank bank);
    bool (*GrantLogic)(const SOHLogicGrant* grant);
    bool (*IsCustomItemFormAllowed)(const char* key);
    uint32_t (*ReadModsFolderFiles)(const char* extensions, SOHArchiveFileFunc visit, void* userData);
    bool (*IsFormSuspended)(void);
    bool (*GetNetPlayerColor)(const Actor* actor, Color_RGB8* color);
    bool (*RegisterModCounter)(const char* key, int32_t max);
    int32_t (*GetModCounter)(const char* key);
    void (*SetModCounter)(const char* key, int32_t value);
    // The key of the mod quest the loaded file belongs to, or NULL for the game's own quests.
    const char* (*GetQuest)(void);
    // The key of the quest the calling mod's manifest declares, or NULL when it declares none or the host refused it.
    const char* (*GetDeclaredQuest)(void);
    // A hook that runs whether the mod's quest is awake or asleep; on a mod without a quest, RegisterHookByName.
    bool (*RegisterPersistentHookByName)(const char* name, void* callback);
    // The Lens of Truth stays on while any owner claims it; showsCircle false reveals across the whole screen.
    bool (*RequestLens)(const char* owner, bool showsCircle);
    void (*ReleaseLens)(const char* owner);
    // The physical gamepads on a port, read past the controller mapper: SOH_GAMEPAD_* bits, SOHGamepadStick sticks.
    bool (*IsGamepadConnected)(uint8_t port);
    uint32_t (*GetGamepadButtons)(uint8_t port);
    bool (*GetGamepadStick)(uint8_t port, uint8_t stick, float* x, float* y);
    // Like PickUserFile, but the file stays on disk and the mod reads byte ranges of it until it closes it.
    bool (*OpenUserFile)(const char* title, const char* filterName, const char* filterPatterns,
                         SOHUserFileStream* file);
    bool (*ReadUserFile)(SOHUserFileStream* file, uint64_t offset, void* buffer, uint64_t size);
    void (*CloseUserFile)(SOHUserFileStream* file);
    // Lowers the game's BGM (not fanfares or sound effects) while the mod plays music of its own; see MusicDuck.h.
    bool (*RequestMusicDuck)(const char* owner, float volume, float fadeSeconds);
    void (*ReleaseMusicDuck)(const char* owner, float fadeSeconds);
    bool (*SetCustomItemIconPath)(const char* key, const char* path);
    bool (*SetCustomItemNamePath)(const char* key, const char* path);
    bool (*HasModArchiveFile)(const char* fileName);
    // A VB_* by its enum name, so one binary can ask for behaviours only some hosts have; see VanillaBehaviorNames.inc.
    bool (*HasVanillaBehavior)(const char* name);
    bool (*RegisterVBByName)(const char* name, SOHVbCallback callback);
    // "oot" here, "mm" on 2Ship: for code shared between both hosts.
    const char* (*GetHostGame)(void);
    uint32_t (*RegisterModifierButton)(const char* key, const char* label);
    const char* (*GetShownLayoutPage)(void);
    bool (*DrawPlayerPreview)(struct PlayState* play, const SOHPlayerPreview* preview);
    int32_t (*RegisterRandoCheck)(const SOHRandoCheckDefinition* definition);
    int32_t (*GetRandoCheckId)(const char* key);
    bool (*IsRandoCheckObtained)(int32_t check);
    bool (*AwardRandoCheck)(int32_t check);
    uint8_t (*GetRandoCheckItemCategory)(int32_t check);
    void (*DrawRandoItem)(int32_t randoItem, Actor* actor);
    int8_t (*RegisterOcarinaSong)(const SOHOcarinaSongDefinition* definition);
    int8_t (*FindOcarinaSong)(const char* itemKey);
} SOHModApi;

#define SOH_REGISTER_HOOK_FOR_ID(api, name, id, callback) \
    ((api)->RegisterHookForIdByName(#name, (id), (void*)SOH_CheckHook_##name(callback)))

#define SOH_REGISTER_HOOK(api, name, callback) ((api)->RegisterHookByName(#name, (void*)SOH_CheckHook_##name(callback)))
// Falls back to SOH_REGISTER_HOOK on a host without mod quests, where every hook already always runs.
#define SOH_REGISTER_PERSISTENT_HOOK(api, name, callback)                                    \
    (SOH_MOD_API_HAS(api, RegisterPersistentHookByName)                                      \
         ? (api)->RegisterPersistentHookByName(#name, (void*)SOH_CheckHook_##name(callback)) \
         : SOH_REGISTER_HOOK(api, name, callback))
#define SOH_MOD_API_MEMBER_SIZE(member) (offsetof(SOHModApi, member) + sizeof(((SOHModApi*)0)->member))
#define SOH_MOD_API_MATCHES(api) ((api) != NULL && (api)->tableSize >= SOH_MOD_API_MEMBER_SIZE(HasHook))
#define SOH_MOD_API_HAS(api, member) ((api) != NULL && (api)->tableSize >= SOH_MOD_API_MEMBER_SIZE(member))

typedef void (*SOHModSetApiFunc)(const SOHModApi* api);
typedef const SOHModRequirements* (*SOHModGetRequirementsFunc)(void);
typedef void (*SOHModInitFunc)(void);

#ifdef __cplusplus
extern "C" {
#endif

const SOHModApi* ModApi_Get(void);
bool ModApi_HasHook(const char* name);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus

#include <filesystem>
#include <string>

void ModApi_Init();
void ModLoader_LoadMods();
std::string ModLoader_DescribeTrust(const std::string& archivePath);
std::filesystem::path ModLoader_GetModsDirectory();
void ModApi_SetCurrentMod(const std::string& name);
void ModApi_ClearCurrentMod();
std::string ModApi_GetCurrentMod();
std::string ModApi_GetCatalogFingerprint();
bool ModApi_WriteRegistry(const std::filesystem::path& path);
bool ModApi_PublishHostService(const char* name, void* function);

#endif

#endif
