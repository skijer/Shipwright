#include "tooie_pause_forms.h"

#include <assert.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>
#include <textures/icon_item_24_static/icon_item_24_static.h>

#include "tooie_character.h"
#include "tooie_first_person.h"
#include "tooie_item_icons.h"
#include "tooie_pause_info.h"
#include "tooie_pause_style.h"
#include "tooie_portraits.h"
#include "tooie_text.h"
#include "tooie_transform.h"
#include "tooie_unlock_catalog.h"

#define PAUSE_STATE_OPEN 6
// Inside the page's frame: its title, the Z and R arrows and the stick's page turns stay the game's.
#define PANEL_LEFT 46
#define PANEL_TOP 55
#define PANEL_WIDTH 228
#define PANEL_HEIGHT 170
#define CONTENT_LEFT (PANEL_LEFT + 5)
#define CONTENT_TOP (PANEL_TOP + 5)
#define PREVIEW_WIDTH 78
#define PREVIEW_HEIGHT 132
#define PREVIEW_FRAME 2
#define GRID_LEFT (CONTENT_LEFT + PREVIEW_WIDTH + 4)
#define CELL_SIZE 26
#define PORTRAIT_SIZE 24
#define ROW_LABEL_HEIGHT 10
#define ROW_ICON_SIZE 10
#define FOOTER_TOP (CONTENT_TOP + PREVIEW_HEIGHT + 2)
#define FOOTER_NAME_SCALE 0.6f
#define PROMPT_TOP (FOOTER_TOP + 12)
#define PROMPT_SPACING 10.0f
#define FIRST_PERSON_PROMPT_HEIGHT 14
// The Mumbo row's free fifth column holds the shop's tokens left.
#define WALLET_LEFT (GRID_LEFT + CELL_SIZE * 4 + 2)
#define WALLET_TOP (CONTENT_TOP + ROW_LABEL_HEIGHT * 3 + CELL_SIZE * 3)
#define LINE_HEIGHT 9.0f
#define CURRENCY_ICON_SIZE 12
#define PRICE_ICON_SIZE 9
// The merged wallet stands its three icons side by side.
#define MERGED_ICON_SIZE 9
#define CURRENT_MARK_SIZE 10
#define QUEST_ICON_SIZE 24
#define CURSOR_FRAME 2
#define CURSOR_PULSE_FRAMES 40
#define CURSOR_MIN_ALPHA 150
#define STICK_THRESHOLD 30
#define REPEAT_FIRST_FRAMES 10
#define REPEAT_NEXT_FRAMES 4
#define LABEL_SIZE 64
// Index 0 of the menu's Character and Transformation lists: the pair, untransformed.
#define PAIR_CHOICE 0

typedef enum FormAccess {
    FORM_ACCESS_OPEN,
    FORM_ACCESS_FOR_SALE,
    FORM_ACCESS_LOCKED,
    FORM_ACCESS_NEEDS_BK_ROM,
} FormAccess;

typedef enum EntryKind {
    ENTRY_CHARACTER,
    ENTRY_DRAGON,
    ENTRY_FORM,
} EntryKind;

typedef struct Entry {
    TooieUnlockForm form;
    EntryKind kind;
} Entry;

typedef struct Row {
    const char* label;
    int32_t iconSprite;
    const Entry* entries;
    int32_t count;
} Row;

// What the menu asks Banjo to be: a character, Dragon Kazooie in it, and a transformation of the pair (PAIR for none).
typedef struct Wearing {
    TooieUnlockForm who;
    TooieUnlockForm form;
    bool isDragon;
} Wearing;

// One frame of the page: the requests read once for every cell.
typedef struct PageView {
    PlayState* play;
    Gfx** gfx;
    Wearing wearing;
} PageView;

static const Entry kCharacterRow[] = {
    { TOOIE_UNLOCK_FORM_PAIR, ENTRY_CHARACTER },        { TOOIE_UNLOCK_FORM_BANJO, ENTRY_CHARACTER },
    { TOOIE_UNLOCK_FORM_KAZOOIE, ENTRY_CHARACTER },     { TOOIE_UNLOCK_FORM_MUMBO, ENTRY_CHARACTER },
    { TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE, ENTRY_DRAGON },
};

static const Entry kHumbaRow[] = {
    { TOOIE_UNLOCK_FORM_STONY, ENTRY_FORM },     { TOOIE_UNLOCK_FORM_DETONATOR, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_MONEY_VAN, ENTRY_FORM }, { TOOIE_UNLOCK_FORM_SNOWBALL, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_BEE, ENTRY_FORM },
};

static const Entry kHumbaMoreRow[] = {
    { TOOIE_UNLOCK_FORM_WASHING_MACHINE, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_SUBMARINE, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_DADDY_TREX, ENTRY_FORM },
};

static const Entry kMumboRow[] = {
    { TOOIE_UNLOCK_FORM_BK_TERMITE, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_BK_PUMPKIN, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_BK_WALRUS, ENTRY_FORM },
    { TOOIE_UNLOCK_FORM_BK_CROCODILE, ENTRY_FORM },
};

static const Row kRows[] = {
    { "Characters", TOOIE_SPRITE_BANJO_HEAD, kCharacterRow, ARRAY_COUNT(kCharacterRow) },
    { "Humba Wumba", TOOIE_SPRITE_HUMBA_HEAD, kHumbaRow, ARRAY_COUNT(kHumbaRow) },
    { NULL, 0, kHumbaMoreRow, ARRAY_COUNT(kHumbaMoreRow) },
    { "Mumbo (Banjo-Kazooie)", TOOIE_SPRITE_MUMBO_HEAD, kMumboRow, ARRAY_COUNT(kMumboRow) },
};

#define ROW_COUNT ((int32_t)ARRAY_COUNT(kRows))

static const TooieLook kFormLooks[TOOIE_UNLOCK_FORM_COUNT] = {
    [TOOIE_UNLOCK_FORM_PAIR] = TOOIE_LOOK_PAIR,
    [TOOIE_UNLOCK_FORM_BANJO] = TOOIE_LOOK_BANJO,
    [TOOIE_UNLOCK_FORM_KAZOOIE] = TOOIE_LOOK_KAZOOIE,
    [TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE] = TOOIE_LOOK_DRAGON_KAZOOIE,
    [TOOIE_UNLOCK_FORM_MUMBO] = TOOIE_LOOK_MUMBO,
    [TOOIE_UNLOCK_FORM_STONY] = TOOIE_LOOK_STONY,
    [TOOIE_UNLOCK_FORM_DETONATOR] = TOOIE_LOOK_DETONATOR,
    [TOOIE_UNLOCK_FORM_MONEY_VAN] = TOOIE_LOOK_MONEY_VAN,
    [TOOIE_UNLOCK_FORM_SNOWBALL] = TOOIE_LOOK_SNOWBALL,
    [TOOIE_UNLOCK_FORM_BEE] = TOOIE_LOOK_BEE,
    [TOOIE_UNLOCK_FORM_WASHING_MACHINE] = TOOIE_LOOK_WASHING_MACHINE,
    [TOOIE_UNLOCK_FORM_SUBMARINE] = TOOIE_LOOK_SUBMARINE,
    [TOOIE_UNLOCK_FORM_DADDY_TREX] = TOOIE_LOOK_DADDY_TREX,
    [TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH] = TOOIE_LOOK_GOLDEN_GOLIATH,
    [TOOIE_UNLOCK_FORM_BK_TERMITE] = TOOIE_LOOK_BK_TERMITE,
    [TOOIE_UNLOCK_FORM_BK_PUMPKIN] = TOOIE_LOOK_BK_PUMPKIN,
    [TOOIE_UNLOCK_FORM_BK_WALRUS] = TOOIE_LOOK_BK_WALRUS,
    [TOOIE_UNLOCK_FORM_BK_CROCODILE] = TOOIE_LOOK_BK_CROCODILE,
};

static const Color_RGB8 kCellColor = { 34, 26, 18 };
static const Color_RGBA8 kCellEdgeColor = { 96, 70, 30, 255 };
static const Color_RGB8 kPreviewColor = { 12, 22, 58 };
static const Color_RGBA8 kWhite = { 255, 255, 255, 255 };
static const Color_RGBA8 kDimTextColor = { 170, 170, 190, 255 };
static const Color_RGBA8 kLockedTextColor = { 220, 120, 100, 255 };
static const Color_RGB8 kOpenTint = { 255, 255, 255 };
static const Color_RGB8 kForSaleTint = { 70, 70, 110 };
static const Color_RGB8 kLockedTint = { 0, 0, 0 };
static const Color_RGB8 kDragonOffTint = { 110, 110, 130 };

static const SOHModApi* sApi;
static int32_t sRow;
static int32_t sColumn;
static int32_t sHeldFrames;
static bool sWasShown;
static bool sIsInfoOpen;
static uint32_t sDrawnFrames;
// Dragon Kazooie for the pair and for Kazooie: the toggle's state, kept while Banjo or a transformation plays.
static bool sWantsDragon;

static bool IsBanjoPageShown(const PlayState* play) {
    const PauseContext* pause = &play->pauseCtx;

    return sApi->IsFormActive(TOOIE_FORM_KEY) && bt_is_rom_loaded() && pause->state == PAUSE_STATE_OPEN &&
           pause->pageIndex == PAUSE_EQUIP && pause->unk_1E4 == 0 && play->msgCtx.msgMode == MSGMODE_NONE;
}

static FormAccess GetAccess(TooieUnlockForm form) {
    const int32_t transformation = TooieTransform_FindChoice(form);

    if (transformation >= 0 && !TooieTransform_IsBkFormReady(transformation)) {
        return FORM_ACCESS_NEEDS_BK_ROM;
    }
    if (TooieUnlocks_IsFormUnlocked(form)) {
        return FORM_ACCESS_OPEN;
    }
    if (TooieUnlocks_GetFormCurrency(form) != TOOIE_UNLOCK_CURRENCY_NONE) {
        return FORM_ACCESS_FOR_SALE;
    }
    return FORM_ACCESS_LOCKED;
}

static Wearing ReadPairWearing(int32_t transformation) {
    for (int32_t form = TOOIE_UNLOCK_FORM_PAIR + 1; form < TOOIE_UNLOCK_FORM_COUNT; form++) {
        if (TooieTransform_FindChoice(form) != transformation) {
            continue;
        }
        switch (form) {
            case TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE:
                return (Wearing){ TOOIE_UNLOCK_FORM_PAIR, TOOIE_UNLOCK_FORM_PAIR, true };
            case TOOIE_UNLOCK_FORM_MUMBO:
                return (Wearing){ TOOIE_UNLOCK_FORM_MUMBO, TOOIE_UNLOCK_FORM_PAIR, false };
            default:
                return (Wearing){ TOOIE_UNLOCK_FORM_PAIR, form, false };
        }
    }
    return (Wearing){ TOOIE_UNLOCK_FORM_PAIR, TOOIE_UNLOCK_FORM_PAIR, false };
}

// Requests, not what Banjo wears yet: the switch happens once the game runs again.
static Wearing ReadWearing(void) {
    const int32_t character = TooieCharacter_GetRequestedChoice();

    if (character == TooieCharacter_FindChoice(TOOIE_UNLOCK_FORM_BANJO)) {
        return (Wearing){ TOOIE_UNLOCK_FORM_BANJO, TOOIE_UNLOCK_FORM_PAIR, false };
    }
    if (character == TooieCharacter_FindChoice(TOOIE_UNLOCK_FORM_KAZOOIE)) {
        return (Wearing){ TOOIE_UNLOCK_FORM_KAZOOIE, TOOIE_UNLOCK_FORM_PAIR, false };
    }
    if (character == TooieCharacter_FindChoice(TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE)) {
        return (Wearing){ TOOIE_UNLOCK_FORM_KAZOOIE, TOOIE_UNLOCK_FORM_PAIR, true };
    }
    return ReadPairWearing(TooieTransform_GetRequestedChoice());
}

static bool IsCurrent(const Entry* entry, const Wearing* wearing) {
    switch (entry->kind) {
        case ENTRY_CHARACTER:
            return wearing->form == TOOIE_UNLOCK_FORM_PAIR && wearing->who == entry->form;
        case ENTRY_DRAGON:
            return wearing->isDragon;
        case ENTRY_FORM:
            return wearing->form == entry->form;
        default:
            assert(!"unknown entry kind");
            return false;
    }
}

static TooieLook GetWearingLook(const Wearing* wearing) {
    if (wearing->form != TOOIE_UNLOCK_FORM_PAIR) {
        return kFormLooks[wearing->form];
    }
    if (wearing->who == TOOIE_UNLOCK_FORM_PAIR && wearing->isDragon) {
        return TOOIE_LOOK_PAIR_DRAGON;
    }
    if (wearing->who == TOOIE_UNLOCK_FORM_KAZOOIE && wearing->isDragon) {
        return TOOIE_LOOK_DRAGON_KAZOOIE;
    }
    return kFormLooks[wearing->who];
}

// The pair's and Kazooie's cells follow the dragon toggle.
static TooieLook GetEntryLook(const Entry* entry) {
    const Wearing shown = { entry->form, TOOIE_UNLOCK_FORM_PAIR, sWantsDragon };

    return (entry->kind == ENTRY_CHARACTER) ? GetWearingLook(&shown) : kFormLooks[entry->form];
}

static const char* GetCharacterName(TooieUnlockForm who, bool isDragon) {
    if (isDragon && who == TOOIE_UNLOCK_FORM_PAIR) {
        return "Banjo & Dragon Kazooie";
    }
    if (isDragon && who == TOOIE_UNLOCK_FORM_KAZOOIE) {
        return "Dragon Kazooie";
    }
    return TooieUnlockCatalog_GetForm(who)->name;
}

static const char* GetEntryName(const Entry* entry) {
    if (entry->kind == ENTRY_CHARACTER) {
        return GetCharacterName(entry->form, sWantsDragon);
    }
    return TooieUnlockCatalog_GetForm(entry->form)->name;
}

static const char* GetWearingName(const Wearing* wearing) {
    if (wearing->form != TOOIE_UNLOCK_FORM_PAIR) {
        return TooieUnlockCatalog_GetForm(wearing->form)->name;
    }
    return GetCharacterName(wearing->who, wearing->isDragon);
}

static void AskFor(int32_t character, int32_t transformation) {
    TooieTransform_Request(transformation);
    TooieCharacter_Request(character);
    CVarSave();
}

// Characters other than the pair play untransformed; Mumbo and the forms are transformations of the pair.
static void RequestForm(TooieUnlockForm form) {
    switch (form) {
        case TOOIE_UNLOCK_FORM_PAIR:
            AskFor(PAIR_CHOICE,
                   sWantsDragon ? TooieTransform_FindChoice(TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE) : PAIR_CHOICE);
            return;
        case TOOIE_UNLOCK_FORM_BANJO:
            AskFor(TooieCharacter_FindChoice(TOOIE_UNLOCK_FORM_BANJO), PAIR_CHOICE);
            return;
        case TOOIE_UNLOCK_FORM_KAZOOIE:
            AskFor(
                TooieCharacter_FindChoice(sWantsDragon ? TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE : TOOIE_UNLOCK_FORM_KAZOOIE),
                PAIR_CHOICE);
            return;
        default:
            AskFor(PAIR_CHOICE, TooieTransform_FindChoice(form));
            return;
    }
}

static void ToggleDragon(void) {
    const Wearing wearing = ReadWearing();
    const bool isUntransformed = wearing.form == TOOIE_UNLOCK_FORM_PAIR;

    sWantsDragon = !sWantsDragon;
    if (isUntransformed && (wearing.who == TOOIE_UNLOCK_FORM_PAIR || wearing.who == TOOIE_UNLOCK_FORM_KAZOOIE)) {
        RequestForm(wearing.who);
    }
}

static void UseOpenEntry(const Entry* entry) {
    if (entry->kind == ENTRY_DRAGON) {
        ToggleDragon();
    } else {
        RequestForm(entry->form);
    }
    Sfx_PlaySfxCentered(NA_SE_SY_DECIDE);
}

static void Choose(const Entry* entry) {
    switch (GetAccess(entry->form)) {
        case FORM_ACCESS_OPEN:
            UseOpenEntry(entry);
            return;
        case FORM_ACCESS_FOR_SALE:
            Sfx_PlaySfxCentered(TooieUnlocks_BuyForm(entry->form) ? NA_SE_SY_GET_RUPY : NA_SE_SY_ERROR);
            return;
        case FORM_ACCESS_LOCKED:
        case FORM_ACCESS_NEEDS_BK_ROM:
            Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
            return;
        default:
            assert(!"unknown form access");
            return;
    }
}

static const Entry* GetCursorEntry(void) {
    return &kRows[sRow].entries[sColumn];
}

static int32_t ReadStep(int8_t stick, bool isLower, bool isHigher) {
    if (isLower || stick < -STICK_THRESHOLD) {
        return -1;
    }
    if (isHigher || stick > STICK_THRESHOLD) {
        return 1;
    }
    return 0;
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

// The game's KaleidoScope_MoveCursorToSpecialPos: its page toggles turn the page from the arrow.
static void MoveToPageArrow(PauseContext* pause, uint16_t arrow) {
    pause->cursorSpecialPos = arrow;
    pause->pageSwitchTimer = 0;
    Sfx_PlaySfxCentered(NA_SE_SY_DECIDE);
}

static void MoveAcross(PauseContext* pause, int32_t stepX) {
    const int32_t column = sColumn + stepX;

    if (column < 0) {
        MoveToPageArrow(pause, PAUSE_CURSOR_PAGE_LEFT);
        return;
    }
    if (column >= kRows[sRow].count) {
        MoveToPageArrow(pause, PAUSE_CURSOR_PAGE_RIGHT);
        return;
    }
    sColumn = column;
    Sfx_PlaySfxCentered(NA_SE_SY_CURSOR);
}

static void MoveDown(int32_t stepY) {
    sRow = (sRow + stepY + ROW_COUNT) % ROW_COUNT;
    sColumn = MIN(sColumn, kRows[sRow].count - 1);
    Sfx_PlaySfxCentered(NA_SE_SY_CURSOR);
}

// Back from an arrow the cursor enters the grid on that side.
static void LeavePageArrow(PauseContext* pause, int32_t stepX) {
    const bool isEnteringFromLeft = pause->cursorSpecialPos == PAUSE_CURSOR_PAGE_LEFT && stepX > 0;
    const bool isEnteringFromRight = pause->cursorSpecialPos == PAUSE_CURSOR_PAGE_RIGHT && stepX < 0;

    if (!isEnteringFromLeft && !isEnteringFromRight) {
        return;
    }
    pause->cursorSpecialPos = 0;
    sColumn = isEnteringFromLeft ? 0 : kRows[sRow].count - 1;
    Sfx_PlaySfxCentered(NA_SE_SY_CURSOR);
}

static void MoveCursor(PauseContext* pause, const Input* input) {
    const int32_t stepX = ReadStep(input->rel.stick_x, CHECK_BTN_ALL(input->cur.button, BTN_DLEFT),
                                   CHECK_BTN_ALL(input->cur.button, BTN_DRIGHT));
    const int32_t stepY = ReadStep(-input->rel.stick_y, CHECK_BTN_ALL(input->cur.button, BTN_DUP),
                                   CHECK_BTN_ALL(input->cur.button, BTN_DDOWN));

    if (!ShouldMoveNow(stepX != 0 || stepY != 0)) {
        return;
    }
    if (pause->cursorSpecialPos != 0) {
        LeavePageArrow(pause, stepX);
    } else if (stepX != 0) {
        MoveAcross(pause, stepX);
    } else {
        MoveDown(stepY);
    }
}

// The equipment page reads the same input while it draws: emptied, its hidden cursor never moves or equips.
static void SwallowInput(Input* input) {
    input->cur.button = 0;
    input->press.button = 0;
    input->rel.button = 0;
    input->cur.stick_x = 0;
    input->cur.stick_y = 0;
    input->rel.stick_x = 0;
    input->rel.stick_y = 0;
}

static void OpenInfo(void) {
    sIsInfoOpen = true;
    Sfx_PlaySfxCentered(NA_SE_SY_DECIDE);
}

static void CloseInfo(void) {
    sIsInfoOpen = false;
    Sfx_PlaySfxCentered(NA_SE_SY_CANCEL);
}

static void ToggleFirstPerson(void) {
    TooieFirstPerson_Toggle();
    Sfx_PlaySfxCentered(NA_SE_SY_DECIDE);
}

static void UseInfoInput(const Input* input) {
    if (CHECK_BTN_ANY(input->press.button, BTN_A | BTN_B | BTN_CUP)) {
        CloseInfo();
    }
}

static void UsePageInput(PauseContext* pause, const Input* input) {
    const bool isOnGrid = pause->cursorSpecialPos == 0;

    if (isOnGrid && CHECK_BTN_ALL(input->press.button, BTN_A)) {
        Choose(GetCursorEntry());
    } else if (isOnGrid && CHECK_BTN_ALL(input->press.button, BTN_CUP)) {
        OpenInfo();
    } else if (CHECK_BTN_ALL(input->press.button, BTN_CDOWN)) {
        ToggleFirstPerson();
    } else {
        MoveCursor(pause, input);
    }
}

static void UpdatePage(PlayState* play, Input* input, bool* handled) {
    PauseContext* pause = &play->pauseCtx;

    if (!IsBanjoPageShown(play)) {
        return;
    }
    // Start closes the pause and B asks to save, as on every page; over the description B only closes it.
    if (CHECK_BTN_ALL(input->press.button, BTN_START) || (!sIsInfoOpen && CHECK_BTN_ALL(input->press.button, BTN_B))) {
        return;
    }
    if (!*handled) {
        if (sIsInfoOpen) {
            UseInfoInput(input);
        } else {
            UsePageInput(pause, input);
        }
    }
    SwallowInput(input);
    *handled = true;
}

static Color_RGB8 GetAccessTint(FormAccess access) {
    switch (access) {
        case FORM_ACCESS_OPEN:
            return kOpenTint;
        case FORM_ACCESS_FOR_SALE:
            return kForSaleTint;
        default:
            return kLockedTint;
    }
}

static Color_RGB8 GetPortraitTint(const Entry* entry) {
    const FormAccess access = GetAccess(entry->form);
    const bool isDragonOff = entry->kind == ENTRY_DRAGON && access == FORM_ACCESS_OPEN && !sWantsDragon;

    return isDragonOff ? kDragonOffTint : GetAccessTint(access);
}

static void DrawPortrait(const PageView* view, const Entry* entry, int32_t left, int32_t top) {
    const int32_t inset = (CELL_SIZE - PORTRAIT_SIZE) / 2;
    const TooiePortraitDraw draw = {
        .look = GetEntryLook(entry),
        .left = left + inset,
        .top = top + inset,
        .width = PORTRAIT_SIZE,
        .height = PORTRAIT_SIZE,
        .background = kCellColor,
        .tint = GetPortraitTint(entry),
    };

    if (!TooiePortraits_DrawStill(view->play, view->gfx, &draw)) {
        const Color_RGBA8 cellColor = { kCellColor.r, kCellColor.g, kCellColor.b, 255 };
        const TooieText unknown = {
            .text = "?",
            .x = left + CELL_SIZE * 0.5f,
            .top = top + CELL_SIZE * 0.35f,
            .align = TOOIE_TEXT_CENTER,
            .color = kDimTextColor,
        };

        TooiePauseStyle_DrawFill(view->gfx, (TooieBox){ draw.left, draw.top, draw.width, draw.height }, cellColor);
        TooieText_Draw(view->gfx, &unknown);
    }
}

typedef struct CurrencyIcon {
    const char* texture;
    int32_t size;
} CurrencyIcon;

static CurrencyIcon GetCountedIcon(TooieUnlockCategory category) {
    const char* texture = TooieItemIcons_GetPath(TooieUnlockCatalog_GetCounted(category)->spriteId);

    return (CurrencyIcon){ texture, TOOIE_ITEM_ICON_SIZE };
}

// The same painted icon the item shows in its textbox, or the game's own Gold Skulltula token.
static CurrencyIcon GetCurrencyIcon(TooieUnlockCurrency currency) {
    switch (currency) {
        case TOOIE_UNLOCK_CURRENCY_GLOWBO:
            return GetCountedIcon(TOOIE_CATEGORY_GLOWBOS);
        case TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN:
            return GetCountedIcon(TOOIE_CATEGORY_MUMBO_TOKENS);
        default:
            return (CurrencyIcon){ gQuestIconGoldSkulltulaTex, QUEST_ICON_SIZE };
    }
}

static void DrawCurrencyIcon(Gfx** gfx, TooieUnlockCurrency currency, int32_t left, int32_t top, int32_t size) {
    const CurrencyIcon icon = GetCurrencyIcon(currency);

    Gfx_SetupDL_39Ptr(gfx);
    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, 255, 255, 255, 255);
    gDPLoadTextureBlock((*gfx)++, icon.texture, G_IM_FMT_RGBA, G_IM_SIZ_32b, icon.size, icon.size, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, left * 4, top * 4, (left + size) * 4, (top + size) * 4, G_TX_RENDERTILE, 0, 0,
                            (icon.size << 10) / size, (icon.size << 10) / size);
}

static void DrawPriceBadge(Gfx** gfx, const Entry* entry, int32_t left, int32_t top) {
    char price[LABEL_SIZE];
    const TooieText text = {
        .text = price,
        .x = left + CELL_SIZE - 1,
        .top = top + CELL_SIZE - LINE_HEIGHT,
        .align = TOOIE_TEXT_RIGHT,
        .color = kWhite,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };

    snprintf(price, LABEL_SIZE, "%d", TooieUnlocks_GetFormPrice(entry->form));
    DrawCurrencyIcon(gfx, TooieUnlocks_GetFormCurrency(entry->form), left + 1, top + CELL_SIZE - PRICE_ICON_SIZE - 1,
                     PRICE_ICON_SIZE);
    TooieText_Draw(gfx, &text);
}

static void DrawDragonBadge(Gfx** gfx, int32_t left, int32_t top) {
    const TooieText badge = {
        .text = sWantsDragon ? "On" : "Off",
        .x = left + CELL_SIZE * 0.5f,
        .top = top + CELL_SIZE - LINE_HEIGHT,
        .align = TOOIE_TEXT_CENTER,
        .color = sWantsDragon ? kWhite : kDimTextColor,
        .fill = sWantsDragon ? TOOIE_TEXT_FILL_GOLD : TOOIE_TEXT_FILL_NONE,
        .hasShadow = true,
    };

    TooieText_Draw(gfx, &badge);
}

// The cursor's gold rim breathes, as the game's highlighted options pulse.
static uint8_t GetCursorAlpha(void) {
    const uint32_t phase = sDrawnFrames % CURSOR_PULSE_FRAMES;
    const uint32_t half = CURSOR_PULSE_FRAMES / 2;
    const uint32_t rise = (phase < half) ? phase : CURSOR_PULSE_FRAMES - phase;

    return (uint8_t)(CURSOR_MIN_ALPHA + (255 - CURSOR_MIN_ALPHA) * rise / half);
}

static void DrawCell(const PageView* view, int32_t row, int32_t column, int32_t top) {
    Gfx** gfx = view->gfx;
    const Entry* entry = &kRows[row].entries[column];
    const int32_t left = GRID_LEFT + column * CELL_SIZE;
    const bool isCursor = row == sRow && column == sColumn && view->play->pauseCtx.cursorSpecialPos == 0;
    const TooieBox cell = { left, top, CELL_SIZE, CELL_SIZE };
    const FormAccess access = GetAccess(entry->form);

    TooiePauseStyle_DrawFill(gfx, cell, kCellEdgeColor);
    DrawPortrait(view, entry, left, top);
    if (access == FORM_ACCESS_FOR_SALE) {
        DrawPriceBadge(gfx, entry, left, top);
    } else if (access == FORM_ACCESS_OPEN && entry->kind == ENTRY_DRAGON) {
        DrawDragonBadge(gfx, left, top);
    }
    if (IsCurrent(entry, &view->wearing)) {
        TooiePauseStyle_DrawSprite(gfx, TOOIE_SPRITE_JIGGY, 0, left + CELL_SIZE - CURRENT_MARK_SIZE, top,
                                   CURRENT_MARK_SIZE, kWhite);
    }
    if (isCursor) {
        TooiePauseStyle_DrawGoldFrame(gfx, cell, CURSOR_FRAME, GetCursorAlpha());
    }
}

static void DrawRowLabel(Gfx** gfx, const Row* row, int32_t top) {
    const TooieText label = {
        .text = row->label,
        .x = GRID_LEFT + ROW_ICON_SIZE + 2,
        .top = top + 2,
        .align = TOOIE_TEXT_LEFT,
        .color = kWhite,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };

    TooiePauseStyle_DrawSprite(gfx, row->iconSprite, 0, GRID_LEFT, top, ROW_ICON_SIZE, kWhite);
    TooieText_Draw(gfx, &label);
}

static void DrawGrid(const PageView* view) {
    int32_t top = CONTENT_TOP;

    for (int32_t row = 0; row < ROW_COUNT; row++) {
        if (kRows[row].label != NULL) {
            DrawRowLabel(view->gfx, &kRows[row], top);
            top += ROW_LABEL_HEIGHT;
        }
        for (int32_t column = 0; column < kRows[row].count; column++) {
            DrawCell(view, row, column, top);
        }
        top += CELL_SIZE;
    }
}

static void DrawFirstPersonPrompt(Gfx** gfx, const TooieBox* frame) {
    const char* label = TooieFirstPerson_IsOn() ? "FPS: on" : "FPS: off";
    const float left = frame->left + (frame->width - TooiePauseStyle_MeasurePrompt(label)) * 0.5f;

    TooiePauseStyle_DrawPrompt(gfx, TOOIE_SPRITE_C_DOWN, label, left,
                               frame->top + frame->height - PREVIEW_FRAME - FIRST_PERSON_PROMPT_HEIGHT);
}

static void DrawPreview(const PageView* view) {
    const TooieBox frame = { CONTENT_LEFT, CONTENT_TOP, PREVIEW_WIDTH, PREVIEW_HEIGHT };
    const TooiePortraitDraw draw = {
        .look = GetWearingLook(&view->wearing),
        .left = frame.left + PREVIEW_FRAME + 1,
        .top = frame.top + PREVIEW_FRAME + 1,
        .width = frame.width - (PREVIEW_FRAME + 1) * 2,
        .height = frame.height - (PREVIEW_FRAME + 1) * 2,
        .background = kPreviewColor,
        .tint = kOpenTint,
    };
    const TooieText name = {
        .text = GetWearingName(&view->wearing),
        .x = frame.left + frame.width * 0.5f,
        .top = draw.top + 3,
        .maxWidth = draw.width - 4,
        .align = TOOIE_TEXT_CENTER,
        .color = kWhite,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };

    TooiePortraits_DrawPreview(view->play, view->gfx, &draw);
    TooiePauseStyle_DrawGoldFrame(view->gfx, frame, PREVIEW_FRAME, 255);
    TooieText_Draw(view->gfx, &name);
    DrawFirstPersonPrompt(view->gfx, &frame);
}

static const char* GetCurrencyName(TooieUnlockCurrency currency, int32_t price) {
    const bool isOne = price == 1;

    switch (currency) {
        case TOOIE_UNLOCK_CURRENCY_GLOWBO:
            return isOne ? "Glowbo" : "Glowbos";
        case TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN:
            return isOne ? "Mumbo Token" : "Mumbo Tokens";
        case TOOIE_UNLOCK_CURRENCY_SKULLTULA:
            return isOne ? "Skulltula token" : "Skulltula tokens";
        default:
            return isOne ? "token of any kind" : "tokens of any kind";
    }
}

// What A does on the cursor's entry, or why it does nothing; NULL when it is what Banjo already plays.
static const char* DescribeChoice(const PageView* view, const Entry* entry, char* out) {
    const TooieUnlockCurrency currency = TooieUnlocks_GetFormCurrency(entry->form);
    const int32_t price = TooieUnlocks_GetFormPrice(entry->form);

    switch (GetAccess(entry->form)) {
        case FORM_ACCESS_OPEN:
            if (entry->kind == ENTRY_DRAGON) {
                return sWantsDragon ? "Dragon off" : "Dragon on";
            }
            return IsCurrent(entry, &view->wearing) ? NULL : "Play";
        case FORM_ACCESS_FOR_SALE:
            snprintf(out, LABEL_SIZE, "Buy: %d %s", price, GetCurrencyName(currency, price));
            return out;
        case FORM_ACCESS_LOCKED:
        case FORM_ACCESS_NEEDS_BK_ROM:
            return NULL;
        default:
            assert(!"unknown form access");
            return NULL;
    }
}

static const char* DescribeMissing(TooieUnlockForm form, char* out) {
    const char* storyItem = TooieUnlockCatalog_GetForm(form)->storyItem;

    if (TooieUnlocks_GetFormRule(form) != TOOIE_UNLOCK_RULE_STORY || storyItem == NULL) {
        return "Not found yet";
    }
    snprintf(out, LABEL_SIZE, "Comes with the %s", storyItem);
    return out;
}

static const char* DescribeLock(const Entry* entry, char* out) {
    switch (GetAccess(entry->form)) {
        case FORM_ACCESS_LOCKED:
            return DescribeMissing(entry->form, out);
        case FORM_ACCESS_NEEDS_BK_ROM:
            return "Needs your Banjo-Kazooie ROM";
        default:
            return NULL;
    }
}

static void DrawPrompts(const PageView* view, const Entry* entry) {
    char choiceBuffer[LABEL_SIZE];
    char lockBuffer[LABEL_SIZE];
    const char* choice = DescribeChoice(view, entry, choiceBuffer);
    const char* lock = DescribeLock(entry, lockBuffer);
    const float lockWidth = (lock != NULL) ? TooieText_Measure(lock, 0.0f) + PROMPT_SPACING : 0.0f;
    const float choiceWidth = (choice != NULL) ? TooiePauseStyle_MeasurePrompt(choice) + PROMPT_SPACING : 0.0f;
    const float infoWidth = TooiePauseStyle_MeasurePrompt("Info");
    float left = PANEL_LEFT + (PANEL_WIDTH - lockWidth - choiceWidth - infoWidth) * 0.5f;

    if (lock != NULL) {
        const TooieText text = {
            lock, left, PROMPT_TOP + 2, 0.0f, TOOIE_TEXT_LEFT, kLockedTextColor, 0.0f, TOOIE_TEXT_FILL_NONE, true
        };

        TooieText_Draw(view->gfx, &text);
        left += lockWidth;
    }
    if (choice != NULL) {
        left += TooiePauseStyle_DrawPrompt(view->gfx, TOOIE_SPRITE_A_BUTTON, choice, left, PROMPT_TOP) + PROMPT_SPACING;
    }
    TooiePauseStyle_DrawPrompt(view->gfx, TOOIE_SPRITE_C_UP, "Info", left, PROMPT_TOP);
}

static void DrawFooter(const PageView* view) {
    const Entry* entry = GetCursorEntry();
    const TooieText name = {
        .text = GetEntryName(entry),
        .x = PANEL_LEFT + PANEL_WIDTH * 0.5f,
        .top = FOOTER_TOP,
        .maxWidth = PANEL_WIDTH - 8,
        .align = TOOIE_TEXT_CENTER,
        .color = kWhite,
        .scale = FOOTER_NAME_SCALE,
        .fill = TOOIE_TEXT_FILL_GOLD,
        .hasShadow = true,
    };

    TooieText_Draw(view->gfx, &name);
    DrawPrompts(view, entry);
}

static void DrawTokensLeft(Gfx** gfx, TooieUnlockCurrency currency, int32_t left, int32_t top) {
    char count[LABEL_SIZE];
    const TooieText text = {
        .text = count,
        .x = left,
        .top = top,
        .align = TOOIE_TEXT_LEFT,
        .color = kWhite,
        .hasShadow = true,
    };

    snprintf(count, LABEL_SIZE, "x%d", TooieUnlocks_GetCurrencyLeft(currency));
    TooieText_Draw(gfx, &text);
}

static void DrawWallet(Gfx** gfx, TooieUnlockCurrency currency, int32_t top) {
    DrawCurrencyIcon(gfx, currency, WALLET_LEFT, top, CURRENCY_ICON_SIZE);
    DrawTokensLeft(gfx, currency, WALLET_LEFT + CURRENCY_ICON_SIZE + 2, top + 2);
}

static void DrawMergedWallet(Gfx** gfx) {
    static const TooieUnlockCurrency kMerged[] = { TOOIE_UNLOCK_CURRENCY_SKULLTULA, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN,
                                                   TOOIE_UNLOCK_CURRENCY_GLOWBO };

    for (int32_t index = 0; index < (int32_t)ARRAY_COUNT(kMerged); index++) {
        DrawCurrencyIcon(gfx, kMerged[index], WALLET_LEFT + index * (MERGED_ICON_SIZE + 1), WALLET_TOP,
                         MERGED_ICON_SIZE);
    }
    DrawTokensLeft(gfx, TOOIE_UNLOCK_CURRENCY_MERGED, WALLET_LEFT + 4, WALLET_TOP + MERGED_ICON_SIZE + 3);
}

static void DrawWallets(Gfx** gfx) {
    static const TooieUnlockCurrency kSingle[] = { TOOIE_UNLOCK_CURRENCY_GLOWBO, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN,
                                                   TOOIE_UNLOCK_CURRENCY_SKULLTULA };
    int32_t top = WALLET_TOP;

    for (size_t index = 0; index < ARRAY_COUNT(kSingle); index++) {
        if (TooieUnlocks_IsCurrencyUsed(kSingle[index])) {
            DrawWallet(gfx, kSingle[index], top);
            top += CURRENCY_ICON_SIZE + 2;
        }
    }
    if (TooieUnlocks_IsCurrencyUsed(TOOIE_UNLOCK_CURRENCY_MERGED)) {
        DrawMergedWallet(gfx);
    }
}

static void DrawInfo(Gfx** gfx) {
    const TooiePauseInfoView info = {
        .form = GetCursorEntry()->form,
        .title = GetEntryName(GetCursorEntry()),
        .box = { PANEL_LEFT, PANEL_TOP, PANEL_WIDTH, PANEL_HEIGHT },
        .frame = sDrawnFrames,
    };

    TooiePauseInfo_Draw(gfx, &info);
}

// The toggle starts as the menu left Kazooie; buying her dragon form does not turn it on by itself.
static void SyncDragonWish(void) {
    sWantsDragon = ReadWearing().isDragon;
    sHeldFrames = 0;
    sIsInfoOpen = false;
}

// The page draws whole under the description too: the portraits keep their framebuffers in the same order.
static void DrawPage(PlayState* play) {
    if (play == NULL || !IsBanjoPageShown(play)) {
        sWasShown = false;
        return;
    }
    if (!sWasShown) {
        SyncDragonWish();
        sWasShown = true;
    }
    sDrawnFrames++;
    OPEN_DISPS(play->state.gfxCtx);

    Gfx* gfx = OVERLAY_DISP;
    const PageView view = { play, &gfx, ReadWearing() };

    TooiePortraits_BeginFrame(play);
    TooiePauseStyle_DrawTextbox(&gfx, (TooieBox){ PANEL_LEFT, PANEL_TOP, PANEL_WIDTH, PANEL_HEIGHT });
    DrawPreview(&view);
    DrawGrid(&view);
    DrawFooter(&view);
    DrawWallets(&gfx);
    if (sIsInfoOpen) {
        DrawInfo(&gfx);
    }
    TooiePortraits_EndFrame(play);
    OVERLAY_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
}

void TooiePauseForms_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnKaleidoInput, UpdatePage);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawPage);
}
