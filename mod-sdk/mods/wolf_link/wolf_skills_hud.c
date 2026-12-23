// The wolf's skill icons on their buttons, drawn the way rayman_hud.c draws Rayman's power-ups.
#include "wolf_skills.h"

#ifndef S2H_MOD
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/cosmetics/cosmeticsTypes.h"
#endif

#define DISABLED_ALPHA 70
#define NO_BUTTON_INDEX (-1)
#define DPAD_SIZE 32
#define DPAD_CVAR(name) "gCosmetics.HUD.Dpad." name
#define MAX_BINDINGS (WOLF_SKILL_COUNT + 1)

// The engine draws an item icon at a button's slot with the HUD cosmetics; functions.h does not declare it.
void Interface_DrawItemIconTexture(PlayState* play, void* texture, s16 button);
#ifdef S2H_MOD
void Interface_Dpad_DrawItemIconTexture(PlayState* play, void* texture, s16 button);
#else
extern HOST_DATA s16 Top_HUD_Margin;
extern HOST_DATA s16 Left_HUD_Margin;
extern HOST_DATA s16 Right_HUD_Margin;
#endif

static const ALIGN_ASSET(2) char sDpadTex[] = "__OTR__textures/parameter_static/gDPad";

static bool IsDpadSlot(s8 slot) {
    return slot >= WOLF_FIRST_DPAD_SLOT;
}

#ifdef S2H_MOD
// Where z_parameter.c draws its D-pad cross with D-pad items on.
#define MM_DPAD_X 271
#define MM_DPAD_Y 55

static void GetDpadCrossPosition(int16_t* x, int16_t* y) {
    *x = MM_DPAD_X;
    *y = MM_DPAD_Y;
}
#else
// SoH's D-pad cross at its cosmetic place.
static void GetDpadCrossPosition(int16_t* x, int16_t* y) {
    const int32_t posType = CVarGetInteger(DPAD_CVAR("PosType"), ORIGINAL_LOCATION);
    const bool usesMargins = CVarGetInteger(DPAD_CVAR("UseMargins"), 0) != 0;
    const int16_t posX = CVarGetInteger(DPAD_CVAR("PosX"), 0);

    *x = OTRGetRectDimensionFromRightEdge(DPAD_X + (usesMargins ? Right_HUD_Margin : 0));
    *y = DPAD_Y - (usesMargins ? Top_HUD_Margin : 0);
    if (posType != ORIGINAL_LOCATION) {
        *y = CVarGetInteger(DPAD_CVAR("PosY"), 0) - (usesMargins ? Top_HUD_Margin : 0);
    }
    if (posType == ANCHOR_LEFT) {
        *x = OTRGetDimensionFromLeftEdge(posX + (usesMargins ? Left_HUD_Margin : 0));
    } else if (posType == ANCHOR_RIGHT) {
        *x = OTRGetDimensionFromRightEdge(posX + (usesMargins ? Right_HUD_Margin : 0));
    } else if (posType == ANCHOR_NONE) {
        *x = posX;
    }
}
#endif

static bool IsDpadCrossHidden(void) {
#ifdef S2H_MOD
    return false;
#else
    return CVarGetInteger(DPAD_CVAR("PosType"), ORIGINAL_LOCATION) == HIDDEN;
#endif
}

// With "D-pad items" on the game draws the cross itself.
static void DrawDpadCross(PlayState* play, uint8_t alpha) {
    int16_t x;
    int16_t y;

    if (IsDpadCrossHidden()) {
        return;
    }
    GetDpadCrossPosition(&x, &y);
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    gDPLoadTextureBlock(OVERLAY_DISP++, sDpadTex, G_IM_FMT_IA, G_IM_SIZ_16b, DPAD_SIZE, DPAD_SIZE, 0,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle(OVERLAY_DISP++, x << 2, y << 2, (x + DPAD_SIZE) << 2, (y + DPAD_SIZE) << 2, G_TX_RENDERTILE,
                            0, 0, 1 << 10, 1 << 10);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawIconOnSlot(PlayState* play, void* texture, s8 slot) {
#ifdef S2H_MOD
    if (IsDpadSlot(slot)) {
        Interface_Dpad_DrawItemIconTexture(play, texture, slot - WOLF_FIRST_DPAD_SLOT);
        return;
    }
#endif
    Interface_DrawItemIconTexture(play, texture, slot);
}

static void DrawBindingIcon(PlayState* play, const WolfButtonBinding* binding, uint8_t hudAlpha) {
    const uint8_t alpha = binding->isUsable ? hudAlpha : MIN(hudAlpha, DISABLED_ALPHA);

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    CLOSE_DISPS(play->state.gfxCtx);
    DrawIconOnSlot(play, (void*)binding->icon, binding->slot);
}

// Grayed while its button would do nothing now; C-Up and L have no slot to draw on.
static void DrawSkillButtons(PlayState* play) {
    if (!gIsWolf || play->pauseCtx.state != 0) {
        return;
    }

    const uint8_t hudAlpha = MAX(play->interfaceCtx.aAlpha, play->interfaceCtx.bAlpha);

    if (hudAlpha == 0) {
        return;
    }

    WolfButtonBinding bindings[MAX_BINDINGS];
    const s32 count = GetWolfButtonBindings(play, bindings, MAX_BINDINGS);
    bool hasDpadIcon = false;

    for (s32 i = 0; i < count; i++) {
        hasDpadIcon |= IsDpadSlot(bindings[i].slot);
    }
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);
    if (hasDpadIcon && CVarGetInteger(WOLF_DPAD_ITEMS_CVAR, 0) == 0) {
        DrawDpadCross(play, hudAlpha);
    }
    for (s32 i = 0; i < count; i++) {
        if (bindings[i].slot != NO_BUTTON_INDEX) {
            DrawBindingIcon(play, &bindings[i], hudAlpha);
        }
    }
}

void InitWolfSkillsHud(void) {
    SOH_REGISTER_HOOK(gApi, OnInterfaceDrawEnd, DrawSkillButtons);
}
