#include "tooie_item_buttons.h"

#include "tooie_body.h"
#include "tooie_bottle.h"
#include "tooie_controls.h"
#include "tooie_story_items.h"

// z_player.c; functions.h declares none of them.
s8 Player_ItemToItemAction(s32 item);
s32 Player_GetItemOnButton(PlayState* play, s32 index);
void Player_ProcessItemButtons(Player* player, PlayState* play);
s32 Player_ActionHandler_13(Player* player, PlayState* play);

static const uint16_t kButtonBits[TOOIE_ITEM_BUTTON_END] = {
    0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_DUP, BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT,
};

static const SOHModApi* sApi;
static bool sHasKeptPress;
static TooieItemButton sKeptButton;

static bool IsInstantCustomItem(TooieItemButton button) {
    const char* key = sApi->GetEquippedCustomItem(button);
    const SOHCustomItemDefinition* item = (key != NULL) ? sApi->FindCustomItem(key) : NULL;

    return item != NULL && (item->flags & SOH_CUSTOM_ITEM_INSTANT);
}

// The takeover never runs Link's held items (sticks, bows, bombs, the hookshot...) or a spell's cast. Items that play
// as an item cutscene (ocarinas, bottles, trade items) or act at once (masks, the Lens) work.
static bool IsUsableItemAction(int32_t action) {
    return (action >= PLAYER_IA_OCARINA_FAIRY && action <= PLAYER_IA_OCARINA_OF_TIME) ||
           (action >= PLAYER_IA_BOTTLE && action <= PLAYER_IA_CLAIM_CHECK) ||
           (action >= PLAYER_IA_MASK_KEATON && action <= PLAYER_IA_LENS_OF_TRUTH);
}

// SoH's assignable tunics, boots and shields swap equipment at once.
static bool IsAssignableEquipment(s32 item) {
    const bool isStoryMove = TooieStoryItems_AreShown() && (item == ITEM_BOOTS_IRON || item == ITEM_BOOTS_HOVER);

    return item >= ITEM_SHIELD_DEKU && item <= ITEM_BOOTS_HOVER && !isStoryMove;
}

bool TooieItemButtons_IsRefused(TooieItemButton button) {
    const s32 item = Player_GetItemOnButton(gPlayState, button);

    if (item == ITEM_CUSTOM) {
        return !IsInstantCustomItem(button);
    }
    return item < ITEM_NONE_FE && !IsAssignableEquipment(item) && !IsUsableItemAction(Player_ItemToItemAction(item));
}

static bool IsBanjoGrounded(void) {
    BtPlayerState state;
    BtView view;

    return TooieBody_ReadState(&state, &view) && state.isGrounded;
}

uint16_t TooieItemButtons_TakeItemPress(const Input* input) {
    sHasKeptPress = false;
    if (gPlayState == NULL || sApi->IsFormSuspended() || TooieBody_IsPartnerControlled()) {
        return 0;
    }
    for (int32_t button = TOOIE_ITEM_BUTTON_C_LEFT; button < TOOIE_ITEM_BUTTON_END; button++) {
        if (!(input->press.button & kButtonBits[button])) {
            continue;
        }
        if (TooieControls_IsItemButtonTaken(input, button) ||
            Player_GetItemOnButton(gPlayState, button) >= ITEM_NONE_FE) {
            continue;
        }
        if (TooieItemButtons_IsRefused(button) || !IsBanjoGrounded()) {
            Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
            return 0;
        }
        sHasKeptPress = true;
        sKeptButton = button;
        return kButtonBits[button];
    }
    return 0;
}

void TooieItemButtons_Use(PlayState* play, Player* player) {
    if (!sHasKeptPress) {
        return;
    }
    sHasKeptPress = false;
    if (Player_GetItemOnButton(play, sKeptButton) == ITEM_BOTTLE) {
        if (!TooieBottle_Catch(play, player, sKeptButton)) {
            Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
        }
        return;
    }
    Player_ProcessItemButtons(player, play);
    // A cutscene item waits for this action handler, which only Link's own action funcs run.
    if (player->unk_6AD != 0 && !Player_ActionHandler_13(player, play)) {
        player->unk_6AD = 0;
        player->itemAction = player->heldItemAction;
    }
}

void TooieItemButtons_Register(const SOHModApi* api) {
    sApi = api;
}
