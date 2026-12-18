#include "rayman_hud.h"

#include <stdarg.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/OTRGlobals.h"
#include "soh/Enhancements/cosmetics/cosmeticsTypes.h"

#include "rayman_body.h"
#include "rayman_fist_tier.h"
#include "rayman_hud_label.h"
#include "rayman_items.h"
#include "rayman_powerups.h"

#define ICON_PATH_SIZE 96
#define DISABLED_ALPHA 70
#define B_BUTTON_INDEX 0
#define NO_BUTTON_INDEX -1
#define DPAD_SIZE 32
#define DPAD_CVAR(name) "gCosmetics.HUD.Dpad." name
#define DPAD_ITEMS_CVAR "gEnhancements.DpadEquips"

// The engine draws an item icon at a button's slot with the HUD cosmetics; functions.h does not declare it.
void Interface_DrawItemIconTexture(PlayState* play, void* texture, s16 button);
void Interface_LoadActionLabel(InterfaceContext* interfaceCtx, u16 action, s16 loadOffset);
extern HOST_DATA s16 Top_HUD_Margin;
extern HOST_DATA s16 Left_HUD_Margin;
extern HOST_DATA s16 Right_HUD_Margin;

static const ALIGN_ASSET(2) char sDpadTex[] = "__OTR__textures/parameter_static/gDPad";
static const ALIGN_ASSET(2) char sEmptyLabelTex[] = "__OTR__textures/virtual/gEmptyTexture";

// The engine's button index (B, C-Left, C-Down, C-Right, D-Up, D-Down, D-Left, D-Right) of each power-up button.
static const int8_t kButtonIndices[RAYMAN_BUTTON_COUNT] = {
    [RAYMAN_BUTTON_C_DOWN] = 2, [RAYMAN_BUTTON_C_LEFT] = 1, [RAYMAN_BUTTON_C_RIGHT] = 3,
    [RAYMAN_BUTTON_C_UP] = NO_BUTTON_INDEX, [RAYMAN_BUTTON_D_DOWN] = 5, [RAYMAN_BUTTON_L] = NO_BUTTON_INDEX,
    [RAYMAN_BUTTON_D_UP] = 4, [RAYMAN_BUTTON_D_LEFT] = 6, [RAYMAN_BUTTON_D_RIGHT] = 7,
};

static const SOHModApi* sApi;
static char sPowerupIconPaths[RAYMAN_POWERUP_COUNT][ICON_PATH_SIZE];
static const char* sShownLabel;

// The game offers Put Away for Navi too while she is out (after an item, a talk); A would send her back, which is
// nothing Rayman does, so only an item in Link's hand makes it an interaction.
static bool IsItemInLinksHand(void) {
    const Player* player = (gPlayState != NULL) ? GET_PLAYER(gPlayState) : NULL;

    return player != NULL && player->heldItemAction >= PLAYER_IA_SWORD_MASTER;
}

bool RaymanHud_IsInteraction(uint16_t doAction) {
    switch (doAction) {
        case DO_ACTION_CHECK:
        case DO_ACTION_ENTER:
        case DO_ACTION_OPEN:
        case DO_ACTION_DECIDE:
        case DO_ACTION_THROW:
        case DO_ACTION_CLIMB:
        case DO_ACTION_DROP:
        case DO_ACTION_SPEAK:
        case DO_ACTION_NEXT:
        case DO_ACTION_GRAB:
            return true;
        case DO_ACTION_PUTAWAY:
            return IsItemInLinksHand();
        default:
            return false;
    }
}

static bool IsRaymanOut(void) {
    return sApi->IsFormActive(RAYMAN_FORM_KEY);
}

static bool IsPauseClosed(const PlayState* play) {
    return play != NULL && play->pauseCtx.state == 0;
}

static bool IsRaymanLabelShown(PlayState* play) {
    return IsRaymanOut() && !sApi->IsFormSuspended() && !RaymanItems_IsLinkUsingItem() && IsPauseClosed(play) &&
           !RaymanHud_IsInteraction(play->interfaceCtx.unk_1F0) && Message_GetState(&play->msgCtx) == TEXT_STATE_NONE;
}

static const char* GetRaymanLabelTexture(void) {
    const RaymanActionLabel label = RaymanBody_GetActionLabel();

    return (label == RAYMAN_ACTION_NOTHING) ? sEmptyLabelTex : RaymanHudLabel_GetTexture(label);
}

// The A label flips like OoT's: segment 0 turns away (state 1), then segment 1 turns in (state 2).
static void StartActionLabelFlip(InterfaceContext* interfaceCtx) {
    interfaceCtx->unk_1EC = 1;
    interfaceCtx->unk_1F4 = 0.0f;
}

static void ReleaseActionLabel(InterfaceContext* interfaceCtx) {
    if (sShownLabel == NULL) {
        return;
    }
    sShownLabel = NULL;
    Interface_LoadActionLabel(interfaceCtx, interfaceCtx->unk_1F0, 1);
    StartActionLabelFlip(interfaceCtx);
}

// A flip the game starts for its own non-interaction action would turn Rayman's label into itself.
static void CancelGameLabelFlip(InterfaceContext* interfaceCtx) {
    interfaceCtx->unk_1EC = 0;
    interfaceCtx->unk_1F4 = 0.0f;
    interfaceCtx->unk_1EE = interfaceCtx->unk_1F0;
}

// Runs after every update and before the HUD draws, so the game's own label loads never reach the screen.
static void ShowRaymanActionLabel(void) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }

    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    const char* texture = IsRaymanLabelShown(play) ? GetRaymanLabelTexture() : NULL;

    if (texture == NULL) {
        ReleaseActionLabel(interfaceCtx);
        return;
    }
    if (texture != sShownLabel) {
        sShownLabel = texture;
        StartActionLabelFlip(interfaceCtx);
    } else if (interfaceCtx->unk_1EE != interfaceCtx->unk_1F0) {
        CancelGameLabelFlip(interfaceCtx);
    }
    interfaceCtx->doActionSegment[1] = (char*)texture;
    if (interfaceCtx->unk_1EC == 0) {
        interfaceCtx->doActionSegment[0] = (char*)texture;
    }
}

// The fist takes B in Link's sword's place; C and D-pad items wait for Link while the pause menu is closed.
static void ShowRaymanButtonIcons(PlayState* play, uint8_t button, uint16_t item, const char** iconPath) {
    if (!IsRaymanOut()) {
        return;
    }
    if (button == B_BUTTON_INDEX) {
        *iconPath = (const char*)RaymanFistTier_GetIcon(RaymanFistTier_Get());
        return;
    }
    if (IsPauseClosed(play) && !RaymanItems_IsGameIconShown(button)) {
        *iconPath = NULL;
    }
}

static void HideLinkAmmo(bool* should, va_list args) {
    va_list copy;

    va_copy(copy, args);

    const int16_t item = *va_arg(copy, int16_t*);

    va_end(copy);
    if (IsRaymanOut() && IsPauseClosed(gPlayState) && !RaymanItems_IsAmmoShown(item)) {
        *should = false;
    }
}

static int8_t GetButtonIndex(RaymanPowerupId id) {
    const RaymanPowerupButton button = RaymanPowerups_GetButtonChoice(id);
    const bool isShown = button != RAYMAN_BUTTON_NONE && RaymanPowerups_Get(id)->kind == RAYMAN_POWERUP_ACTIVE &&
                         RaymanPowerups_Get(id)->icon.resource != NULL && RaymanPowerups_IsOwned(id);

    return isShown ? kButtonIndices[button] : NO_BUTTON_INDEX;
}

static bool IsDpadIndex(int8_t index) {
    return index >= 4;
}

static const char* GetPowerupIconPath(RaymanPowerupId id) {
    char* path = sPowerupIconPaths[id];

    if (path[0] == '\0') {
        snprintf(path, ICON_PATH_SIZE, "__OTR__%s", RaymanPowerups_Get(id)->icon.resource);
    }
    return path;
}

// SoH's D-pad cross at its cosmetic place; with "D-pad items" on the game draws it itself.
static void DrawDpadCross(PlayState* play, uint8_t alpha) {
    const int32_t posType = CVarGetInteger(DPAD_CVAR("PosType"), ORIGINAL_LOCATION);
    const bool usesMargins = CVarGetInteger(DPAD_CVAR("UseMargins"), 0) != 0;
    const int16_t posX = CVarGetInteger(DPAD_CVAR("PosX"), 0);
    int16_t x = OTRGetRectDimensionFromRightEdge(DPAD_X + (usesMargins ? Right_HUD_Margin : 0));
    int16_t y = DPAD_Y - (usesMargins ? Top_HUD_Margin : 0);

    if (posType == HIDDEN) {
        return;
    }
    if (posType != ORIGINAL_LOCATION) {
        y = CVarGetInteger(DPAD_CVAR("PosY"), 0) - (usesMargins ? Top_HUD_Margin : 0);
    }
    if (posType == ANCHOR_LEFT) {
        x = OTRGetDimensionFromLeftEdge(posX + (usesMargins ? Left_HUD_Margin : 0));
    } else if (posType == ANCHOR_RIGHT) {
        x = OTRGetDimensionFromRightEdge(posX + (usesMargins ? Right_HUD_Margin : 0));
    } else if (posType == ANCHOR_NONE) {
        x = posX;
    }

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    gDPLoadTextureBlock(OVERLAY_DISP++, sDpadTex, G_IM_FMT_IA, G_IM_SIZ_16b, DPAD_SIZE, DPAD_SIZE, 0,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle(OVERLAY_DISP++, x << 2, y << 2, (x + DPAD_SIZE) << 2, (y + DPAD_SIZE) << 2,
                            G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawPowerupIcon(PlayState* play, RaymanPowerupId id, int8_t index, uint8_t hudAlpha) {
    const uint8_t alpha = RaymanPowerups_CanActivate(id) ? hudAlpha : MIN(hudAlpha, DISABLED_ALPHA);

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    CLOSE_DISPS(play->state.gfxCtx);
    Interface_DrawItemIconTexture(play, (void*)GetPowerupIconPath(id), index);
}

// Each owned active power-up on its button, as SoH draws D-pad items; grayed while its button would do nothing.
static void DrawPowerupButtons(PlayState* play) {
    if (!IsRaymanOut() || !IsPauseClosed(play)) {
        return;
    }

    const uint8_t hudAlpha = MAX(play->interfaceCtx.aAlpha, play->interfaceCtx.bAlpha);

    if (hudAlpha == 0) {
        return;
    }

    const bool isDpadDrawn = CVarGetInteger(DPAD_ITEMS_CVAR, 0) != 0;
    int8_t indices[RAYMAN_POWERUP_COUNT];
    bool hasDpadIcon = false;

    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        indices[id] = GetButtonIndex(id);
        hasDpadIcon |= IsDpadIndex(indices[id]);
    }
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    if (hasDpadIcon && !isDpadDrawn) {
        DrawDpadCross(play, hudAlpha);
    }
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (indices[id] != NO_BUTTON_INDEX) {
            DrawPowerupIcon(play, id, indices[id], hudAlpha);
        }
    }
}

void RaymanHud_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnInterfaceResolveButtonIcon, ShowRaymanButtonIcons);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawPowerupButtons);
    if (SOH_MOD_API_HAS(api, RegisterVB)) {
        api->RegisterVB(VB_DRAW_AMMO_COUNT, HideLinkAmmo);
    }
    SOH_REGISTER_HOOK(api, OnPlayDrawBegin, ShowRaymanActionLabel);
}
