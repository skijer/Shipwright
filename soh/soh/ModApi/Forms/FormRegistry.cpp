#include "FormRegistry.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <spdlog/spdlog.h>
#include <ship/Context.h>
#include <ship/debug/Console.h>

#include "soh/SaveManager.h"
#include "soh/ModApi/ConsoleArguments.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ModApi/Player/PlayerHookTypes.h"
#include "soh/ModApi/PlayerInput/PlayerInput.h"
#include "soh/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "soh/ModApi/CustomEquipRegistry/CustomEquipRegistry.h"
#include "soh/ModApi/Forms/FormTransform.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/Forms/FormModel.h"

extern "C" {
#include "macros.h"
#include "functions.h"
#include "variables.h"
extern PlayState* gPlayState;
void Player_ResetMeleeWeaponColliders(PlayState* play, Player* player);
s32 Player_TryTakeoverInteraction(PlayState* play, Player* player);
s32 Player_IsDrivenByGame(PlayState* play, Player* player);
}

namespace {

constexpr const char* SaveSection = "forms";

// Published by mm_assets, which owns the Majora's Mask voices.
constexpr const char* SongJingleService = "mm.ocarina.jingle";
constexpr const char* OcarinaNoteService = "mm.ocarina.note";

struct RegisteredForm {
    std::string owner;
    std::string key;
    std::string label;
    std::string item;
    std::string modelPath;
    SOHFormDefinition definition = {};
    std::vector<SOHFormActionOverride> actions;
    std::vector<SOHFormAnimOverride> anims;
    PlayerAgeProperties body = {};
};

std::deque<RegisteredForm> sForms;
std::unordered_map<std::string, RegisteredForm*> sFormsByKey;
RegisteredForm* sActiveForm = nullptr;
std::string sPendingForm;
std::string sCurrentMod;
bool sIsTakeoverSuspended = false;

Player* GetPlayer() {
    return gPlayState == nullptr ? nullptr : GET_PLAYER(gPlayState);
}

bool IsActiveKind(SOHFormKind kind) {
    return sActiveForm != nullptr && sActiveForm->definition.kind == kind;
}

RegisteredForm* FindForm(const char* key) {
    if (key == nullptr) {
        return nullptr;
    }
    auto form = sFormsByKey.find(key);
    return form == sFormsByKey.end() ? nullptr : form->second;
}

bool IsFormItemOwned(const RegisteredForm* form) {
    return form->item.empty() || CustomItemRegistry_IsOwned(form->item.c_str());
}

const SOHFormDefinition* ActiveDefinition() {
    return sActiveForm == nullptr ? nullptr : &sActiveForm->definition;
}

// The Majora's Mask synthesizer reads the bend for as long as the note sounds.
float sSongVoiceBend = 1.0f;
uint8_t sSongVoicePitch = OCARINA_PITCH_NONE;

bool SingInFormVoice(const SOHFormDefinition& form, uint8_t pitch, float bendFreq) {
    if (form.singOcarinaNote != nullptr) {
        form.singOcarinaNote(pitch, bendFreq);
        return true;
    }
    auto sing = reinterpret_cast<bool (*)(uint8_t, uint8_t, float*)>(ModApi_Get()->FindService(OcarinaNoteService));
    if (form.songVoice == 0 || sing == nullptr) {
        return false;
    }
    sSongVoiceBend = bendFreq;
    if (pitch != sSongVoicePitch) {
        sSongVoicePitch = pitch;
        sing(form.songVoice, pitch, &sSongVoiceBend);
    }
    return true;
}

constexpr int32_t EquipTypeCount = 4;
constexpr uint8_t FirstItemButton = 1;
constexpr uint8_t ButtonCount = 8;

struct StashedLoadout {
    std::array<bool, EquipTypeCount> hasEquip{};
    std::array<uint16_t, EquipTypeCount> equip{};
    uint8_t buttonB = ITEM_NONE;
    bool swordless = false;
    std::array<bool, ButtonCount> hasButton{};
    std::array<uint8_t, ButtonCount> buttonSlot{};
    std::array<std::string, ButtonCount> buttonKey{};
    std::array<std::string, EquipTypeCount> wornKey{};
};

StashedLoadout sStash;

uint8_t SwordItemFor(uint16_t swordValue) {
    switch (swordValue) {
        case EQUIP_VALUE_SWORD_KOKIRI:
            return ITEM_SWORD_KOKIRI;
        case EQUIP_VALUE_SWORD_MASTER:
            return ITEM_SWORD_MASTER;
        case EQUIP_VALUE_SWORD_BIGGORON:
            return ITEM_SWORD_BGS;
        default:
            return ITEM_NONE;
    }
}

void ChangeSword(uint16_t swordValue) {
    Inventory_ChangeEquipment(EQUIP_TYPE_SWORD, swordValue);
    gSaveContext.equips.buttonItems[0] = SwordItemFor(swordValue);
    if (swordValue == EQUIP_VALUE_SWORD_NONE) {
        Flags_SetInfTable(INFTABLE_SWORDLESS);
    } else {
        Flags_UnsetInfTable(INFTABLE_SWORDLESS);
    }
}

bool EnforceEquipment(const SOHFormDefinition& form) {
    if (form.resolveEquipment == nullptr) {
        return false;
    }
    bool changed = false;

    for (int32_t type = 0; type < EquipTypeCount; type++) {
        const uint16_t current = CUR_EQUIP_VALUE(type);
        const uint16_t wanted = form.resolveEquipment(type, current);
        if (wanted == current) {
            continue;
        }
        const bool isLinksPiece = !sStash.hasEquip[type];
        if (isLinksPiece) {
            sStash.hasEquip[type] = true;
            sStash.equip[type] = current;
        }
        if (type == EQUIP_TYPE_SWORD) {
            if (isLinksPiece) {
                sStash.buttonB = gSaveContext.equips.buttonItems[0];
                sStash.swordless = Flags_GetInfTable(INFTABLE_SWORDLESS);
            }
            ChangeSword(wanted);
        } else {
            Inventory_ChangeEquipment(static_cast<s16>(type), wanted);
        }
        changed = true;
    }
    return changed;
}

bool IsFormItem(const char* key) {
    return key != nullptr &&
           std::any_of(sForms.begin(), sForms.end(), [key](const RegisteredForm& form) { return form.item == key; });
}

bool IsEquipSlotFixed(const SOHFormDefinition& form, int32_t equipType) {
    return form.resolveEquipment != nullptr &&
           form.resolveEquipment(equipType, 1) == form.resolveEquipment(equipType, 2);
}

void StashWornCustomEquipment(const SOHFormDefinition& form) {
    for (int32_t type = 0; type < EquipTypeCount; type++) {
        const char* worn = CustomEquipRegistry_GetWorn(static_cast<uint8_t>(type));
        if (worn == nullptr || worn[0] == '\0' || !IsEquipSlotFixed(form, type)) {
            continue;
        }
        sStash.wornKey[type] = worn;
        CustomEquipRegistry_TakeOff(static_cast<uint8_t>(type));
    }
}

bool EnforceButtons(const RegisteredForm& form) {
    if (form.definition.allowsButtonItem == nullptr) {
        return false;
    }
    bool changed = false;

    for (uint8_t button = FirstItemButton; button < ButtonCount; button++) {
        const uint8_t item = gSaveContext.equips.buttonItems[button];
        const char* key = CustomItemRegistry_GetEquippedKey(button);
        if (item == ITEM_NONE || IsFormItem(key) || form.definition.allowsButtonItem(item, key)) {
            continue;
        }
        sStash.hasButton[button] = true;
        sStash.buttonSlot[button] = gSaveContext.equips.cButtonSlots[button - 1];
        sStash.buttonKey[button] = key != nullptr ? key : "";
        if (key != nullptr) {
            CustomItemRegistry_Unequip(button);
        }
        gSaveContext.equips.buttonItems[button] = ITEM_NONE;
        gSaveContext.equips.cButtonSlots[button - 1] = SLOT_NONE;
        changed = true;
    }
    return changed;
}

void RefreshEquipment(Player* player) {
    if (player != nullptr && gPlayState != nullptr) {
        Player_SetEquipmentData(gPlayState, player);
    }
}

void EnforceLoadout(Player* player) {
    if (sActiveForm == nullptr) {
        return;
    }
    const bool equipmentChanged = EnforceEquipment(sActiveForm->definition);
    const bool buttonsChanged = EnforceButtons(*sActiveForm);
    if (!equipmentChanged && !buttonsChanged) {
        return;
    }
    SPDLOG_INFO("[FormRegistry] '{}' took off what it does not allow", sActiveForm->key);
    RefreshEquipment(player);
}

void RefreshAgeProperties(Player* player) {
    if (player != nullptr) {
        player->ageProperties = Player_ResolveAgeProperties(player);
    }
}

void RestoreButton(uint8_t button) {
    if (!sStash.buttonKey[button].empty()) {
        CustomItemRegistry_Equip(button, sStash.buttonKey[button].c_str());
    } else {
        const uint8_t slot = sStash.buttonSlot[button];
        const uint8_t item = slot == SLOT_NONE ? ITEM_NONE : gSaveContext.inventory.items[slot];
        if (item == ITEM_NONE) {
            return;
        }
        gSaveContext.equips.buttonItems[button] = item;
        gSaveContext.equips.cButtonSlots[button - 1] = slot;
    }
    if (gPlayState != nullptr) {
        Interface_LoadItemIcon1(gPlayState, button);
    }
}

void RestoreLoadout(Player* player) {
    bool restored = false;

    for (int32_t type = 0; type < EquipTypeCount; type++) {
        if (!sStash.hasEquip[type]) {
            continue;
        }
        if (type == EQUIP_TYPE_SWORD) {
            Inventory_ChangeEquipment(EQUIP_TYPE_SWORD, sStash.equip[type]);
            gSaveContext.equips.buttonItems[0] = sStash.buttonB;
            if (sStash.swordless) {
                Flags_SetInfTable(INFTABLE_SWORDLESS);
            } else {
                Flags_UnsetInfTable(INFTABLE_SWORDLESS);
            }
        } else {
            Inventory_ChangeEquipment(static_cast<s16>(type), sStash.equip[type]);
        }
        restored = true;
    }
    for (int32_t type = 0; type < EquipTypeCount; type++) {
        if (!sStash.wornKey[type].empty()) {
            CustomEquipRegistry_Wear(sStash.wornKey[type].c_str());
            restored = true;
        }
    }
    for (uint8_t button = FirstItemButton; button < ButtonCount; button++) {
        if (sStash.hasButton[button]) {
            RestoreButton(button);
            restored = true;
        }
    }
    sStash = {};
    if (!restored) {
        return;
    }

    SPDLOG_INFO("[FormRegistry] Gave Link back what the form took off");
    RefreshEquipment(player);
    if (gPlayState != nullptr && gSaveContext.equips.buttonItems[0] != ITEM_NONE) {
        Interface_LoadItemIcon1(gPlayState, 0);
    }
}

void ExitActiveForm() {
    if (sActiveForm == nullptr) {
        return;
    }
    RegisteredForm* leaving = sActiveForm;
    sActiveForm = nullptr;
    FormModel_SetActive(nullptr);
    PlayerInput_Release(leaving->key.c_str());
    Player* player = GetPlayer();
    if (player != nullptr && leaving->definition.onExit != nullptr) {
        leaving->definition.onExit(gPlayState, player);
    }
    if (player != nullptr) {
        Player_ResetMeleeWeaponColliders(gPlayState, player);
    }
    RefreshAgeProperties(player);
    RestoreLoadout(player);
}

void EnterForm(RegisteredForm* form) {
    Player* player = GetPlayer();
    if (player == nullptr) {
        sPendingForm = form->key;
        return;
    }
    sPendingForm.clear();
    sActiveForm = form;
    FormModel_SetActive(&form->definition);
    if (form->definition.blockedButtons != 0) {
        PlayerInput_Block(form->key.c_str(), form->definition.blockedButtons, false);
    }
    RefreshAgeProperties(player);
    StashWornCustomEquipment(form->definition);
    EnforceLoadout(player);
    if (form->definition.onEnter != nullptr) {
        form->definition.onEnter(gPlayState, player);
    }
}

bool IsValidDefinition(const SOHFormDefinition* definition) {
    if (definition == nullptr || definition->structSize < SOH_FORM_DEFINITION_MIN_SIZE || definition->key == nullptr ||
        definition->key[0] == '\0' || definition->label == nullptr || definition->kind > SOH_FORM_KIND_TAKEOVER) {
        SPDLOG_ERROR("[FormRegistry] Invalid form definition");
        return false;
    }
    if (sFormsByKey.contains(definition->key)) {
        SPDLOG_ERROR("[FormRegistry] Form '{}' is already registered", definition->key);
        return false;
    }
    if ((definition->actionCount != 0 && definition->actions == nullptr) ||
        (definition->animCount != 0 && definition->anims == nullptr)) {
        SPDLOG_ERROR("[FormRegistry] Form '{}' declares overrides without a table", definition->key);
        return false;
    }
    for (uint32_t i = 0; i < definition->actionCount; i++) {
        const SOHFormActionOverride& action = definition->actions[i];
        if (action.action < 0 || action.action >= SOH_PLAYER_ACTION_MAX || action.run == nullptr) {
            SPDLOG_ERROR("[FormRegistry] Form '{}' has an invalid action override {}", definition->key, i);
            return false;
        }
    }
    for (uint32_t i = 0; i < definition->animCount; i++) {
        const SOHFormAnimOverride& anim = definition->anims[i];
        if (anim.group < 0 || anim.group >= PLAYER_ANIMGROUP_MAX || anim.animType < SOH_FORM_ANIM_TYPE_ALL ||
            anim.animType >= PLAYER_ANIMTYPE_MAX || anim.anim == nullptr) {
            SPDLOG_ERROR("[FormRegistry] Form '{}' has an invalid animation override {}", definition->key, i);
            return false;
        }
    }
    return true;
}

void RunActionOverride(PlayState* play, Player* player, int32_t action, bool* consumed, bool* startedAction) {
    if (*consumed || sActiveForm == nullptr) {
        return;
    }
    for (const SOHFormActionOverride& override : sActiveForm->actions) {
        if (override.action != action) {
            continue;
        }
        const int32_t result = override.run(play, player);
        if (result == SOH_FORM_ACTION_VANILLA) {
            return;
        }
        *consumed = true;
        *startedAction = result == SOH_FORM_ACTION_STARTED;
        return;
    }
}

void ResolveAnimOverride(int32_t group, int32_t animType, LinkAnimationHeader** anim) {
    if (sActiveForm == nullptr) {
        return;
    }
    for (const SOHFormAnimOverride& override : sActiveForm->anims) {
        if (override.group == group && (override.animType == SOH_FORM_ANIM_TYPE_ALL || override.animType == animType)) {
            *anim = override.anim;
            return;
        }
    }
}

bool IsLocalPlayerInForm(Player* player) {
    return sActiveForm != nullptr && player == GetPlayer();
}

void ResolveBody(Player* player, PlayerAgeProperties** properties) {
    if (IsLocalPlayerInForm(player) && sActiveForm->definition.body != nullptr) {
        *properties = &sActiveForm->body;
    }
}

void ResolveHeight(Player* player, float* height) {
    if (IsLocalPlayerInForm(player) && sActiveForm->definition.height > 0.0f) {
        *height = sActiveForm->definition.height;
    }
}

void ResolveMotionScale(Player* player, int32_t kind, float* scale) {
    if (IsLocalPlayerInForm(player) && sActiveForm->definition.motionScale > 0.0f) {
        *scale *= sActiveForm->definition.motionScale;
    }
}

void UpdateForms() {
    Player* player = GetPlayer();
    if (player == nullptr) {
        return;
    }
    if (!sPendingForm.empty()) {
        RegisteredForm* pending = FindForm(sPendingForm.c_str());
        if (pending == nullptr || !IsFormItemOwned(pending)) {
            SPDLOG_WARN("[FormRegistry] Saved form '{}' is not available; staying as Link", sPendingForm);
            sPendingForm.clear();
        } else {
            EnterForm(pending);
        }
    }
    if (sActiveForm != nullptr && !IsFormItemOwned(sActiveForm)) {
        ExitActiveForm();
        return;
    }
    EnforceLoadout(player);
    if (IsActiveKind(SOH_FORM_KIND_LINK) && sActiveForm->definition.update != nullptr) {
        sActiveForm->definition.update(gPlayState, player);
    }
}

// While the game drives the player, or once a handler takes an interaction, vanilla's action func runs this frame.
void DriveTakeoverFrame(GIVanillaBehavior flag, bool* should, va_list originalArgs) {
    va_list args;
    va_copy(args, originalArgs);
    Player* player = va_arg(args, Player*);
    va_end(args);
    if (!IsActiveKind(SOH_FORM_KIND_TAKEOVER) || player != GetPlayer()) {
        return;
    }
    sIsTakeoverSuspended =
        Player_IsDrivenByGame(gPlayState, player) || Player_TryTakeoverInteraction(gPlayState, player);
    if (!sIsTakeoverSuspended) {
        *should = false;
    }
    if (sActiveForm->definition.update != nullptr) {
        sActiveForm->definition.update(gPlayState, player);
    }
}

void DrawTakeoverForm(Actor* actor, PlayState* play, bool* drawVanilla) {
    if (IsActiveKind(SOH_FORM_KIND_TAKEOVER) && sActiveForm->definition.draw != nullptr) {
        *drawVanilla = false;
        sActiveForm->definition.draw(play, (Player*)actor);
    }
}

void DrawLinkFormOverlay(Actor* actor, PlayState* play) {
    if (IsActiveKind(SOH_FORM_KIND_LINK) && sActiveForm->definition.draw != nullptr) {
        sActiveForm->definition.draw(play, (Player*)actor);
    }
}

std::string StashKey(const char* field, int32_t index) {
    return std::string("stash") + field + std::to_string(index);
}

void SaveStash() {
    SaveManager::Instance->SaveData("stashButtonB", sStash.buttonB);
    SaveManager::Instance->SaveData("stashSwordless", sStash.swordless);
    for (int32_t type = 0; type < EquipTypeCount; type++) {
        SaveManager::Instance->SaveData(StashKey("HasEquip", type), sStash.hasEquip[type]);
        SaveManager::Instance->SaveData(StashKey("Equip", type), sStash.equip[type]);
        SaveManager::Instance->SaveData(StashKey("WornKey", type), sStash.wornKey[type]);
    }
    for (int32_t button = FirstItemButton; button < ButtonCount; button++) {
        SaveManager::Instance->SaveData(StashKey("HasButton", button), sStash.hasButton[button]);
        SaveManager::Instance->SaveData(StashKey("ButtonSlot", button), sStash.buttonSlot[button]);
        SaveManager::Instance->SaveData(StashKey("ButtonKey", button), sStash.buttonKey[button]);
    }
}

void LoadStash() {
    sStash = {};
    SaveManager::Instance->LoadData("stashButtonB", sStash.buttonB, static_cast<uint8_t>(ITEM_NONE));
    SaveManager::Instance->LoadData("stashSwordless", sStash.swordless, false);
    for (int32_t type = 0; type < EquipTypeCount; type++) {
        SaveManager::Instance->LoadData(StashKey("HasEquip", type), sStash.hasEquip[type], false);
        SaveManager::Instance->LoadData(StashKey("Equip", type), sStash.equip[type], static_cast<uint16_t>(0));
        SaveManager::Instance->LoadData(StashKey("WornKey", type), sStash.wornKey[type], std::string());
    }
    for (int32_t button = FirstItemButton; button < ButtonCount; button++) {
        SaveManager::Instance->LoadData(StashKey("HasButton", button), sStash.hasButton[button], false);
        SaveManager::Instance->LoadData(StashKey("ButtonSlot", button), sStash.buttonSlot[button],
                                        static_cast<uint8_t>(SLOT_NONE));
        SaveManager::Instance->LoadData(StashKey("ButtonKey", button), sStash.buttonKey[button], std::string());
    }
}

void ResetSaveState(bool isDebug) {
    sStash = {};
    ExitActiveForm();
    sPendingForm.clear();
}

void SaveState(const SaveContext& saveContext, int sectionId, bool fullSave) {
    std::string active = sActiveForm != nullptr ? sActiveForm->key : sPendingForm;
    SaveManager::Instance->SaveData("active", active);
    SaveStash();
}

void LoadState() {
    sActiveForm = nullptr;
    SaveManager::Instance->LoadData("active", sPendingForm, std::string());
    LoadStash();
}

int32_t FormCommand(std::shared_ptr<Ship::Console> console, std::vector<std::string> args, std::string* output) {
    if (args.size() != 2) {
        if (output != nullptr) {
            *output = "Usage: form \"<key>\" | form link";
        }
        return 1;
    }
    const std::string key = ModApi_UnquoteConsoleArgument(args[1]);
    const bool toLink = key == "link";
    const bool changed = FormRegistry_SetActive(toLink ? nullptr : key.c_str());
    if (output != nullptr) {
        *output = changed ? "Form: " + key : "Unknown form " + key;
    }
    return changed ? 0 : 1;
}

} // namespace

void FormRegistry_Init() {
    FormTransform_Init();
    FormModel_Init();
    SaveManager::Instance->AddInitFunction(ResetSaveState);
    SaveManager::Instance->AddSaveFunction(SaveSection, 1, SaveState, true, SECTION_PARENT_NONE);
    SaveManager::Instance->AddLoadFunction(SaveSection, 1, LoadState);

    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerActionHandler>(RunActionOverride);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveAnim>(ResolveAnimOverride);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveAgeProperties>(ResolveBody);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerResolveHeight>(ResolveHeight);
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnPlayerResolveMotionScale>(
        SOH_PLAYER_MOTION_STICK_SPEED, ResolveMotionScale);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerUpdate>(UpdateForms);
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnVanillaBehavior>(VB_EXECUTE_PLAYER_ACTION_FUNC,
                                                                                       DriveTakeoverFrame);
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnActorDraw>(ACTOR_PLAYER, DrawTakeoverForm);
    GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnActorDrawEnd>(ACTOR_PLAYER, DrawLinkFormOverlay);

    Ship::Context::GetRawInstance()->GetConsole()->AddCommand(
        "form", { FormCommand, "Switches the player to a registered form", { { "key", Ship::ArgumentType::TEXT } } });
}

bool FormRegistry_Register(const SOHFormDefinition* definition) {
    if (!IsValidDefinition(definition)) {
        return false;
    }
    RegisteredForm& form = sForms.emplace_back();
    std::memcpy(&form.definition, definition, std::min<size_t>(definition->structSize, sizeof(form.definition)));
    form.definition.structSize = sizeof(form.definition);
    form.owner = sCurrentMod;
    form.key = definition->key;
    form.label = definition->label;
    form.item = form.definition.item == nullptr ? "" : form.definition.item;
    form.modelPath = form.definition.modelPath == nullptr ? "" : form.definition.modelPath;
    form.definition.key = form.key.c_str();
    form.definition.label = form.label.c_str();
    form.definition.item = form.item.empty() ? nullptr : form.item.c_str();
    form.definition.modelPath = form.modelPath.empty() ? nullptr : form.modelPath.c_str();
    form.actions.assign(definition->actions, definition->actions + definition->actionCount);
    form.anims.assign(definition->anims, definition->anims + definition->animCount);
    form.definition.actions = form.actions.data();
    form.definition.anims = form.anims.data();
    if (definition->body != nullptr) {
        form.body = *definition->body;
        form.definition.body = &form.body;
    }
    sFormsByKey[form.key] = &form;
    SPDLOG_INFO("[FormRegistry] Registered form '{}'", form.key);
    return true;
}

const SOHFormDefinition* FormRegistry_Find(const char* key) {
    RegisteredForm* form = FindForm(key);
    return form == nullptr ? nullptr : &form->definition;
}

uint32_t FormRegistry_GetCount(void) {
    return static_cast<uint32_t>(sForms.size());
}

const SOHFormDefinition* FormRegistry_GetAt(uint32_t index) {
    return index < sForms.size() ? &sForms[index].definition : nullptr;
}

bool FormRegistry_SetActive(const char* key) {
    if (FormTransform_IsActive()) {
        SPDLOG_WARN("[FormRegistry] Ignoring a form change while the transformation plays");
        return false;
    }
    if (key == nullptr || key[0] == '\0') {
        if (sActiveForm == nullptr) {
            sPendingForm.clear();
            return true;
        }
        if (FormTransform_Begin(ActiveDefinition(), nullptr)) {
            return true;
        }
        ExitActiveForm();
        sPendingForm.clear();
        FormTransform_PlayInstantFlash();
        return true;
    }
    RegisteredForm* form = FindForm(key);
    if (form == nullptr) {
        return false;
    }
    if (!IsFormItemOwned(form)) {
        SPDLOG_WARN("[FormRegistry] Form '{}' needs its item '{}'", form->key, form->item);
        return false;
    }
    if (form == sActiveForm) {
        return true;
    }
    if (FormTransform_Begin(ActiveDefinition(), &form->definition)) {
        return true;
    }
    ExitActiveForm();
    EnterForm(form);
    FormTransform_PlayInstantFlash();
    return true;
}

bool FormRegistry_ApplyActive(const char* key) {
    if (key == nullptr || key[0] == '\0') {
        ExitActiveForm();
        sPendingForm.clear();
        return true;
    }
    RegisteredForm* form = FindForm(key);
    if (form == nullptr) {
        return false;
    }
    if (form != sActiveForm) {
        ExitActiveForm();
        EnterForm(form);
    }
    return true;
}

bool FormRegistry_Toggle(const char* key) {
    return FormRegistry_IsActive(key) ? FormRegistry_SetActive(nullptr) : FormRegistry_SetActive(key);
}

const char* FormRegistry_GetActiveKey(void) {
    if (FormModel_IsDrawingOtherPlayer()) {
        return FormModel_GetDrawnOtherPlayerFormKey();
    }
    return sActiveForm == nullptr ? nullptr : sActiveForm->key.c_str();
}

bool FormRegistry_IsActive(const char* key) {
    const char* activeKey = FormRegistry_GetActiveKey();
    return key != nullptr && activeKey != nullptr && std::strcmp(activeKey, key) == 0;
}

bool FormRegistry_IsSuspended(void) {
    return IsActiveKind(SOH_FORM_KIND_TAKEOVER) && sIsTakeoverSuspended;
}

const char* FormRegistry_GetCurrentKey(void) {
    return sActiveForm == nullptr ? SOH_FORM_KEY_HUMAN : sActiveForm->key.c_str();
}

bool FormRegistry_IsCurrentFormIn(const char* const* formKeys, uint32_t formKeyCount) {
    if (formKeys == nullptr || formKeyCount == 0) {
        return true;
    }
    const char* currentKey = FormRegistry_GetCurrentKey();
    for (uint32_t index = 0; index < formKeyCount; index++) {
        if (std::strcmp(formKeys[index], currentKey) == 0) {
            return true;
        }
    }
    return false;
}

uint8_t FormRegistry_GetWornMask(void) {
    return sActiveForm == nullptr ? PLAYER_MASK_NONE : sActiveForm->definition.wornMask;
}

uint8_t FormRegistry_GetOcarinaInstrument(void) {
    return sActiveForm == nullptr ? OCARINA_INSTRUMENT_OFF : sActiveForm->definition.ocarinaInstrument;
}

uint8_t FormRegistry_GetSongVoice(void) {
    return sActiveForm == nullptr ? 0 : sActiveForm->definition.songVoice;
}

bool FormRegistry_PlaySongJingle(int32_t song) {
    const uint8_t voice = FormRegistry_GetSongVoice();
    if (voice == 0) {
        return false;
    }
    auto sing = reinterpret_cast<bool (*)(uint8_t, int32_t)>(ModApi_Get()->FindService(SongJingleService));
    return sing != nullptr && sing(voice, song);
}

bool FormRegistry_HasSongVoice(void) {
    const SOHFormDefinition* form = ActiveDefinition();
    if (form == nullptr) {
        return false;
    }
    return form->singOcarinaNote != nullptr ||
           (form->songVoice != 0 && ModApi_Get()->FindService(OcarinaNoteService) != nullptr);
}

bool FormRegistry_SingOcarinaNote(uint8_t pitch, float bendFreq) {
    const SOHFormDefinition* form = ActiveDefinition();
    if (form == nullptr || (form->singOcarinaNote == nullptr && form->ocarinaInstrument != OCARINA_INSTRUMENT_OFF)) {
        return false;
    }
    return SingInFormVoice(*form, pitch, bendFreq);
}

void FormRegistry_SingSongNote(uint8_t pitch, float bendFreq) {
    const SOHFormDefinition* form = ActiveDefinition();
    if (form != nullptr) {
        SingInFormVoice(*form, pitch, bendFreq);
    }
}

bool FormRegistry_IsEquipSlotFixed(int32_t equipType) {
    const SOHFormDefinition* form = ActiveDefinition();
    return form != nullptr && equipType >= 0 && equipType < EquipTypeCount && IsEquipSlotFixed(*form, equipType);
}

void FormRegistry_SetCurrentMod(const std::string& name) {
    sCurrentMod = name;
}

std::string FormRegistry_GetOwner(const char* key) {
    const RegisteredForm* form = FindForm(key);
    return form == nullptr ? std::string() : form->owner;
}
