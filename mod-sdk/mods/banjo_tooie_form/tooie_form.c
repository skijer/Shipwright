#include <stdbool.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "bk_rom.h"
#include "tooie_action_hud.h"
#include "tooie_ailments.h"
#include "tooie_attacks.h"
#include "tooie_audio.h"
#include "tooie_blaster_walk.h"
#include "tooie_body.h"
#include "tooie_camera.h"
#include "tooie_character.h"
#include "tooie_catch.h"
#include "tooie_clamber.h"
#include "tooie_climb.h"
#include "tooie_crawl.h"
#include "tooie_debug.h"
#include "tooie_drops.h"
#include "tooie_eggs.h"
#include "tooie_first_person.h"
#include "tooie_form_traits.h"
#include "tooie_fx.h"
#include "tooie_gimmicks.h"
#include "tooie_health.h"
#include "tooie_hud.h"
#include "tooie_input.h"
#include "tooie_item.h"
#include "tooie_item_buttons.h"
#include "tooie_jiggy_morph.h"
#include "tooie_lava.h"
#include "tooie_icon_paint.h"
#include "tooie_move_icons.h"
#include "tooie_mirror_shield.h"
#include "tooie_mumbo_pads.h"
#include "tooie_net.h"
#include "tooie_ocarina_voice.h"
#include "tooie_pause_forms.h"
#include "tooie_rando.h"
#include "tooie_rom.h"
#include "tooie_shock_pads.h"
#include "tooie_save_editor.h"
#include "tooie_status.h"
#include "tooie_story_eggs.h"
#include "tooie_story_gates.h"
#include "tooie_story_wind.h"
#include "tooie_story_items.h"
#include "tooie_story_show.h"
#include "tooie_claw_trail.h"
#include "tooie_super_attack.h"
#include "tooie_swim.h"
#include "tooie_takeover.h"
#include "tooie_taxi.h"
#include "tooie_transform.h"
#include "tooie_unlock_menu.h"
#include "tooie_unlocks.h"

#define TOOIE_MODE_CVAR "gMods.BanjoTooieForm.Enabled"
#define TOOIE_MENU_SECTION "Mods"
#define TOOIE_MENU_SIDEBAR "Banjo-Tooie"
#define TOOIE_MENU_PAGE_CVAR "gMods.Menu.Page"
#define RETIRED_CONTROL_SCHEME_CVAR "gMods.BanjoTooieForm.ControlScheme"
#define TOOIE_MENU_CONFIG_COLUMN 0
#define TOOIE_MENU_UNLOCKS_COLUMN 1
#define TOOIE_MENU_COLUMN_COUNT 2
// Banjo reads these himself; the game's own player must not also jump, target, shield or use items with them, except
// for the item press TooieItemButtons hands back.
#define TOOIE_OWNED_BUTTONS                                                                                       \
    (BTN_A | BTN_B | BTN_Z | BTN_R | BTN_L | BTN_CUP | BTN_CDOWN | BTN_CLEFT | BTN_CRIGHT | BTN_DUP | BTN_DDOWN | \
     BTN_DLEFT | BTN_DRIGHT)

static const char* const sRequiredHooks[] = { "OnGameFrameUpdate",   "OnActorPlaySfx",       "OnPlayerFilterInput",
                                              "OnCameraResolveView", "OnPlayDrawEnd",        "OnInterfaceUpdate",
                                              "OnInterfaceDrawEnd",  "OnSceneInit",          "OnPlayerHealthChange",
                                              "OnPlayerUpdate",      "OnPlayerActionHandler" };
static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };
static const SOHModApi* sApi;

// Banjo grip-grabs ledges and climbs ladders and vines with Banjo-Tooie's moves, so the game starts neither for Link.
static const SOHFormActionOverride kTooieActions[] = {
    { SOH_PLAYER_ACTION_LEDGE, TooieTakeover_BlockLedge },
    { SOH_PLAYER_ACTION_WALL, TooieTakeover_RunWallAction },
};

static bool IsTooieModeOn(void) {
    return CVarGetInteger(TOOIE_MODE_CVAR, 0) != 0;
}

// A is Banjo's jump, so talking, opening and lifting move to B.
static void MoveInteractionOffA(Player* player, Input* input) {
    // Held, any button struggles, as for Link.
    if (!sApi->IsFormActive(TOOIE_FORM_KEY) || TooieAilments_IsHeld(player)) {
        return;
    }
    TooieItem_TakeOffWithButton(input);

    const Input* pad = TooieInput_Read();
    const bool isInteractHeld = (pad->cur.button & BTN_B) != 0;
    const bool isInteractPressed = (pad->press.button & BTN_B) != 0;
    const uint16_t itemPress = TooieItemButtons_TakeItemPress(pad);

    input->cur.button &= ~TOOIE_OWNED_BUTTONS;
    input->press.button &= ~TOOIE_OWNED_BUTTONS;
    input->cur.button |= itemPress;
    input->press.button |= itemPress;
    // B detonates Clockwork Kazooie then; the waiting pair must not also talk to whoever stands beside it.
    if (player->textboxBtnCooldownTimer != 0 || TooieBody_IsPartnerControlled() || TooieTaxi_IsPackInUse()) {
        return;
    }
    if (isInteractHeld) {
        input->cur.button |= BTN_A;
    }
    if (isInteractPressed) {
        input->press.button |= BTN_A;
    }
}

static void MuteLinkVoice(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    if (kind == SOH_ACTOR_SFX_VOICE && sApi->IsFormActive(TOOIE_FORM_KEY)) {
        *handled = true;
    }
}

static bool sWasTooieModeOn;

// Only a change of the switch moves the player in or out, so other forms keep working while the mode is off. The
// form needs its item, so the mode hands it over.
static void FollowTooieModeSwitch(void) {
    const bool isOn = IsTooieModeOn() && TooieRom_LoadOnce();

    if (isOn == sWasTooieModeOn) {
        return;
    }
    sWasTooieModeOn = isOn;
    if (isOn) {
        TooieItem_Grant();
    }
    if (isOn != sApi->IsFormActive(TOOIE_FORM_KEY)) {
        sApi->SetActiveForm(isOn ? TOOIE_FORM_KEY : NULL);
    }
}

// Loading a file replaces the item the mode handed over before it, so the mode enters again on the loaded file.
static void ReenterTooieModeOnLoad(int32_t fileNum) {
    sWasTooieModeOn = false;
}

static void UpdateTooieForm(PlayState* play, Player* player) {
    const bool isHeld = TooieAilments_IsHeld(player);

    if (!isHeld) {
        TooieItemButtons_Use(play, player);
    }
    TooieBody_Update(play, player);
    if (!isHeld) {
        TooieTakeover_Update(play, player);
    }
}

static void RegisterForm(const SOHModApi* api) {
    SOHFormDefinition form = { 0 };

    form.structSize = sizeof(form);
    form.key = TOOIE_FORM_KEY;
    form.label = "Banjo-Tooie";
    form.kind = SOH_FORM_KIND_TAKEOVER;
    form.item = TOOIE_ITEM_KEY;
    form.actions = kTooieActions;
    form.actionCount = ARRAY_COUNT(kTooieActions);
    form.motionScale = 1.0f;
    form.onEnter = TooieBody_Reset;
    form.onExit = TooieBody_Reset;
    form.update = UpdateTooieForm;
    form.draw = TooieBody_Draw;
    form.singOcarinaNote = TooieOcarinaVoice_Sing;
    api->RegisterForm(&form);
}

static void RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    api->RegisterMenuSidebar(TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR, TOOIE_MENU_PAGE_CVAR, TOOIE_MENU_COLUMN_COUNT);
    widget.section = TOOIE_MENU_SECTION;
    widget.sidebar = TOOIE_MENU_SIDEBAR;
    widget.column = TOOIE_MENU_CONFIG_COLUMN;
    widget.type = SOH_MOD_MENU_CHECKBOX;
    widget.label = "Banjo-Tooie Mode";
    widget.cvar = TOOIE_MODE_CVAR;
    widget.tooltip = "Play as Banjo and Kazooie with Banjo-Tooie's moves. B talks and opens; C-left, C-down, C-right "
                     "and the D-pad use your items. Crouching (Z) gives them back to Banjo-Tooie's combos, and the "
                     "D-pad then puts on Turbo Trainers (up), Wading Boots (down), Springy Step Shoes (left) and Claw "
                     "Clamber Boots (right). Eggs and feathers never run out unless Banjo-Tooie Drops is on. "
                     "The pause menu's Equipment page becomes Banjo's: pick the character, Dragon Kazooie or a "
                     "transformation there.";
    api->RegisterMenuWidget(&widget);
    TooieCharacter_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieJiggyMorph_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieTransform_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieBlasterWalk_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    BkRom_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieActionHud_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieDrops_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR);
    TooieUnlockMenu_Register(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR, TOOIE_MENU_UNLOCKS_COLUMN);
    TooieRando_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR, TOOIE_MENU_UNLOCKS_COLUMN);
    TooieItem_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR, TOOIE_MENU_UNLOCKS_COLUMN);
    TooieSaveEditor_RegisterMenu(api, TOOIE_MENU_SECTION, TOOIE_MENU_SIDEBAR, TOOIE_MENU_UNLOCKS_COLUMN);
}

SOH_MOD_EXPORT void ModSetApi(const SOHModApi* api) {
    sApi = api;
}

SOH_MOD_EXPORT const SOHModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

SOH_MOD_EXPORT void ModInit(void) {
    if (!SOH_MOD_API_HAS(sApi, IsFormSuspended) || !SOH_MOD_API_HAS(sApi, ReadModsFolderFiles)) {
        return;
    }
    CVarClear(RETIRED_CONTROL_SCHEME_CVAR);
    TooieRom_Register(sApi);
    TooieUnlocks_Register(sApi);
    TooieRando_Register(sApi);
    TooieItem_Register(sApi);
    BkRom_Register(sApi);
    TooieNet_Register(sApi);
    TooieBody_Register(sApi);
    TooieItemButtons_Register(sApi);
    TooieInput_Register(sApi);
    TooieStoryItems_Register(sApi);
    TooieClawTrail_Register(sApi);
    TooieStoryGates_Register(sApi);
    TooieStoryWind_Register(sApi);
    TooieStoryEggs_Register(sApi);
    TooieMirrorShield_Register(sApi);
    TooieShockPads_Register(sApi);
    TooieAudio_Register(sApi);
    TooieEggs_Register(sApi);
    TooieAttacks_Register(sApi);
    TooieSuperAttack_Register(sApi);
    TooieTaxi_Register(sApi);
    TooieCatch_Register(sApi);
    TooieFx_Register(sApi);
    TooieClamber_Register(sApi);
    TooieClimb_Register(sApi);
    TooieCrawl_Register(sApi);
    TooieTakeover_Register(sApi);
    TooieHud_Register(sApi);
    TooieMoveIcons_Register(sApi);
    TooieIconPaint_Register(sApi);
    TooieStoryShow_Register(sApi);
    TooieHealth_Register(sApi);
    TooieDrops_Register(sApi);
    TooieSwim_Register(sApi);
    TooieLava_Register(sApi);
    TooieStatus_Register(sApi);
    TooieAilments_Register(sApi);
    TooieGimmicks_Register(sApi);
    TooieFormTraits_Register(sApi);
    TooieMumboPads_Register(sApi);
    TooieCamera_Register(sApi);
    TooieBlasterWalk_Register(sApi);
    TooieJiggyMorph_Register(sApi);
    TooiePauseForms_Register(sApi);
    RegisterForm(sApi);
    RegisterMenu(sApi);
    TooieDebug_Publish(sApi);
    SOH_REGISTER_HOOK(sApi, OnGameFrameUpdate, FollowTooieModeSwitch);
    SOH_REGISTER_HOOK(sApi, OnLoadGame, ReenterTooieModeOnLoad);
    SOH_REGISTER_HOOK(sApi, OnPlayerFilterInput, MoveInteractionOffA);
    SOH_REGISTER_HOOK(sApi, OnCameraResolveView, TooieBody_ResolveView);
    // After Banjo-Tooie's own first person, which it leaves alone.
    TooieFirstPerson_Register(sApi);
    SOH_REGISTER_HOOK_FOR_ID(sApi, OnActorPlaySfx, ACTOR_PLAYER, MuteLinkVoice);
}
