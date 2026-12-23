#include "mario_buttons.h"

#include <string.h>

#include "mario_controls.h"
#include "mario_dpad.h"
#include "mario_form.h"
#include "mario_item.h"
#include "mario_masks.h"
#include "mario_nozzle.h"
#include "mario_wheel.h"

// From here on the item values stand for no item or for what a mask does.
#define FIRST_SPECIAL_ITEM 0xF0

typedef struct ItemButton {
    uint16_t button;
    uint8_t itemButton;
} ItemButton;

static const ItemButton kItemButtons[] = {
    { BTN_CLEFT, 1 },
    { BTN_CDOWN, 2 },
    { BTN_CRIGHT, 3 },
    { BTN_DUP, MARIO_ITEM_BUTTON_DUP },
    { BTN_DDOWN, MARIO_ITEM_BUTTON_DDOWN },
    { BTN_DLEFT, MARIO_ITEM_BUTTON_DLEFT },
    { BTN_DRIGHT, MARIO_ITEM_BUTTON_DRIGHT },
};

static const SOHModApi* sApi;

// A worn nozzle takes R for itself.
bool MarioButtons_IsTargetHeld(const Input* input) {
    MarioBindings bindings;

    MarioControls_ReadBindings(&bindings);
    return MarioNozzle_GetWorn() == MARIO_NOZZLE_NONE &&
           (input->cur.button & bindings.buttons[MARIO_ACTION_TARGET]) != 0;
}

// Link locks on with Z and shields with R. As Mario Z crouches, so his lock-on moves to Mario's target button.
static void MoveLinkTargeting(Player* player, Input* input) {
    static bool sWasHeld;

    if (gPlayState == NULL || player != GET_PLAYER(gPlayState) || !sApi->IsFormActive(MARIO_FORM_KEY)) {
        return;
    }

    const bool isHeld = MarioButtons_IsTargetHeld(input);

    input->cur.button &= ~(BTN_Z | BTN_R);
    input->press.button &= ~(BTN_Z | BTN_R);
    input->rel.button &= ~(BTN_Z | BTN_R);
    input->cur.button |= isHeld ? BTN_Z : 0;
    input->press.button |= (isHeld && !sWasHeld) ? BTN_Z : 0;
    input->rel.button |= (!isHeld && sWasHeld) ? BTN_Z : 0;
    sWasHeld = isHeld;
}

void MarioButtons_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerFilterInput, MoveLinkTargeting);
}

static bool IsDPadButton(uint8_t itemButton) {
    return itemButton > MARIO_ITEM_BUTTON_C_RIGHT;
}

static bool IsMario(const char* key) {
    return key != NULL && strcmp(key, MARIO_MASK_KEY) == 0;
}

static bool IsMaskItem(uint8_t item) {
    return MarioMasks_IsForLinkOnly(item) || MarioMasks_IsWearable(item);
}

// A mode that takes the D-pad leaves no items on it.
static const ItemButton* FindPress(PlayState* play) {
    const uint32_t pressed = play->state.input[0].press.button;
    const bool isDPadTaken = MarioDPad_IsTaken(MarioModes_Get());

    for (int32_t index = 0; index < ARRAY_COUNT(kItemButtons); index++) {
        const ItemButton* entry = &kItemButtons[index];

        if ((pressed & entry->button) && !(isDPadTaken && IsDPadButton(entry->itemButton))) {
            return entry;
        }
    }
    return NULL;
}

uint16_t MarioButtons_GetMaskPress(PlayState* play) {
    const uint32_t pressed = play->state.input[0].press.button;

    for (int32_t index = 0; index < ARRAY_COUNT(kItemButtons); index++) {
        const ItemButton* entry = &kItemButtons[index];

        if ((pressed & entry->button) && IsMario(sApi->GetEquippedCustomItem(entry->itemButton))) {
            return entry->button;
        }
    }
    return 0;
}

uint16_t MarioButtons_GetLinkItemPress(PlayState* play) {
    const ItemButton* entry = FindPress(play);

    if (entry == NULL) {
        return 0;
    }

    const char* key = sApi->GetEquippedCustomItem(entry->itemButton);
    const uint8_t item = MARIO_EQUIPPED_ITEM(entry->itemButton);

    if (key != NULL) {
        return IsMario(key) ? 0 : entry->button;
    }
    return (item < FIRST_SPECIAL_ITEM && !IsMaskItem(item)) ? entry->button : 0;
}

bool MarioButtons_Update(PlayState* play, Player* player) {
    const ItemButton* entry = FindPress(play);

    if (MarioWheel_IsOpen()) {
        return true;
    }
    MarioDPad_Update(play, player);
    if (entry == NULL) {
        return true;
    }

    const char* key = sApi->GetEquippedCustomItem(entry->itemButton);
    const uint8_t item = MARIO_EQUIPPED_ITEM(entry->itemButton);

    if (IsMario(key)) {
        MarioWheel_Press(play);
        return true;
    }
    if (key != NULL) {
        return true;
    }
    if (MarioMasks_IsForLinkOnly(item)) {
        MarioMasks_PutOnLink(sApi, play, player, item);
        return false;
    }
    if (MarioMasks_IsWearable(item)) {
        MarioMasks_Wear(play, player, item);
    }
    return true;
}
