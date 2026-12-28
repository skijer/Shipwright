#include "tooie_move_icons.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_body.h"
#include "tooie_controls.h"
#include "tooie_icon_paint.h"
#include "tooie_input.h"
#include "tooie_moves.h"
#include "tooie_portraits.h"

void Interface_DrawItemIconTexture(PlayState* play, void* texture, s16 button);

#define GOLD_FEATHER_SPRITE 0xB4B
#define KAZOOIE_MODEL 0x61C
#define DRAGON_KAZOOIE_MODEL 0x83A
#define KAZOOIE_RUN 0xA6
#define KAZOOIE_GLIDE 0x13D
#define KAZOOIE_TORPEDO 0x132
#define BILL_DRILL 0x61
#define SHOCK_SPRING_PAD_MODEL 0x635
#define BANJO_KAZOOIE_MODEL 0x62A
// Banjo's backpack models draw at a tenth of the player's scale (ckpack's func_8080011C_babackpack).
#define PACK_SCALE 0.1f
#define SIDE_YAW 90.0f
#define FRONT_YAW 28.0f
#define LEGS_YAW 60.0f
// Looks down on what lies flat: a pad, spread wings.
#define HIGH_PITCH 45.0f
// A button with no item still has its background: the game only skips the icon, so the move draws its own.
#define FIRST_EMPTY_ITEM 0xF0
#define DPAD_EQUIPS_CVAR "gEnhancements.DpadEquips"

typedef enum IconLook {
    ICON_LOOK_NONE,
    ICON_LOOK_KAZOOIE_LEGS,
    ICON_LOOK_DRAGON_KAZOOIE_LEGS,
    ICON_LOOK_TAXI_PACK,
    ICON_LOOK_SHACK_PACK,
    ICON_LOOK_SNOOZE_PACK,
    ICON_LOOK_TURBO_TRAINERS,
    ICON_LOOK_WADING_BOOTS,
    ICON_LOOK_SPRINGY_STEP_SHOES,
    ICON_LOOK_CLAW_CLAMBER_BOOTS,
    ICON_LOOK_BILL_DRILL,
    ICON_LOOK_GLIDE,
    ICON_LOOK_TALON_TORPEDO,
    ICON_LOOK_SHOCK_SPRING_PAD,
    ICON_LOOK_COUNT,
} IconLook;

#define BANJO_IN_PACK(animation) \
    { { .modelId = BANJO_KAZOOIE_MODEL, .animationId = animation, .isBackpackHidden = true }, 1.0f }
#define PACK(model, animation) \
    { { .modelId = model, .animationId = animation }, PACK_SCALE }
#define FOOTWEAR(model, low) \
    { { { { .modelId = model }, 1.0f } }, 1, low, 1.0f, SIDE_YAW }

// Kazooie's legs mid-stride for Talon Trot; a pack move shows Banjo with the pack it swaps in, in its idle; the
// footwear boxes' own models from the side, where their badge is (Springy Step Shoes without their loose springs).
static const TooieModelIcon kModelIcons[ICON_LOOK_COUNT] = {
    [ICON_LOOK_KAZOOIE_LEGS] = { { { { KAZOOIE_MODEL, KAZOOIE_RUN, 0.0f }, 1.0f } }, 1, 0.0f, 1.0f, LEGS_YAW },
    [ICON_LOOK_DRAGON_KAZOOIE_LEGS] = { { { { DRAGON_KAZOOIE_MODEL, KAZOOIE_RUN, 0.0f }, 1.0f } },
                                        1,
                                        0.0f,
                                        1.0f,
                                        LEGS_YAW },
    [ICON_LOOK_TAXI_PACK] = { { BANJO_IN_PACK(0x124), PACK(0x625, 0x124) }, 2, 0.0f, 1.0f, FRONT_YAW },
    [ICON_LOOK_SHACK_PACK] = { { BANJO_IN_PACK(0x293), PACK(0x61B, 0x293) }, 2, 0.0f, 1.0f, FRONT_YAW },
    [ICON_LOOK_SNOOZE_PACK] = { { BANJO_IN_PACK(0x278), PACK(0x831, 0x278) }, 2, 0.0f, 1.0f, FRONT_YAW },
    [ICON_LOOK_TURBO_TRAINERS] = FOOTWEAR(0x617, 0.0f),
    [ICON_LOOK_WADING_BOOTS] = FOOTWEAR(0x616, 0.0f),
    [ICON_LOOK_SPRINGY_STEP_SHOES] = FOOTWEAR(0x7AA, 0.45f),
    [ICON_LOOK_CLAW_CLAMBER_BOOTS] = FOOTWEAR(0x832, 0.0f),
    [ICON_LOOK_BILL_DRILL] = { { { { BANJO_KAZOOIE_MODEL, BILL_DRILL, 0.45f, true }, 1.0f } },
                               1,
                               0.0f,
                               1.0f,
                               LEGS_YAW },
    [ICON_LOOK_GLIDE] = { { { { KAZOOIE_MODEL, KAZOOIE_GLIDE, 0.0f }, 1.0f } }, 1, 0.0f, 1.0f, FRONT_YAW, HIGH_PITCH },
    [ICON_LOOK_TALON_TORPEDO] = { { { { KAZOOIE_MODEL, KAZOOIE_TORPEDO, 0.0f }, 1.0f } },
                                  1,
                                  0.0f,
                                  1.0f,
                                  LEGS_YAW,
                                  HIGH_PITCH },
    [ICON_LOOK_SHOCK_SPRING_PAD] = { { { { SHOCK_SPRING_PAD_MODEL }, 1.0f } }, 1, 0.0f, 1.0f, FRONT_YAW, HIGH_PITCH },
};

static const SOHModApi* sApi;
static const uint8_t sEmptyIcon[TOOIE_ICON_TEXELS * TOOIE_ICON_TEXELS * 4];
// This frame's texture on each button, NULL where its item shows; valid for sTexturesFrame only.
static const void* sTextures[TOOIE_ITEM_BUTTON_END];
static uint32_t sTexturesFrame;
static bool sIsLastIconSwapped;

static bool IsHudShown(PlayState* play) {
    return play != NULL && sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() &&
           !TooieBody_IsPartnerControlled() && play->pauseCtx.state == 0 && play->pauseCtx.debugState == 0;
}

static bool IsItemReplaced(void) {
    return IsHudShown(gPlayState) && TooieControls_IsCrouching(TooieInput_Read());
}

bool TooieMoveIcons_IsMoveShown(TooieItemButton button) {
    return IsItemReplaced() && TooieMoves_FindOnButton(button) != TOOIE_MOVE_NONE;
}

bool TooieMoveIcons_IsButtonEmptied(TooieItemButton button) {
    return IsItemReplaced() && TooieMoves_FindOnButton(button) == TOOIE_MOVE_NONE;
}

static IconLook FindModelLook(TooieMove move) {
    switch (move) {
        case TOOIE_MOVE_TALON_TROT:
            return bt_is_dragon_kazooie() ? ICON_LOOK_DRAGON_KAZOOIE_LEGS : ICON_LOOK_KAZOOIE_LEGS;
        case TOOIE_MOVE_TAXI_PACK:
            return ICON_LOOK_TAXI_PACK;
        case TOOIE_MOVE_SHACK_PACK:
            return ICON_LOOK_SHACK_PACK;
        case TOOIE_MOVE_SNOOZE_PACK:
            return ICON_LOOK_SNOOZE_PACK;
        case TOOIE_MOVE_TURBO_TRAINERS:
            return ICON_LOOK_TURBO_TRAINERS;
        case TOOIE_MOVE_WADING_BOOTS:
            return ICON_LOOK_WADING_BOOTS;
        case TOOIE_MOVE_SPRINGY_STEP_SHOES:
            return ICON_LOOK_SPRINGY_STEP_SHOES;
        case TOOIE_MOVE_CLAW_CLAMBER_BOOTS:
            return ICON_LOOK_CLAW_CLAMBER_BOOTS;
        case TOOIE_MOVE_BILL_DRILL:
            return ICON_LOOK_BILL_DRILL;
        case TOOIE_MOVE_GLIDE:
            return ICON_LOOK_GLIDE;
        case TOOIE_MOVE_TALON_TORPEDO:
            return ICON_LOOK_TALON_TORPEDO;
        case TOOIE_MOVE_SHOCK_SPRING_JUMP:
            return ICON_LOOK_SHOCK_SPRING_PAD;
        default:
            return ICON_LOOK_NONE;
    }
}

static int32_t FindEggSprite(BtEggType egg) {
    switch (egg) {
        case BT_EGG_FIRE:
            return 0xB83;
        case BT_EGG_ICE:
            return 0xB82;
        case BT_EGG_GRENADE:
            return 0xB84;
        case BT_EGG_CLOCKWORK_KAZOOIE:
            return 0xB85;
        case BT_EGG_PROXIMITY:
            return 0x9C4;
        case BT_EGG_GOLDEN:
            return 0x9C3;
        default:
            return 0xB81;
    }
}

static const uint8_t* FindModelIcon(IconLook look) {
    return (look != ICON_LOOK_NONE) ? TooieIconPaint_Find(look, &kModelIcons[look]) : NULL;
}

const uint8_t* TooieMoveIcons_FindRendered(TooieMove move) {
    return FindModelIcon(FindModelLook(move));
}

const void* TooieMoveIcons_FindSelectedEgg(void) {
    return TooieIconPaint_FindSprite(FindEggSprite(TooieBody_GetSelectedEgg()));
}

static const void* FindIconTexture(TooieMove move) {
    switch (move) {
        case TOOIE_MOVE_WONDERWING:
            return TooieIconPaint_FindSprite(GOLD_FEATHER_SPRITE);
        case TOOIE_MOVE_EGG_BACKWARD:
            return TooieMoveIcons_FindSelectedEgg();
        default:
            return FindModelIcon(FindModelLook(move));
    }
}

// Paints the model icons ahead of the first crouch, then picks this frame's icon for every button Banjo takes.
static void PrepareIcons(void) {
    PlayState* play = gPlayState;

    memset(sTextures, 0, sizeof(sTextures));
    if (play == NULL || !IsHudShown(play) || !bt_is_rom_loaded()) {
        return;
    }
    for (int32_t look = ICON_LOOK_NONE + 1; look < ICON_LOOK_COUNT; look++) {
        FindModelIcon(look);
    }
    sTexturesFrame = play->gameplayFrames;
    for (int32_t button = TOOIE_ITEM_BUTTON_C_LEFT; button < TOOIE_ITEM_BUTTON_END; button++) {
        if (TooieMoveIcons_IsMoveShown(button)) {
            sTextures[button] = FindIconTexture(TooieMoves_FindOnButton(button));
        } else if (TooieMoveIcons_IsButtonEmptied(button)) {
            sTextures[button] = sEmptyIcon;
        }
    }
}

static const void* FindButtonTexture(PlayState* play, uint8_t button) {
    if (play == NULL || play->gameplayFrames != sTexturesFrame || button >= TOOIE_ITEM_BUTTON_END) {
        return NULL;
    }
    return sTextures[button];
}

static void SwapButtonIcon(PlayState* play, uint8_t button, uint16_t item, const char** iconPath) {
    const void* texture = FindButtonTexture(play, button);

    sIsLastIconSwapped = texture != NULL;
    if (sIsLastIconSwapped) {
        *iconPath = (const char*)texture;
    }
}

// The game draws a button's ammo right after its icon.
static void HideSwappedAmmo(bool* should, va_list args) {
    if (sIsLastIconSwapped && gPlayState != NULL && gPlayState->pauseCtx.state == 0) {
        *should = false;
    }
}

static u16 ReadButtonAlpha(const InterfaceContext* interfaceCtx, TooieItemButton button) {
    switch (button) {
        case TOOIE_ITEM_BUTTON_C_LEFT:
            return interfaceCtx->cLeftAlpha;
        case TOOIE_ITEM_BUTTON_C_DOWN:
            return interfaceCtx->cDownAlpha;
        case TOOIE_ITEM_BUTTON_C_RIGHT:
            return interfaceCtx->cRightAlpha;
        case TOOIE_ITEM_BUTTON_D_UP:
            return interfaceCtx->dpadUpAlpha;
        case TOOIE_ITEM_BUTTON_D_DOWN:
            return interfaceCtx->dpadDownAlpha;
        case TOOIE_ITEM_BUTTON_D_LEFT:
            return interfaceCtx->dpadLeftAlpha;
        case TOOIE_ITEM_BUTTON_D_RIGHT:
            return interfaceCtx->dpadRightAlpha;
        default:
            return 0;
    }
}

static bool IsButtonDrawn(TooieItemButton button) {
    return button < TOOIE_ITEM_BUTTON_D_UP || CVarGetInteger(DPAD_EQUIPS_CVAR, 0) != 0;
}

static void DrawIconsOnEmptyButtons(PlayState* play) {
    sIsLastIconSwapped = false;
    if (play == NULL || gSaveContext.gameMode != GAMEMODE_NORMAL) {
        return;
    }
    for (int32_t button = TOOIE_ITEM_BUTTON_C_LEFT; button < TOOIE_ITEM_BUTTON_END; button++) {
        const void* texture = FindButtonTexture(play, button);

        if (texture == NULL || gSaveContext.equips.buttonItems[button] < FIRST_EMPTY_ITEM || !IsButtonDrawn(button)) {
            continue;
        }
        OPEN_DISPS(play->state.gfxCtx);
        Gfx_SetupDL_39Overlay(play->state.gfxCtx);
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, ReadButtonAlpha(&play->interfaceCtx, button));
        gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
        CLOSE_DISPS(play->state.gfxCtx);
        Interface_DrawItemIconTexture(play, (void*)texture, button);
    }
}

void TooieMoveIcons_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayDrawEnd, PrepareIcons);
    SOH_REGISTER_HOOK(api, OnInterfaceResolveButtonIcon, SwapButtonIcon);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawIconsOnEmptyButtons);
    api->RegisterVB(VB_DRAW_AMMO_COUNT, HideSwappedAmmo);
}
