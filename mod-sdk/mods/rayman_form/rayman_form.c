#include <stdbool.h>

#include "rayman_audio.h"
#include "rayman_blast.h"
#include "rayman_body.h"
#include "rayman_carry.h"
#include "rayman_ceiling_hang.h"
#include "rayman_emblem.h"
#include "rayman_enemies.h"
#include "rayman_fist.h"
#include "rayman_fist_tier.h"
#include "rayman_hud.h"
#include "rayman_hurt.h"
#include "rayman_item_get.h"
#include "rayman_items.h"
#include "rayman_life.h"
#include "rayman_lift.h"
#include "rayman_link_hands.h"
#include "rayman_mask.h"
#include "rayman_menu.h"
#include "rayman_music.h"
#include "rayman_net.h"
#include "rayman_plum.h"
#include "rayman_powder_keg.h"
#include "rayman_powerups.h"
#include "rayman_purple_lum.h"
#include "rayman_rocket_ride.h"
#include "rayman_rom.h"
#include "rayman_shell_ride.h"
#include "rayman_slide.h"
#include "rayman_super_helicopter.h"
#include "rayman_takeover.h"
#include "rayman_wall_climb.h"

// Rayman reads these himself; Link must not also jump, attack, shield or use items with them.
#define RAYMAN_OWNED_BUTTONS (BTN_A | BTN_B | BTN_R | BTN_CUP | BTN_CDOWN | BTN_CLEFT | BTN_CRIGHT)

static const char* const sRequiredHooks[] = { "OnGameFrameUpdate", "OnActorPlaySfx", "OnPlayerFilterInput",
                                              "OnSceneInit", "OnPlayerHealthChange" };
static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };
static const SOHModApi* sApi;

// The A button's label says what B does instead of throwing the fist: talk, open, check, grab and the like.
static bool IsInteractionOffered(void) {
    return gPlayState != NULL && RaymanHud_IsInteraction(gPlayState->interfaceCtx.unk_1F0);
}

// A is Rayman's jump, so talking, opening and lifting move to B whenever the game offers one of them.
static void MoveInteractionOffA(Player* player, Input* input) {
    if (!sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        return;
    }

    if (gPlayState != NULL) {
        RaymanEmblem_TakeButtonPress(gPlayState, player, input);
    }

    const bool isInteractHeld = (input->cur.button & BTN_B) != 0;
    const bool isInteractPressed = (input->press.button & BTN_B) != 0;
    const bool isOffered = IsInteractionOffered();
    const uint16_t ownedButtons = RAYMAN_OWNED_BUTTONS | RaymanPowerups_GetReservedButtons();

    input->cur.button &= ~ownedButtons;
    input->press.button &= ~ownedButtons;
    if (!isOffered || player->textboxBtnCooldownTimer != 0 || RaymanCarry_IsBusy()) {
        return;
    }
    if (isInteractHeld) {
        input->cur.button |= BTN_A;
    }
    if (isInteractPressed) {
        input->press.button |= BTN_A;
    }
}

// The host keeps hooks in an unordered map, so the two filters run from one hook to keep their order.
static void FilterInput(Player* player, Input* input) {
    MoveInteractionOffA(player, input);
    RaymanItems_RouteButtons(player, input);
}

// The item close-up is the game's own shot, so it frames last, over the rocket ride's eased-out chase view.
static void ResolveCameraView(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    RaymanRocketRide_ViewFromBehind(camera, eye, at, up);
    RaymanItemGet_PullCloseUpBack(camera, eye, at, up);
}

static void MuteLinkVoice(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    if (kind == SOH_ACTOR_SFX_VOICE && sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        *handled = true;
    }
}

// PLAYER_ACTION_HANDLER_5 of z_player.c starts Link's ladder and vine climb.
static const SOHFormActionOverride kFormActions[] = {
    { RAYMAN_TAKEOVER_FIRST_HANDLER, RaymanTakeover_KeepLadderGoing },
    { RAYMAN_TAKEOVER_LEDGE_CLIMB_HANDLER, RaymanTakeover_RefuseLedgeClimb },
    { RAYMAN_TAKEOVER_TALK_HANDLER, RaymanTakeover_WaitForTextboxToClose },
    { 5, RaymanWallClimb_ClaimWall },
};

static void RegisterForm(const SOHModApi* api) {
    SOHFormDefinition form = { 0 };

    form.structSize = sizeof(form);
    form.key = RAYMAN_FORM_KEY;
    form.label = "Rayman";
    form.kind = SOH_FORM_KIND_TAKEOVER;
    form.motionScale = 1.0f;
    form.onEnter = RaymanEmblem_EnterForm;
    form.onExit = RaymanBody_Reset;
    form.update = RaymanBody_Update;
    form.draw = RaymanBody_Draw;
    form.item = RAYMAN_EMBLEM_ITEM_KEY;
    form.actions = kFormActions;
    form.actionCount = ARRAY_COUNT(kFormActions);
    api->RegisterForm(&form);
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
    RaymanRom_Register(sApi);
    RaymanNet_Register(sApi);
    RaymanBody_Register(sApi);
    RaymanHurt_Register(sApi);
    RaymanFist_Register(sApi);
    RaymanLife_Register(sApi);
    RaymanPowerups_Register(sApi);
    RaymanFistTier_Register(sApi);
    RaymanSuperHelicopter_Register(sApi);
    RaymanAudio_Register(sApi);
    RaymanMusic_Register(sApi);
    RaymanEnemies_Register(sApi);
    RaymanBlast_Register(sApi);
    RaymanShellRide_Register(sApi);
    RaymanPowderKeg_Register(sApi);
    RaymanPlum_Register(sApi);
    RaymanSlide_Register(sApi);
    RaymanHud_Register(sApi);
    RaymanItemGet_Register(sApi);
    RaymanPurpleLum_Register(sApi);
    RaymanWallClimb_Register(sApi);
    RaymanCeilingHang_Register(sApi);
    RaymanTakeover_Register(sApi);
    RaymanLift_Register(sApi);
    RaymanEmblem_Register(sApi);
    RegisterForm(sApi);
    RaymanMenu_Register(sApi);
    SOH_REGISTER_HOOK(sApi, OnPlayerFilterInput, FilterInput);
    SOH_REGISTER_HOOK(sApi, OnCameraResolveView, ResolveCameraView);
    RaymanItems_Register(sApi);
    RaymanLinkHands_Register(sApi);
    RaymanMask_Register(sApi);
    SOH_REGISTER_HOOK_FOR_ID(sApi, OnActorPlaySfx, ACTOR_PLAYER, MuteLinkVoice);
}
