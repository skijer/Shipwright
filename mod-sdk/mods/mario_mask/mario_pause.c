#include "mario_pause.h"

#include "mario_dpad.h"
#include "mario_form.h"
#include "mario_item.h"
#include MARIO_KALEIDO_HEADER

#define CELL_LEFT 48
#define CELL_TOP 64
#define CELL_SIZE 28
#define CELL_STEP 32
#define PAGE_LEFT 43
#define PAGE_TOP 58
#define PAGE_WIDTH 234
#define PAGE_HEIGHT 134
#define CARD_LEFT 86
#define CARD_WIDTH 188
#define LINE_HEIGHT 11
#define SLOT_ICON_SIZE 16
#define SLOT_ROW_TOP (CELL_TOP + 58)
#define STICK_THRESHOLD 30
#define REPEAT_FIRST_FRAMES 10
#define REPEAT_NEXT_FRAMES 4
#define PULSE_FRAMES 40
#define SCREEN_MIDDLE 160.0f
#define PLATE_SCALE 0.75f

static const SOHModApi* sApi;
static int32_t sCursor;
static int32_t sHeldFrames;
static bool sWasShown;
// L turned the map over to his side.
static bool sIsOnMario;
static uint32_t sFrame;

static bool IsMapShown(PlayState* play) {
    return play != NULL && sApi->IsFormActive(MARIO_FORM_KEY) && MARIO_IS_MAP_PAGE_OPEN(play) &&
           play->msgCtx.msgMode == MSGMODE_NONE;
}

#ifndef S2H_MOD
// Mario wears none of Link's tunics, shields and boots.
static void KeepLinkClothes(void) {
    PlayState* play = gPlayState;

    if (play == NULL || play->pauseCtx.state != MARIO_PAUSE_STATE_OPEN || play->pauseCtx.pageIndex != PAUSE_EQUIP ||
        !(play->state.input[0].press.button & BTN_A) || !sApi->IsFormActive(MARIO_FORM_KEY)) {
        return;
    }
    play->state.input[0].press.button &= ~BTN_A;
    MARIO_PLAY_SFX(NA_SE_SY_ERROR);
}
#endif

// Taken before the pause menu reads it: with the debug tools on, L would open their editor instead.
static void TurnMapOver(void) {
    if (!IsMapShown(gPlayState)) {
        return;
    }

    Input* input = &gPlayState->state.input[0];

    if (!(input->press.button & BTN_L)) {
        return;
    }
    input->press.button &= ~BTN_L;
    sIsOnMario = !sIsOnMario;
    MARIO_PLAY_SFX(NA_SE_SY_WIN_SCROLL_RIGHT);
}

static void Choose(MarioMode mode) {
    if (mode == MarioModes_Get()) {
        return;
    }
    MarioModes_Switch(mode);
    MARIO_PLAY_SFX(NA_SE_SY_DECIDE);
}

static int32_t ReadStep(int32_t stick, bool isLower, bool isHigher) {
    if (isLower || stick < -STICK_THRESHOLD) {
        return -1;
    }
    return (isHigher || stick > STICK_THRESHOLD) ? 1 : 0;
}

// A held direction moves once, then again after a pause and steadily from there, as the game's own cursors do.
static bool ShouldMoveNow(bool isHeld) {
    if (!isHeld) {
        sHeldFrames = 0;
        return false;
    }
    sHeldFrames++;
    return sHeldFrames == 1 || (sHeldFrames > REPEAT_FIRST_FRAMES && sHeldFrames % REPEAT_NEXT_FRAMES == 0);
}

// From a page arrow on, the game's own code turns the page.
static void MoveToPageArrow(PauseContext* pause, int32_t step) {
    pause->cursorSpecialPos = (step < 0) ? PAUSE_CURSOR_PAGE_LEFT : PAUSE_CURSOR_PAGE_RIGHT;
    pause->MARIO_PAGE_TURN_TIMER = 0;
    MARIO_PLAY_SFX(NA_SE_SY_DECIDE);
}

static void LeavePageArrow(PauseContext* pause, const Input* input) {
    const bool isLeft = pause->cursorSpecialPos == PAUSE_CURSOR_PAGE_LEFT;

    if (isLeft ? input->rel.stick_x > STICK_THRESHOLD : input->rel.stick_x < -STICK_THRESHOLD) {
        pause->cursorSpecialPos = 0;
        sHeldFrames = 1;
        MARIO_PLAY_SFX(NA_SE_SY_CURSOR);
    }
}

static void MoveCursor(PauseContext* pause, const Input* input) {
    const uint32_t held = input->cur.button;
    const int32_t stepX = ReadStep(input->rel.stick_x, (held & BTN_DLEFT) != 0, (held & BTN_DRIGHT) != 0);
    const int32_t stepY = ReadStep(-input->rel.stick_y, (held & BTN_DUP) != 0, (held & BTN_DDOWN) != 0);

    if (!ShouldMoveNow(stepX != 0 || stepY != 0)) {
        return;
    }
    if (stepX != 0) {
        MoveToPageArrow(pause, stepX);
    } else {
        sCursor = (sCursor + stepY + MARIO_MODE_COUNT) % MARIO_MODE_COUNT;
        MARIO_PLAY_SFX(NA_SE_SY_CURSOR);
    }
}

// The page reads the same input as it draws: emptied, its hidden cursor never moves or equips.
static void SwallowInput(Input* input) {
    input->cur.button = 0;
    input->press.button = 0;
    input->rel.button = 0;
    input->cur.stick_x = 0;
    input->cur.stick_y = 0;
    input->rel.stick_x = 0;
    input->rel.stick_y = 0;
}

// Turning to the page leaves the game's cursor on an arrow; here it starts on the mode in use.
static void OpenPage(PauseContext* pause) {
    pause->cursorSpecialPos = 0;
    sCursor = MarioModes_Get();
    sHeldFrames = 0;
    sWasShown = true;
}

static void UpdatePage(PlayState* play, Input* input, bool* handled) {
    PauseContext* pause = &play->pauseCtx;

    if (!IsMapShown(play) || !sIsOnMario) {
        sWasShown = false;
        return;
    }
    if (!sWasShown) {
        OpenPage(pause);
    }
    // The place under the hidden cursor would show its name.
    pause->namedItem = PAUSE_ITEM_NONE;
    if (input->press.button & (BTN_START | BTN_B | BTN_Z | BTN_R)) {
        return;
    }
    if (pause->cursorSpecialPos != 0) {
        LeavePageArrow(pause, input);
        return;
    }
    if (!*handled) {
        if (input->press.button & BTN_A) {
            Choose((MarioMode)sCursor);
        } else {
            MoveCursor(pause, input);
        }
    }
    SwallowInput(input);
    MARIO_CLEAR_PAUSE_STICK(pause);
    *handled = true;
}

static uint8_t GetPulse(void) {
    const uint32_t phase = sFrame % PULSE_FRAMES;
    const uint32_t rise = (phase < PULSE_FRAMES / 2) ? phase : PULSE_FRAMES - phase;

    return (uint8_t)(140 + 115 * rise / (PULSE_FRAMES / 2));
}

static void DrawCell(Gfx** gfx, MarioMode mode, bool hasCursor) {
    const MarioBox cell = { CELL_LEFT, CELL_TOP + mode * CELL_STEP, CELL_SIZE, CELL_SIZE };
    const MarioBox rim = { cell.left - 2, cell.top - 2, cell.width + 4, cell.height + 4 };
    const bool isCurrent = MarioModes_Get() == mode;

    MarioHud_Fill(gfx, rim, isCurrent ? (Color_RGBA8){ 170, 30, 30, 255 } : (Color_RGBA8){ 25, 35, 80, 255 });
    MarioHud_Icon(gfx, MarioIcons_Get(MarioModes_GetInfo(mode)->icon), cell, (Color_RGBA8){ 255, 255, 255, 255 });
    MarioHud_Frame(gfx, rim, isCurrent ? (Color_RGBA8){ 255, 220, 60, 255 } : (Color_RGBA8){ 110, 130, 200, 255 });
    if (hasCursor) {
        const MarioBox cursor = { rim.left - 2, rim.top - 2, rim.width + 4, rim.height + 4 };

        MarioHud_Frame(gfx, cursor, (Color_RGBA8){ 255, 255, 120, GetPulse() });
        MarioHud_Frame(gfx, (MarioBox){ rim.left - 1, rim.top - 1, rim.width + 2, rim.height + 2 },
                       (Color_RGBA8){ 255, 255, 120, GetPulse() });
    }
}

static void DrawSlots(Gfx** gfx, MarioMode mode) {
    static const char* const kDirections[MARIO_DPAD_COUNT] = { "Up", "Left", "Down", "Right" };

    for (int32_t direction = 0; direction < MARIO_DPAD_COUNT && MarioDPad_IsTaken(mode); direction++) {
        const MarioDPadSlot* slot = MarioDPad_GetSlot(mode, (MarioDPadDirection)direction);
        const int32_t left = CARD_LEFT + 6 + (direction % 2) * (CARD_WIDTH / 2);
        const int32_t top = SLOT_ROW_TOP + 14 + (direction / 2) * (SLOT_ICON_SIZE + 6);
        const uint8_t shade = sApi->IsCustomItemOwned(slot->itemKey) ? 255 : 70;
        const MarioLabel way = {
            kDirections[direction], left + SLOT_ICON_SIZE + 3.0f, (float)top - 1.0f, 0.5f, { 255, 225, 110, 255 }
        };
        const MarioLabel name = {
            slot->name, left + SLOT_ICON_SIZE + 3.0f, top + 7.0f, 0.55f, { shade, shade, shade, 255 }
        };

        MarioHud_Icon(gfx, MarioIcons_Get(slot->icon), (MarioBox){ left, top, SLOT_ICON_SIZE, SLOT_ICON_SIZE },
                      (Color_RGBA8){ shade, shade, shade, 255 });
        MarioHud_Text(gfx, &way);
        MarioHud_Text(gfx, &name);
    }
}

static void DrawCard(Gfx** gfx, MarioMode mode) {
    const MarioModeInfo* info = MarioModes_GetInfo(mode);
    const MarioBox card = { CARD_LEFT, CELL_TOP - 2, CARD_WIDTH, CELL_STEP * MARIO_MODE_COUNT };
    const MarioLabel title = { info->name, CARD_LEFT + 6.0f, CELL_TOP + 1.0f, 0.85f, { 255, 90, 80, 255 } };
    const MarioLabel state = { MarioModes_Get() == mode ? "In use" : "A: use",
                               CARD_LEFT + CARD_WIDTH - 44.0f,
                               CELL_TOP + 3.0f,
                               0.6f,
                               { 120, 255, 140, 255 } };

    MarioHud_Fill(gfx, card, (Color_RGBA8){ 12, 16, 44, 225 });
    MarioHud_Frame(gfx, card, (Color_RGBA8){ 110, 130, 200, 255 });
    MarioHud_Text(gfx, &title);
    MarioHud_Text(gfx, &state);
    for (int32_t line = 0; line < MARIO_MODE_LINE_MAX && info->moves[line] != NULL; line++) {
        const MarioLabel move = {
            info->moves[line], CARD_LEFT + 6.0f, CELL_TOP + 18.0f + line * LINE_HEIGHT, 0.6f, { 235, 240, 255, 255 }
        };

        MarioHud_Text(gfx, &move);
    }
    DrawSlots(gfx, mode);
}

static void DrawModes(PlayState* play, Gfx** gfx) {
    MarioHud_Fill(gfx, (MarioBox){ PAGE_LEFT, PAGE_TOP, PAGE_WIDTH, PAGE_HEIGHT }, (Color_RGBA8){ 26, 24, 20, 255 });
    for (int32_t mode = 0; mode < MARIO_MODE_COUNT; mode++) {
        DrawCell(gfx, (MarioMode)mode, mode == sCursor && play->pauseCtx.cursorSpecialPos == 0);
    }
    DrawCard(gfx, (MarioMode)sCursor);
}

// The page names the place under its hidden cursor on every frame, so the plate is covered with the mode's name.
static void DrawPlateName(Gfx** gfx, MarioMode mode) {
    const char* text = MarioModes_GetInfo(mode)->name;
    const float left = SCREEN_MIDDLE - MarioHud_GetTextWidth(text, PLATE_SCALE) * 0.5f;
    const MarioLabel name = { text, left, 201.0f, PLATE_SCALE, { 255, 255, 255, 255 } };

    MarioHud_Fill(gfx, (MarioBox){ 102, 199, 116, 16 }, (Color_RGBA8)MARIO_PLATE_COLOR);
    MarioHud_Text(gfx, &name);
}

static void DrawTurnHint(Gfx** gfx) {
    const MarioLabel hint = {
        sIsOnMario ? "L: Map" : "L: Mario's styles", PAGE_LEFT + 4.0f, PAGE_TOP - 6.0f, 0.55f, { 255, 225, 110, 255 }
    };

    MarioHud_Text(gfx, &hint);
}

static void DrawPage(PlayState* play) {
    if (!IsMapShown(play)) {
        return;
    }
    sFrame++;

    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }
    if (sIsOnMario) {
        DrawModes(play, &gfx);
        DrawPlateName(&gfx, (MarioMode)sCursor);
    }
    DrawTurnHint(&gfx);
    MarioHud_End(play, gfx);
}

void MarioPause_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnGameStateMainStart, TurnMapOver);
#ifndef S2H_MOD
    SOH_REGISTER_HOOK(api, OnGameStateMainStart, KeepLinkClothes);
#endif
    SOH_REGISTER_HOOK(api, OnKaleidoInput, UpdatePage);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawPage);
}
