#include "tooie_controls.h"

#include "tooie_body.h"
#include "tooie_moves.h"
#include "tooie_taxi.h"

#define ALWAYS_BANJOS_BUTTONS (BT_BUTTON_A | BT_BUTTON_B | BT_BUTTON_Z | BT_BUTTON_R | BT_BUTTON_L | BT_BUTTON_C_UP)
#define ALWAYS_BANJOS_GAME_BUTTONS (BTN_A | BTN_B | BTN_Z | BTN_R | BTN_L | BTN_CUP)
// Banjo-Tooie's BS_STATE_* ids (decomp/include/bs/state.h) of the crouch and the moves started from it.
#define BS_CROUCH 0x7
#define BS_TALON_TROT_JUMP 0x8
#define BS_TALON_TROT_FIRST 0x14
#define BS_TALON_TROT_LAST 0x17
#define BS_WONDERWING_FIRST 0x1A
#define BS_WONDERWING_LAST 0x1E
#define BS_KAZOOIE_CROUCH 0xDD
#define BS_PACK_FIRST 0x163
#define BS_PACK_LAST 0x172

static const uint16_t kItemCButtons[] = { BT_BUTTON_C_LEFT, BT_BUTTON_C_DOWN, BT_BUTTON_C_RIGHT };
static const uint16_t kItemButtonBits[TOOIE_ITEM_BUTTON_END] = {
    0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, BTN_DUP, BTN_DDOWN, BTN_DLEFT, BTN_DRIGHT,
};

static bool IsInTooieFirstPerson(void) {
    BtPlayerState state;
    BtView view;

    return TooieBody_ReadState(&state, &view) && view.mode != BT_VIEW_THIRD_PERSON;
}

// The shoes run in the Talon Trot's states, but they are worn for a while, not held.
static bool IsInCrouchMove(void) {
    const BtBanjo* banjo = TooieBody_GetBanjo();
    BtPlayerState state;
    BtView view;
    BtPickup footwear;

    if (banjo == NULL || !TooieBody_ReadState(&state, &view) || bt_banjo_get_footwear(banjo, &footwear)) {
        return false;
    }
    switch (state.stateId) {
        case BS_CROUCH:
        case BS_TALON_TROT_JUMP:
        case BS_KAZOOIE_CROUCH:
            return true;
        default:
            return (state.stateId >= BS_TALON_TROT_FIRST && state.stateId <= BS_TALON_TROT_LAST) ||
                   (state.stateId >= BS_WONDERWING_FIRST && state.stateId <= BS_WONDERWING_LAST) ||
                   (state.stateId >= BS_PACK_FIRST && state.stateId <= BS_PACK_LAST) || TooieTaxi_IsPackInUse();
    }
}

bool TooieControls_IsCrouching(const Input* controller) {
    return (controller->cur.button & BTN_Z) || IsInCrouchMove();
}

bool TooieControls_AreItemButtonsBanjos(const Input* controller) {
    return (controller->cur.button & BTN_Z) || IsInTooieFirstPerson();
}

bool TooieControls_IsItemButtonBanjos(const Input* controller, TooieItemButton button) {
    if (IsInTooieFirstPerson()) {
        return true;
    }
    return (controller->cur.button & BTN_Z) && TooieMoves_FindOnButton(button) != TOOIE_MOVE_NONE;
}

bool TooieControls_IsItemButtonTaken(const Input* controller, TooieItemButton button) {
    return IsInTooieFirstPerson() || TooieControls_IsCrouching(controller);
}

uint16_t TooieControls_FindTakenButtons(const Input* controller) {
    uint16_t taken = ALWAYS_BANJOS_GAME_BUTTONS;

    for (int32_t button = TOOIE_ITEM_BUTTON_C_LEFT; button < TOOIE_ITEM_BUTTON_END; button++) {
        if (TooieControls_IsItemButtonTaken(controller, button)) {
            taken |= kItemButtonBits[button];
        }
    }
    return taken;
}

uint16_t TooieControls_ReadTooieButtons(const Input* controller) {
    uint16_t owned = ALWAYS_BANJOS_BUTTONS;

    for (int32_t index = 0; index < ARRAY_COUNT(kItemCButtons); index++) {
        if (TooieControls_IsItemButtonBanjos(controller, TOOIE_ITEM_BUTTON_C_LEFT + index)) {
            owned |= kItemCButtons[index];
        }
    }
    return (uint16_t)(controller->cur.button & owned);
}
