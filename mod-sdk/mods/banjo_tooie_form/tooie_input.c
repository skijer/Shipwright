#include "tooie_input.h"

#include "tooie_ailments.h"
#include "tooie_controls.h"
#include "tooie_item_buttons.h"

static const SOHModApi* sApi;
static Input sPad;
static uint32_t sCapturedFrame = UINT32_MAX;

// The game, a textbox, the pause menu or a struggle has the controller: nothing is Banjo's then.
static bool IsBanjoInControl(PlayState* play) {
    return sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() && !TooieAilments_IsHeld(GET_PLAYER(play)) &&
           play->pauseCtx.state == 0 && play->pauseCtx.debugState == 0 && play->msgCtx.msgMode == MSGMODE_NONE &&
           play->transitionTrigger == TRANS_TRIGGER_OFF;
}

const Input* TooieInput_Read(void) {
    if (gPlayState == NULL || sCapturedFrame != gPlayState->state.frames) {
        return (gPlayState != NULL) ? &gPlayState->state.input[0] : &sPad;
    }
    return &sPad;
}

void TooieInput_Capture(void) {
    PlayState* play = gPlayState;

    if (play == NULL || play->state.main == NULL) {
        return;
    }

    Input* controller = &play->state.input[0];

    if (sCapturedFrame != play->state.frames) {
        sPad = *controller;
    } else {
        sPad.cur.button |= controller->cur.button;
        sPad.press.button |= controller->press.button;
        sPad.rel = controller->rel;
        sPad.cur.stick_x = controller->cur.stick_x;
        sPad.cur.stick_y = controller->cur.stick_y;
        sPad.cur.right_stick_x = controller->cur.right_stick_x;
        sPad.cur.right_stick_y = controller->cur.right_stick_y;
    }
    sCapturedFrame = play->state.frames;
    if (!IsBanjoInControl(play)) {
        return;
    }

    const uint16_t banjos = TooieControls_FindTakenButtons(&sPad);

    controller->cur.button &= ~banjos;
    controller->press.button &= ~banjos;
}

void TooieInput_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnGameStateMainStart, TooieInput_Capture);
}
