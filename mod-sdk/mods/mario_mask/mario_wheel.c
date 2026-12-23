#include "mario_wheel.h"

#include <math.h>

#include "mario_buttons.h"
#include "mario_form.h"
#include "mario_hud.h"
#include "mario_item.h"
#include "mario_modes.h"

// The look and reach of the SDK's own wheel, which only opens with L for an item in the hand.
#define CENTER_X (SCREEN_WIDTH / 2)
#define CENTER_Y (SCREEN_HEIGHT / 2)
#define RADIUS 52.0f
#define ICON_SIZE 28
#define PICKED_ICON_SIZE 40
#define DEADZONE 20.0f
#define OPEN_FRAMES 5
#define HOLD_FRAMES 6
#define FULL_TURN 6.28318531f
#define BLOCKED_BUTTONS (BTN_A | BTN_B | BTN_CLEFT | BTN_CDOWN | BTN_CRIGHT | BTN_CUP | BTN_R | BTN_Z)
#define INPUT_OWNER "nei.mario_mask.wheel"
#define LINK_ENTRY 0
#define ENTRY_COUNT (1 + MARIO_MODE_COUNT)

static const SOHModApi* sApi;
static uint16_t sButton;
static int16_t sHeldFrames;
static bool sIsOpen;
static int32_t sPicked;

bool MarioWheel_IsOpen(void) {
    return sIsOpen;
}

static int32_t GetWornEntry(void) {
    return sApi->IsFormActive(MARIO_FORM_KEY) ? 1 + (int32_t)MarioModes_Get() : LINK_ENTRY;
}

void MarioWheel_Press(PlayState* play) {
    if (sButton != 0) {
        return;
    }
    sButton = MarioButtons_GetMaskPress(play);
    sHeldFrames = 0;
}

static void Close(void) {
    if (sIsOpen) {
        sApi->ReleasePlayerInput(INPUT_OWNER);
    }
    sIsOpen = false;
    sButton = 0;
}

static void Open(void) {
    sIsOpen = true;
    sPicked = GetWornEntry();
    sApi->BlockPlayerInput(INPUT_OWNER, BLOCKED_BUTTONS, true);
    MARIO_PLAY_SFX(NA_SE_SY_CAMERA_ZOOM_DOWN);
}

static void Wear(int32_t entry) {
    if (entry == GetWornEntry()) {
        return;
    }
    if (entry == LINK_ENTRY) {
        sApi->SetActiveForm(NULL);
        return;
    }
    MarioModes_Switch((MarioMode)(entry - 1));
    if (!sApi->IsFormActive(MARIO_FORM_KEY)) {
        sApi->SetActiveForm(MARIO_FORM_KEY);
    }
}

// Clockwise from the top; the stick at rest keeps the last one.
static void PointWithStick(const Input* input) {
    const float x = input->cur.stick_x;
    const float y = input->cur.stick_y;
    int32_t entry;

    if (hypotf(x, y) < DEADZONE) {
        return;
    }
    entry = ((int32_t)roundf(atan2f(x, y) * ENTRY_COUNT / FULL_TURN) + ENTRY_COUNT) % ENTRY_COUNT;
    if (entry != sPicked) {
        sPicked = entry;
        MARIO_PLAY_SFX(NA_SE_SY_CURSOR);
    }
}

static bool IsInterrupted(PlayState* play) {
    return play->pauseCtx.state != 0 || play->msgCtx.msgMode != MSGMODE_NONE || Play_InCsMode(play) ||
           play->transitionTrigger != TRANS_TRIGGER_OFF;
}

static void LetGo(void) {
    const bool wasOpen = sIsOpen;

    Close();
    if (wasOpen) {
        Wear(sPicked);
        MARIO_PLAY_SFX(NA_SE_SY_DECIDE);
    } else {
        sApi->ToggleForm(MARIO_FORM_KEY);
    }
}

void MarioWheel_Update(PlayState* play) {
    if (sButton == 0) {
        return;
    }
    if (play == NULL || IsInterrupted(play)) {
        Close();
        return;
    }

    const Input* input = &play->state.input[0];

    if (!(input->cur.button & sButton)) {
        LetGo();
        return;
    }
    sHeldFrames++;
    if (!sIsOpen && sHeldFrames >= HOLD_FRAMES) {
        Open();
    }
    if (sIsOpen) {
        PointWithStick(input);
    }
}

static void DrawEntry(Gfx** gfx, int32_t entry, float share) {
    const bool isPicked = entry == sPicked;
    const int32_t size = isPicked ? PICKED_ICON_SIZE : ICON_SIZE;
    const float angle = entry * FULL_TURN / ENTRY_COUNT;
    const int32_t x = (int32_t)(CENTER_X + sinf(angle) * RADIUS * share);
    const int32_t y = (int32_t)(CENTER_Y - cosf(angle) * RADIUS * share);
    const MarioIcon icon = (entry == LINK_ENTRY) ? MARIO_ICON_LINK : MarioModes_GetInfo((MarioMode)(entry - 1))->icon;
    const uint8_t alpha = (uint8_t)((isPicked ? 255 : 165) * share);

    MarioHud_Icon(gfx, MarioIcons_Get(icon), (MarioBox){ x - size / 2, y - size / 2, size, size },
                  (Color_RGBA8){ 255, 255, 255, alpha });
}

static void DrawWheel(PlayState* play) {
    if (!sIsOpen || play == NULL) {
        return;
    }

    const float share = fminf((float)(sHeldFrames - HOLD_FRAMES + 1) / OPEN_FRAMES, 1.0f);
    const int32_t left = OTRGetRectDimensionFromLeftEdge(0.0f);
    const int32_t right = OTRGetRectDimensionFromRightEdge(SCREEN_WIDTH);
    const char* name = (sPicked == LINK_ENTRY) ? "Link" : MarioModes_GetInfo((MarioMode)(sPicked - 1))->name;
    const MarioLabel label = {
        name, CENTER_X - MarioHud_GetTextWidth(name, 0.8f) * 0.5f, CENTER_Y - 6.0f, 0.8f, { 255, 255, 255, 255 }
    };
    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }
    MarioHud_Fill(&gfx, (MarioBox){ left, 0, right - left, SCREEN_HEIGHT },
                  (Color_RGBA8){ 0, 0, 0, (uint8_t)(110.0f * share) });
    for (int32_t entry = 0; entry < ENTRY_COUNT; entry++) {
        DrawEntry(&gfx, entry, share);
    }
    MarioHud_Text(&gfx, &label);
    MarioHud_End(play, gfx);
}

void MarioWheel_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawWheel);
}
