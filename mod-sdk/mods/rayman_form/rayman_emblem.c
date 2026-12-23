#include "rayman_emblem.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>

#include "z64items.h"

#include "rayman_anim.h"
#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_menu.h"
#include "rayman_model.h"
#include "rayman_moves.h"
#include "rayman_rom.h"

// The menu checkbox the emblem replaced.
#define LEGACY_MODE_CVAR "gMods.RaymanForm.Enabled"
#define POOL_OPTION "rayman_form.pool.emblem"
#define START_OPTION "rayman_form.start_with_emblem"
#define RANDO_OPTION_CVAR_PREFIX "gRandoSettings.Mods."
#define REMOVED_FLAG "rayman_form.removed.emblem"
// The masks page, beside the other form masks; Kamaro's cell, shared through the slot's item cycle.
#define MASK_PAGE 1
#define EMBLEM_SLOT 18
#define ICON_RESOURCE "textures/rayman_form/gRaymanEmblemIconTex"
#define ICON_BYTES (RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE * 4)
// Rayman 2's HUD life head (powerups/catalog.md icon table).
#define MATERIAL_LIFE_HEAD 0x80DC
// life_upgrade.md: 199 starts a power-up's blink, 196 sounds as it is granted.
#define SOUND_TRANSFORM 199
#define SOUND_APPEAR 196
#define ITEM_FIGURE_LEVEL "Learn_10"
#define ITEM_FIGURE_SIZE 0.3f
#define ITEM_SPIN_PER_FRAME 0x300
#define FIRST_C_BUTTON 1
#define LAST_C_BUTTON 3
#define UNTRANSFORMABLE_STATES                                                                                      \
    (PLAYER_STATE1_LOADING | PLAYER_STATE1_TALKING | PLAYER_STATE1_DEAD | PLAYER_STATE1_GETTING_ITEM |               \
     PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_HANGING_OFF_LEDGE | PLAYER_STATE1_CLIMBING_LEDGE |                 \
     PLAYER_STATE1_FIRST_PERSON | PLAYER_STATE1_CLIMBING_LADDER | PLAYER_STATE1_ON_HORSE | PLAYER_STATE1_DAMAGED |   \
     PLAYER_STATE1_IN_WATER | PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE)

static const uint16_t kCButtons[LAST_C_BUTTON + 1] = { 0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT };
static const char* const kOffOn[] = { "Off", "On" };
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" ICON_RESOURCE;
static const ALIGN_ASSET(2) char sNameTex[] = "__OTR__textures/rayman_form/gRaymanEmblemNameTex";

static const SOHModApi* sApi;
static bool sHasRandoFlags;
static const RaymanFigure* sItemFigure;
static bool sIsAppearRequested;
static bool sIsIconPainted;
static bool sIsRaymanMissing;
static uint32_t sLastToggleFrame;

bool RaymanEmblem_IsEmblemKey(const char* key) {
    return key != NULL && strcmp(key, RAYMAN_EMBLEM_ITEM_KEY) == 0;
}

static bool IsRaymanLoadable(void) {
    return RaymanRom_LoadOnce() && RaymanModel_LoadOnce();
}

// As Majora's Mask's transformation masks: on firm ground only, and never while the game holds the player.
static bool CanTransform(Player* player, PlayState* play) {
    const bool isOnGround = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;

    if (!isOnGround || (player->stateFlags1 & UNTRANSFORMABLE_STATES) || Player_InCsMode(play)) {
        return false;
    }
    return IsRaymanLoadable();
}

// Rayman's own button read and the game's C press can both land on one frame; only the first toggles.
static void ToggleRayman(PlayState* play, Player* player) {
    if (sLastToggleFrame == play->state.frames) {
        return;
    }
    sLastToggleFrame = play->state.frames;
    sIsAppearRequested = !sApi->IsFormActive(RAYMAN_FORM_KEY);
    if (!sApi->ToggleForm(RAYMAN_FORM_KEY)) {
        sIsAppearRequested = false;
        return;
    }
    RaymanAudio_PlayBankSound(SOUND_TRANSFORM, 1.0f);
}

// A save can come back as Rayman before anything read the ROM, and the model is built only once it is in.
void RaymanEmblem_EnterForm(PlayState* play, Player* player) {
    RaymanBody_Reset(play, player);
    sIsRaymanMissing = !IsRaymanLoadable();
    if (!sIsAppearRequested) {
        return;
    }
    sIsAppearRequested = false;
    RaymanBody_Appear();
    RaymanAudio_PlayBankSound(SOUND_APPEAR, 1.0f);
}

// The form cannot be left from inside its own onEnter, so a save made as Rayman without the ROM leaves it next frame.
static void LeaveIfRaymanMissing(void) {
    if (!sIsRaymanMissing) {
        return;
    }
    sIsRaymanMissing = false;
    sApi->SetActiveForm(NULL);
}

bool RaymanEmblem_TakeButtonPress(PlayState* play, Player* player, Input* input) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (!(input->press.button & kCButtons[button]) ||
            !RaymanEmblem_IsEmblemKey(sApi->GetEquippedCustomItem(button))) {
            continue;
        }
        input->press.button &= ~kCButtons[button];
        input->cur.button &= ~kCButtons[button];
        if (CanTransform(player, play) && !sApi->IsFormSuspended()) {
            ToggleRayman(play, player);
        }
        return true;
    }
    return false;
}

static void PaintIcon(void) {
    uint8_t* icon = ResourceGetDataByName(ICON_RESOURCE);

    sIsIconPainted = true;
    if (icon == NULL || ResourceGetTexSizeByName(ICON_RESOURCE) < ICON_BYTES || !RaymanRom_LoadOnce()) {
        return;
    }
    RaymanModel_PaintMaterialIcon(MATERIAL_LIFE_HEAD, 0, false, icon);
}

static bool IsEmblemOnCButton(void) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (RaymanEmblem_IsEmblemKey(sApi->GetEquippedCustomItem(button))) {
            return true;
        }
    }
    return false;
}

// The icon comes from the player's ROM, which is read only once something shows Rayman's art.
static void PaintIconWhenShown(void) {
    if (sIsIconPainted || gPlayState == NULL) {
        return;
    }
    if (RaymanRom_IsLoaded() || gPlayState->pauseCtx.state != 0 || IsEmblemOnCButton()) {
        PaintIcon();
    }
}

static void PaintIconBeforeTextbox(Actor* actor, PlayState* play, GetItemEntry* entry, const char** key) {
    if (!sIsIconPainted && RaymanEmblem_IsEmblemKey(*key)) {
        PaintIcon();
    }
}

static bool IsGivenWithoutFinding(void) {
    if (!IS_RANDO) {
        return true;
    }
    return SOH_MOD_API_HAS(sApi, GetRandoOption) && sApi->GetRandoOption(START_OPTION) != 0;
}

static bool IsRemovedFromSave(void) {
    return sHasRandoFlags && sApi->GetRandoFlag(REMOVED_FLAG);
}

// Giving it again on every scene covers files made before the mod; only the save editor takes it away for good.
static void GiveEmblemIfDue(int16_t sceneNum) {
    if (IsGivenWithoutFinding() && !IsRemovedFromSave() && !sApi->IsCustomItemOwned(RAYMAN_EMBLEM_ITEM_KEY)) {
        sApi->SetCustomItemOwned(RAYMAN_EMBLEM_ITEM_KEY, true);
    }
}

bool RaymanEmblem_IsOwned(void) {
    return sApi->IsCustomItemOwned(RAYMAN_EMBLEM_ITEM_KEY);
}

static void UnequipEmblem(void) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (RaymanEmblem_IsEmblemKey(sApi->GetEquippedCustomItem(button))) {
            sApi->UnequipCustomItem(button);
        }
    }
}

void RaymanEmblem_SetOwned(bool isOwned) {
    if (sHasRandoFlags) {
        sApi->SetRandoFlag(REMOVED_FLAG, !isOwned);
    }
    if (!isOwned && sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        sApi->SetActiveForm(NULL);
    }
    if (!isOwned) {
        UnequipEmblem();
    }
    sApi->SetCustomItemOwned(RAYMAN_EMBLEM_ITEM_KEY, isOwned);
}

const uint8_t* RaymanEmblem_GetIcon(void) {
    if (!RaymanRom_IsLoaded()) {
        return NULL;
    }
    if (!sIsIconPainted) {
        PaintIcon();
    }
    return ResourceGetDataByName(ICON_RESOURCE);
}

// Rayman himself, standing and turning; loaded once and kept for good.
static void DrawItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure(ITEM_FIGURE_LEVEL, RAYMAN_FAMILY);
    }
    if (sItemFigure == NULL || !RaymanAnim_EvaluatePose(RAYMAN_ANIM_IDLE, play->gameplayFrames, &pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, sItemFigure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

static void RegisterItem(void) {
    static const SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .flags = SOH_CUSTOM_ITEM_RANDO_ADVANCEMENT | SOH_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY,
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_EMBLEM_ITEM_KEY,
        .hintKey = RAYMAN_EMBLEM_ITEM_KEY,
        .progressionGroup = "",
        .poolCountOption = POOL_OPTION,
        .poolModeOption = START_OPTION,
        .poolModeValue = 1,
        .poolModeInvert = true,
    };
    SOHCustomItemDefinition emblem = Z64Items_Define(RAYMAN_EMBLEM_ITEM_KEY, sIconTex, sNameTex);

    emblem.displayName = "Rayman's Emblem";
    Z64Items_SetButtons(&emblem, SOH_CUSTOM_ITEM_C_BUTTON);
    emblem.flags |= SOH_CUSTOM_ITEM_INSTANT;
    Z64Items_SetPlacement(&emblem, MASK_PAGE, EMBLEM_SLOT, 0);
    Z64Items_SetTextbox(&emblem, "You got %rRayman's Emblem%w!&The sign of the hero without&arms or legs.^"
                                 "Set it to %y\xA1%w and press it on firm&ground to become %rRayman%w.&"
                                 "Press it again to be Link.");
    Z64Items_SetPauseText(&emblem, "%rRayman's Emblem&%wPress %y\xA1%w on firm ground to&become Rayman. "
                                   "Press it again&to be Link.");
    emblem.getItemEntry.drawFunc = DrawItem;
    Z64Items_SetCanUse(&emblem, CanTransform);
    Z64Items_SetAction(&emblem, ToggleRayman, NULL);
    Z64Items_SetLogic(&emblem, &sLogic);
    if (!Z64Items_Register(sApi, &emblem)) {
        sApi->Log("Could not register " RAYMAN_EMBLEM_ITEM_KEY);
    }
}

typedef struct EmblemOption {
    const char* key;
    const char* cvar;
    const char* label;
    const char* tooltip;
    uint8_t defaultValue;
} EmblemOption;

static const EmblemOption kOptions[] = {
    { POOL_OPTION, RANDO_OPTION_CVAR_PREFIX POOL_OPTION, "Rayman's Emblem in pool",
      "Rayman's Emblem: the mask-like item that turns Link into Rayman and back. Set it to a C button and press it "
      "on firm ground.\n\nOn: the seed hides it, and Link can become Rayman only once he finds it. Off, without "
      "\"Start With Rayman's Emblem\", the seed has no Rayman at all. Outside the randomizer every file has it.",
      1 },
    { START_OPTION, RANDO_OPTION_CVAR_PREFIX START_OPTION, "Start With Rayman's Emblem",
      "Link starts the randomizer file with Rayman's Emblem, so he can be Rayman from the start; the seed then hides "
      "none.", 0 },
};

static void RegisterRandoOption(const EmblemOption* entry) {
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    option.key = entry->key;
    option.label = entry->label;
    option.tooltip = entry->tooltip;
    option.values = kOffOn;
    option.valueCount = ARRAY_COUNT(kOffOn);
    option.defaultValue = entry->defaultValue;
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    sApi->RegisterRandoOption(&option);
}

void RaymanEmblem_Register(const SOHModApi* api) {
    sApi = api;
    CVarClear(LEGACY_MODE_CVAR);
    if (!SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        return;
    }
    const bool hasRandoOptions = SOH_MOD_API_HAS(api, RegisterRandoOption);

    for (int32_t index = 0; hasRandoOptions && index < ARRAY_COUNT(kOptions); index++) {
        RegisterRandoOption(&kOptions[index]);
    }
    sHasRandoFlags = SOH_MOD_API_HAS(api, SetRandoFlag);
    if (sHasRandoFlags) {
        api->RegisterRandoFlag(REMOVED_FLAG);
    }
    RegisterItem();
    SOH_REGISTER_HOOK(api, OnSceneInit, GiveEmblemIfDue);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, PaintIconWhenShown);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, LeaveIfRaymanMissing);
    SOH_REGISTER_HOOK(api, OnResolveCustomGetItem, PaintIconBeforeTextbox);
}

void RaymanEmblem_RegisterMenu(const SOHModApi* api) {
    for (int32_t index = 0; index < ARRAY_COUNT(kOptions); index++) {
        SOHModMenuWidget widget =
            RaymanMenu_MakeWidget(RAYMAN_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, kOptions[index].label);

        widget.cvar = kOptions[index].cvar;
        widget.tooltip = kOptions[index].tooltip;
        widget.defaultInt = kOptions[index].defaultValue;
        api->RegisterMenuWidget(&widget);
    }
}
