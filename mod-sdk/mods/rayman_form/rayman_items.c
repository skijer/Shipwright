#include "rayman_items.h"

#include <assert.h>

#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include "rayman_body.h"
#include "rayman_emblem.h"
#include "rayman_parts.h"
#include "rayman_powerups.h"

#define FIRST_C_BUTTON 1
#define LAST_C_BUTTON 3
#define DIMMED_ALPHA 70
// A second of updates with a ranged item or a bottle idle in Link's hand puts it away.
#define IDLE_PUT_AWAY_UPDATES 20
// Player_UseItem only queues the item change; Link shows it as busy a few updates after the press.
#define START_GRACE_UPDATES 4
#define LINK_USE_STATES                                                                                  \
    (PLAYER_STATE1_START_CHANGING_HELD_ITEM | PLAYER_STATE1_READY_TO_FIRE | PLAYER_STATE1_FIRST_PERSON | \
     PLAYER_STATE1_USING_BOOMERANG | PLAYER_STATE1_BOOMERANG_THROWN | PLAYER_STATE1_IN_ITEM_CS |         \
     PLAYER_STATE1_HOOKSHOT_FALLING)
// z_kaleido_scope.h: gItemAgeReqs' value for an item of either age.
#define AGE_REQ_NONE 9
#define AIM_STATES                                                                                       \
    (PLAYER_STATE1_START_CHANGING_HELD_ITEM | PLAYER_STATE1_READY_TO_FIRE | PLAYER_STATE1_FIRST_PERSON | \
     PLAYER_STATE1_BOOMERANG_THROWN)

typedef enum ButtonUse {
    BUTTON_EMPTY,
    BUTTON_RAYMAN,
    BUTTON_EMBLEM,
    BUTTON_ITEM,
    BUTTON_DISABLED,
    BUTTON_REFUSED,
} ButtonUse;

// z_player.c; functions.h declares none of them.
void Player_UseItem(PlayState* play, Player* player, s32 item);
void func_8083C0E8(Player* player, PlayState* play);
// Imported so their addresses are soh.dll's, the ones Link's actionFunc holds, not this DLL's thunks: the Deku Nut
// throw and the spell cast, which sets no state flag of its own.
extern HOST_DATA void Player_Action_8084E604(Player* player, PlayState* play);
extern HOST_DATA void Player_Action_808507F4(Player* player, PlayState* play);
void Interface_DrawItemIconTexture(PlayState* play, void* texture, s16 button);
const char* CustomItemRegistry_ResolveTexture(const char* key, SOHItemIconSurface surface);

static const uint16_t kCButtons[LAST_C_BUTTON + 1] = { 0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT };

static const SOHModApi* sApi;
static bool sIsLinkUsingItem;
static int32_t sIdleUpdates;
static int32_t sUpdatesSinceStart;

bool RaymanItems_IsLinkUsingItem(void) {
    return sIsLinkUsingItem;
}

// Every inventory item Link uses from C; the swords and shields after them are Rayman's fist.
static bool IsLinkItem(uint16_t item) {
    return item < ITEM_SWORD_KOKIRI;
}

// The pause menu's own test (CHECK_AGE_REQ_ITEM), so SoH's Timeless Equipment and Masks as Adult count here too.
static bool IsRightAgeFor(uint16_t item) {
    const bool isVanillaAge = gItemAgeReqs[item] == AGE_REQ_NONE || gItemAgeReqs[item] == gSaveContext.linkAge;

    return GameInteractor_Should(VB_ITEM_MEETS_AGE_REQ, isVanillaAge, item);
}

static ButtonUse GetButtonUse(uint8_t button) {
    const uint16_t item = gSaveContext.equips.buttonItems[button];

    if (RaymanPowerups_GetReservedButtons() & kCButtons[button]) {
        return BUTTON_RAYMAN;
    }
    if (item == ITEM_NONE) {
        return BUTTON_EMPTY;
    }
    if (item == ITEM_CUSTOM) {
        return RaymanEmblem_IsEmblemKey(sApi->GetEquippedCustomItem(button)) ? BUTTON_EMBLEM : BUTTON_REFUSED;
    }
    if (!IsLinkItem(item) || !IsRightAgeFor(item)) {
        return BUTTON_REFUSED;
    }
    return (gSaveContext.buttonStatus[button] == BTN_DISABLED) ? BUTTON_DISABLED : BUTTON_ITEM;
}

// The game draws an item it disables itself (in a shop, underwater) dimmed, as for Link, and the emblem in full.
static bool IsShownByGame(ButtonUse use) {
    return use == BUTTON_ITEM || use == BUTTON_DISABLED || use == BUTTON_EMBLEM;
}

bool RaymanItems_IsGameIconShown(uint8_t button) {
    return button >= FIRST_C_BUTTON && button <= LAST_C_BUTTON && IsShownByGame(GetButtonUse(button));
}

bool RaymanItems_IsAmmoShown(int16_t item) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (gSaveContext.equips.buttonItems[button] == item && IsShownByGame(GetButtonUse(button))) {
            return true;
        }
    }
    return false;
}

static uint16_t GetItemButtons(void) {
    uint16_t buttons = 0;

    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (GetButtonUse(button) == BUTTON_ITEM) {
            buttons |= kCButtons[button];
        }
    }
    return buttons;
}

// Player_SetupAction clears the flag, so it is set exactly while Link plays (or warps by a song).
static bool IsPlayingOcarina(const Player* player) {
    return (player->stateFlags2 & PLAYER_STATE2_OCARINA_PLAYING) != 0;
}

static bool IsCastingSpell(const Player* player) {
    return player->actionFunc == Player_Action_808507F4;
}

// Link's items start at the Deku Stick; the swords and the fishing rod before it are never Rayman's.
static bool IsHoldingItem(const Player* player) {
    return player->heldItemAction >= PLAYER_IA_DEKU_STICK;
}

static bool IsLinkBusy(const Player* player) {
    return IsHoldingItem(player) || (player->stateFlags1 & LINK_USE_STATES) || IsPlayingOcarina(player) ||
           player->unk_6AD != 0 || IsCastingSpell(player) || player->actionFunc == Player_Action_8084E604;
}

// In his first-person aim and on the ocarina Link reads A, B and R himself, to stop aiming or playing.
static bool IsLinkInCharge(const Player* player) {
    return (player->stateFlags1 & PLAYER_STATE1_FIRST_PERSON) || IsPlayingOcarina(player);
}

// A spell, a swing, a hookshot flight or an item shown or drunk ends by itself; putting the item away would freeze it.
static bool IsLinkMidUse(const Player* player) {
    return IsCastingSpell(player) || player->meleeWeaponState != 0 ||
           (player->stateFlags1 & PLAYER_STATE1_IN_ITEM_CS) ||
           (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
}

static void PassToLink(const Input* pad, Input* input, uint16_t buttons) {
    input->cur.button |= pad->cur.button & buttons;
    input->press.button |= pad->press.button & buttons;
}

// Link's B would draw his sword out of his aim; Rayman's B leaves the aim as A does.
static void LeaveToLink(const Player* player, const Input* pad, Input* input) {
    PassToLink(pad, input, BTN_A | BTN_R | GetItemButtons());
    if ((player->stateFlags1 & PLAYER_STATE1_FIRST_PERSON) && (pad->press.button & BTN_B)) {
        input->press.button |= BTN_A;
        input->cur.button |= BTN_A;
    }
}

// Player_UseItem puts the item away at once, without the animated change, when the held item id is already gone.
static void PutAway(PlayState* play, Player* player) {
    sIsLinkUsingItem = false;
    if (player->heldItemAction == PLAYER_IA_NONE) {
        return;
    }
    player->heldItemId = ITEM_NONE;
    Player_UseItem(play, player, ITEM_NONE);
}

static bool IsAiming(const Player* player, const Input* pad) {
    return (player->stateFlags1 & AIM_STATES) || player->focusActor != NULL || (pad->cur.button & BTN_Z) ||
           (pad->cur.button & GetItemButtons());
}

static bool HasThrownExplosive(const Player* player) {
    const bool isExplosive = player->heldItemAction == PLAYER_IA_BOMB || player->heldItemAction == PLAYER_IA_BOMBCHU;

    return isExplosive && player->heldActor == NULL && !(player->stateFlags1 & PLAYER_STATE1_START_CHANGING_HELD_ITEM);
}

// Link walks about with a Deku Stick or the hammer until Rayman puts it away.
static bool IsCarriedWeapon(const Player* player) {
    return player->heldItemAction == PLAYER_IA_DEKU_STICK || player->heldItemAction == PLAYER_IA_HAMMER;
}

static bool HasIdledLongEnough(const Player* player, const Input* pad) {
    if (IsCarriedWeapon(player) || IsAiming(player, pad)) {
        sIdleUpdates = 0;
        return false;
    }
    return ++sIdleUpdates >= IDLE_PUT_AWAY_UPDATES;
}

// Link swings the stick or hammer with its own C button again; his B would draw the sword, so Rayman's A and B put
// items away.
static bool ShouldPutAway(const Player* player, const Input* pad) {
    if (pad->press.button & (BTN_A | BTN_B)) {
        return true;
    }
    return HasThrownExplosive(player) || HasIdledLongEnough(player, pad);
}

static void KeepUsingItem(PlayState* play, Player* player, const Input* pad, Input* input) {
    sUpdatesSinceStart++;
    if (!IsLinkBusy(player) && sUpdatesSinceStart > START_GRACE_UPDATES) {
        PutAway(play, player);
        return;
    }
    if (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) {
        return;
    }
    if (IsLinkInCharge(player)) {
        LeaveToLink(player, pad, input);
        return;
    }
    if (IsLinkMidUse(player)) {
        sIdleUpdates = 0;
        PassToLink(pad, input, GetItemButtons());
        return;
    }
    if (ShouldPutAway(player, pad)) {
        PutAway(play, player);
        return;
    }
    if (play->interfaceCtx.unk_1F0 == DO_ACTION_PUTAWAY) {
        input->cur.button &= ~BTN_A;
        input->press.button &= ~BTN_A;
    }
    PassToLink(pad, input, GetItemButtons());
}

static bool CanStartItem(const Player* player) {
    return RaymanBody_CanUseItem() && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !sApi->IsFormSuspended();
}

// Player_UseItem toggles these at once, with no move of Link's to wait for.
static bool IsWornAtOnce(uint16_t item) {
    return item == ITEM_LENS || (item >= ITEM_MASK_KEATON && item <= ITEM_MASK_TRUTH);
}

// Link's action func was frozen in whatever Rayman last left it; he starts the item from standing.
static void StartItem(PlayState* play, Player* player, uint8_t button, const Input* pad, Input* input) {
    const uint16_t item = gSaveContext.equips.buttonItems[button];

    if (!CanStartItem(player)) {
        return;
    }
    if (IsWornAtOnce(item)) {
        Player_UseItem(play, player, item);
        return;
    }
    sIsLinkUsingItem = true;
    sIdleUpdates = 0;
    sUpdatesSinceStart = 0;
    func_8083C0E8(player, play);
    PassToLink(pad, input, kCButtons[button]);
}

static void TryStartItem(PlayState* play, Player* player, const Input* pad, Input* input) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (!(pad->press.button & kCButtons[button])) {
            continue;
        }
        switch (GetButtonUse(button)) {
            case BUTTON_ITEM:
                StartItem(play, player, button, pad, input);
                return;
            case BUTTON_REFUSED:
                Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
                return;
            case BUTTON_DISABLED:
                return;
            case BUTTON_EMPTY:
            case BUTTON_RAYMAN:
            case BUTTON_EMBLEM:
                break;
            default:
                assert(!"unknown button use");
                break;
        }
    }
}

void RaymanItems_RouteButtons(Player* player, Input* input) {
    PlayState* play = gPlayState;

    if (play == NULL || player != GET_PLAYER(play) || !sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        sIsLinkUsingItem = false;
        return;
    }

    const Input* pad = &play->state.input[0];

    // The game can put Link into his aim or on the ocarina by itself; he keeps the buttons to leave it.
    if (IsLinkInCharge(player)) {
        sIsLinkUsingItem = true;
    }
    if (sIsLinkUsingItem) {
        KeepUsingItem(play, player, pad, input);
    } else {
        TryStartItem(play, player, pad, input);
    }
}

void RaymanItems_ResolveActionFunc(const Player* player, bool* should) {
    if (sIsLinkUsingItem && sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        *should = !(player->stateFlags3 & PLAYER_STATE3_PAUSE_ACTION_FUNC);
    }
}

static void ForgetItem(int16_t sceneNum) {
    sIsLinkUsingItem = false;
}

// In Link's first-person aim the camera sits in Rayman's head, so only his hands are drawn.
const RaymanPose* RaymanItems_ChooseDrawnPose(const Player* player, const RaymanPose* pose) {
    static RaymanPose sHands;

    if (!sIsLinkUsingItem || !(player->stateFlags1 & PLAYER_STATE1_FIRST_PERSON)) {
        return pose;
    }
    sHands = *pose;
    for (uint32_t channel = 0; channel < sHands.channelCount; channel++) {
        const RaymanPartGroup group = RaymanParts_GetGroup(sHands.objectIndex[channel]);

        if (group != RAYMAN_PART_RIGHT_HAND && group != RAYMAN_PART_LEFT_HAND) {
            sHands.objectIndex[channel] = RAYMAN_NO_OBJECT;
        }
    }
    return &sHands;
}

static const char* GetButtonIcon(uint8_t button) {
    const uint16_t item = gSaveContext.equips.buttonItems[button];

    if (item == ITEM_CUSTOM) {
        return CustomItemRegistry_ResolveTexture(sApi->GetEquippedCustomItem(button), SOH_ITEM_ICON_C_BUTTON);
    }
    return (item < ARRAY_COUNT(gItemIcons)) ? (const char*)gItemIcons[item] : NULL;
}

// The form's HUD hides refused items' own icons; they come back dimmed, as Majora's Mask grays a form's unusable items.
static void DrawRefusedItems(PlayState* play) {
    const uint8_t hudAlpha = MAX(play->interfaceCtx.aAlpha, play->interfaceCtx.bAlpha);

    if (!sApi->IsFormActive(RAYMAN_FORM_KEY) || play->pauseCtx.state != 0 || hudAlpha == 0) {
        return;
    }
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        const char* icon = (GetButtonUse(button) == BUTTON_REFUSED) ? GetButtonIcon(button) : NULL;

        if (icon == NULL) {
            continue;
        }
        OPEN_DISPS(play->state.gfxCtx);
        gDPPipeSync(OVERLAY_DISP++);
        gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, MIN(hudAlpha, DIMMED_ALPHA));
        CLOSE_DISPS(play->state.gfxCtx);
        Interface_DrawItemIconTexture(play, (void*)icon, button);
    }
}

void RaymanItems_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetItem);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawRefusedItems);
}
