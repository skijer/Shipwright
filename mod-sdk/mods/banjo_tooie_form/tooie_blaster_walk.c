#include "tooie_blaster_walk.h"

#include <math.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_first_person.h"
#include "tooie_input.h"
#include "tooie_unlocks.h"

#define FREE_LOOK_CVAR "gSettings.FreeLook.Enabled"
#define RIGHT_STICK_AIM_CVAR "gSettings.Controls.RightStickAim"
#define STICK_FULL 60.0f
#define RIGHT_STICK_DEADZONE 0.2f
// Bsfirstp strafes and pitches on digital C-buttons (func_80804488); the stick presses them past this tilt.
#define STICK_PRESS_SHARE 0.5f
// Bsfirstp gives A nothing to do in Hyrule: it puts Kazooie away.
#define LEAVE_BUTTON BT_BUTTON_A
#define C_BUTTONS (BT_BUTTON_C_UP | BT_BUTTON_C_DOWN | BT_BUTTON_C_LEFT | BT_BUTTON_C_RIGHT)
// Walking off a bump leaves the ground for a frame or two; longer is a ledge.
#define LEDGE_AIRBORNE_FRAMES 4
// Out this long before the blaster comes back: a hit that ended it gets to knock the pair first.
#define REENTRY_FRAMES 10
// Deeper than this the pair would wade in first person; it swims instead.
#define DEEP_WATER_DEPTH 20.0f

static const SOHModApi* sApi;
static uint16_t sHeldLastStep;
static uint16_t sStaleButtons;
static int32_t sAirborneFrames;
static bool sIsPuttingAway;
static int32_t sFramesOut;
static const char* const kMovementLabels[TOOIE_BLASTER_MOVEMENT_COUNT] = { "Auto", "Stick", "C-buttons" };

static TooieBlasterMovement ReadMovement(void) {
    const int32_t movement = CVarGetInteger(TOOIE_BLASTER_MOVEMENT_CVAR, TOOIE_BLASTER_MOVEMENT_AUTO);

    return (movement >= 0 && movement < TOOIE_BLASTER_MOVEMENT_COUNT) ? (TooieBlasterMovement)movement
                                                                      : TOOIE_BLASTER_MOVEMENT_AUTO;
}

static bool IsRightStickAiming(void) {
    return CVarGetInteger(FREE_LOOK_CVAR, 0) != 0 || CVarGetInteger(RIGHT_STICK_AIM_CVAR, 0) != 0;
}

BtBlasterControls TooieBlasterWalk_GetControls(void) {
    switch (ReadMovement()) {
        case TOOIE_BLASTER_MOVEMENT_STICK:
            return BT_BLASTER_CONTROLS_STICK;
        case TOOIE_BLASTER_MOVEMENT_C_BUTTONS:
            return BT_BLASTER_CONTROLS_C_BUTTONS;
        case TOOIE_BLASTER_MOVEMENT_AUTO:
            return IsRightStickAiming() ? BT_BLASTER_CONTROLS_STICK : BT_BLASTER_CONTROLS_C_BUTTONS;
        default:
            return BT_BLASTER_CONTROLS_C_BUTTONS;
    }
}

static uint16_t PressAlongAxis(float axis, uint16_t negative, uint16_t positive) {
    if (axis <= -STICK_PRESS_SHARE) {
        return negative;
    }
    return (axis >= STICK_PRESS_SHARE) ? positive : 0;
}

// The C-buttons stand in for the right stick when it rests, as SoH maps it onto them by default.
static void ReadLook(const Input* controller, uint16_t buttons, float* outX, float* outY) {
    const float x = CLAMP(controller->cur.right_stick_x / STICK_FULL, -1.0f, 1.0f);
    const float y = CLAMP(controller->cur.right_stick_y / STICK_FULL, -1.0f, 1.0f);

    if (fabsf(x) > RIGHT_STICK_DEADZONE || fabsf(y) > RIGHT_STICK_DEADZONE) {
        *outX = x;
        *outY = y;
        return;
    }
    *outX = ((buttons & BT_BUTTON_C_RIGHT) ? 1.0f : 0.0f) - ((buttons & BT_BUTTON_C_LEFT) ? 1.0f : 0.0f);
    *outY = ((buttons & BT_BUTTON_C_UP) ? 1.0f : 0.0f) - ((buttons & BT_BUTTON_C_DOWN) ? 1.0f : 0.0f);
}

// Banjo-Tooie's stick scheme turns with the stick and strafes on C: the stick walks and strafes, the look turns.
static void MapStickScheme(const Input* controller, BtInput* input) {
    float lookX;
    float lookY;

    ReadLook(controller, input->buttonsHeld, &lookX, &lookY);
    input->buttonsHeld &= ~C_BUTTONS;
    input->buttonsHeld |= PressAlongAxis(input->stickX, BT_BUTTON_C_LEFT, BT_BUTTON_C_RIGHT);
    input->buttonsHeld |= PressAlongAxis(lookY, BT_BUTTON_C_DOWN, BT_BUTTON_C_UP);
    input->stickX = lookX;
}

static bool IsGameTakingOver(PlayState* play) {
    return sApi->IsFormSuspended() || play->msgCtx.msgMode != MSGMODE_NONE || play->csCtx.state != CS_STATE_IDLE ||
           GET_PLAYER(play)->csAction != 0;
}

// First-person mode is the blaster for the pair: it comes back by itself after a hit, a talk, a jump or a swim.
static void TryEnter(PlayState* play, BtBanjo* banjo) {
    sFramesOut++;
    if (sFramesOut < REENTRY_FRAMES || !TooieFirstPerson_IsOn() ||
        !TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER) || IsGameTakingOver(play) ||
        GET_PLAYER(play)->actor.yDistToWater > DEEP_WATER_DEPTH) {
        return;
    }
    if (bt_banjo_enter_breegull_blaster(banjo)) {
        sIsPuttingAway = false;
        sFramesOut = 0;
        sAirborneFrames = 0;
    }
}

// Retried each step: the bayonet and the draw do not take the message. Assumes the blaster is running.
static void PutAwayWhenOff(BtBanjo* banjo) {
    if (!TooieFirstPerson_IsOn() && !sIsPuttingAway) {
        sIsPuttingAway = bt_banjo_leave_breegull_blaster(banjo, false);
    }
}

void TooieBlasterWalk_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input) {
    const uint16_t held = input->buttonsHeld;
    const uint16_t pressed = held & ~sHeldLastStep;

    sHeldLastStep = held;
    sStaleButtons &= held;
    if (!bt_banjo_is_breegull_blaster(banjo)) {
        TryEnter(play, banjo);
        input->buttonsHeld &= ~sStaleButtons;
        return;
    }
    input->buttonsHeld &= ~(sStaleButtons | LEAVE_BUTTON);
    if ((pressed & LEAVE_BUTTON) && TooieFirstPerson_IsOn()) {
        sStaleButtons |= LEAVE_BUTTON;
        TooieFirstPerson_Toggle();
    }
    PutAwayWhenOff(banjo);

    const BtBlasterControls controls = TooieBlasterWalk_GetControls();

    bt_banjo_set_blaster_controls(banjo, controls);
    if (controls == BT_BLASTER_CONTROLS_STICK) {
        MapStickScheme(TooieInput_Read(), input);
    }
}

void TooieBlasterWalk_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    if (!bt_banjo_is_breegull_blaster(banjo)) {
        sAirborneFrames = 0;
        return;
    }
    sAirborneFrames = state->isGrounded ? 0 : sAirborneFrames + 1;
    if (sAirborneFrames >= LEDGE_AIRBORNE_FRAMES || GET_PLAYER(play)->actor.yDistToWater > DEEP_WATER_DEPTH) {
        bt_banjo_leave_breegull_blaster(banjo, true);
    }
}

static void LeaveInstantly(void) {
    BtBanjo* banjo = bt_get_controlled_banjo();

    if (banjo != NULL && bt_banjo_is_breegull_blaster(banjo)) {
        bt_banjo_leave_breegull_blaster(banjo, true);
    }
}

// A hit knocks the pair back in third person.
static void LeaveOnHit(int16_t amount) {
    if (amount < 0 && sApi->IsFormActive(TOOIE_FORM_KEY)) {
        LeaveInstantly();
    }
}

// A cutscene, a textbox or the game driving Link hand the view back to the game's camera.
static void LeaveWhenGameTakesOver(void) {
    PlayState* play = gPlayState;

    if (play != NULL && sApi->IsFormActive(TOOIE_FORM_KEY) && IsGameTakingOver(play)) {
        LeaveInstantly();
    }
}

static void DrawMovementMenu(void) {
    int32_t movement = ReadMovement();

    ModUI_Text("Blaster movement");
    if (ModUI_Combo("##BlasterMovement", &movement, kMovementLabels, TOOIE_BLASTER_MOVEMENT_COUNT)) {
        CVarSetInteger(TOOIE_BLASTER_MOVEMENT_CVAR, movement);
        CVarSave();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip("First-person mode (C-down on the Equipment page) takes Kazooie out as the Breegull Blaster "
                         "and the pair walks in first person; A puts her away. Z fires, R picks the egg, B lunges with the Beak Bayonet.\n"
                         "Stick: the stick walks and strafes, the right stick (or C) aims.\n"
                         "C-buttons: Banjo-Tooie's controls; C-up and C-down walk, C-left and C-right strafe, the "
                         "stick aims.\n"
                         "Auto: Stick while Free Look or Right Stick Aiming is on, C-buttons otherwise.");
    }
}

void TooieBlasterWalk_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "Blaster movement";
    widget.onChange = DrawMovementMenu;
    api->RegisterMenuWidget(&widget);
}

void TooieBlasterWalk_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, LeaveOnHit);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, LeaveWhenGameTakesOver);
}
