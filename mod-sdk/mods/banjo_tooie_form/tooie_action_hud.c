#include "tooie_action_hud.h"

#include <stdio.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "bk_font.h"
#include "tooie_action_icons.h"
#include "tooie_action_words.h"
#include "tooie_body.h"
#include "tooie_hud.h"
#include "tooie_icon_paint.h"
#include "tooie_taxi.h"
#include "tooie_text.h"

int16_t OTRGetRectDimensionFromLeftEdge(float value);
int16_t OTRGetRectDimensionFromRightEdge(float value);

#define ACTION_HUD_CVAR "gMods.BanjoTooieForm.ButtonActions"
#define COSMETIC_PREFIX "gCosmetics.HUD."
#define CVAR_NAME_SIZE 64
#define DISC_TEXELS 32
// An item button's icon fills this share of its disc.
#define ICON_SHARE 0.95f
#define LETTER_HEIGHT 7.0f
// Beneath the honeycomb meter, which slides in over them, the buttons step down this many pixels a frame.
#define DROP_STEP 3.0f
#define DROP_GAP 5.0f
#define LABEL_WIDTH 48
#define LABEL_HEIGHT 16
#define LABEL_SCALE 0.62f
#define WORD_SCALE 0.5f
// A word may stand out of its disc a little, but not into the next button's.
#define WORD_MAX_WIDTH 22.0f
#define WORD_MAX_HEIGHT 10.0f
// An egg's word stands on its disc's lower edge, clear of the egg.
#define CAPTION_MAX_HEIGHT 7.5f
// SoH's button positions (soh/Enhancements/cosmetics/cosmeticsTypes.h).
#define ANCHOR_ORIGINAL 0
#define ANCHOR_LEFT 1
#define ANCHOR_RIGHT 2
#define ANCHOR_HIDDEN 4

static const ALIGN_ASSET(2) char sDiscTex[] = "__OTR__textures/parameter_static/gButtonBackgroundTex";

// Z and R have no button of OoT's: they hang under B and move with it.
typedef struct ButtonPlace {
    const char* cosmetic;
    float left;
    float top;
    float size;
    Color_RGB8 color;
    char letter;
} ButtonPlace;

// The values ACTION_HUD_CVAR keeps: 0 and 1 are the checkbox's it once was.
typedef enum ActionHudStyle {
    ACTION_HUD_OFF,
    ACTION_HUD_WORDS,
    ACTION_HUD_PICTURES,
    ACTION_HUD_STYLE_COUNT,
} ActionHudStyle;

typedef struct ScreenSpot {
    float left;
    float top;
    bool isShown;
} ScreenSpot;

static const ButtonPlace kPlaces[TOOIE_ACTION_BUTTON_COUNT] = {
    [TOOIE_ACTION_BUTTON_A] = { "AButton", 198.0f, 20.0f, 22.0f, { 90, 90, 255 }, 'A' },
    [TOOIE_ACTION_BUTTON_B] = { "BButton", 173.0f, 20.0f, 22.0f, { 0, 150, 0 }, 'B' },
    [TOOIE_ACTION_BUTTON_Z] = { "BButton", 175.5f, 45.0f, 17.0f, { 130, 130, 130 }, 'Z' },
    [TOOIE_ACTION_BUTTON_R] = { "BButton", 200.5f, 45.0f, 17.0f, { 130, 130, 130 }, 'R' },
    [TOOIE_ACTION_BUTTON_C_UP] = { "CUpButton", 255.0f, 16.0f, 14.0f, { 255, 160, 0 }, '\0' },
};

static const char* const kStyleLabels[ACTION_HUD_STYLE_COUNT] = { "Off", "Words", "Pictures" };

static float sDrop;

static ActionHudStyle ReadStyle(void) {
    const int32_t style = CVarGetInteger(ACTION_HUD_CVAR, ACTION_HUD_WORDS);

    return (style >= 0 && style < ACTION_HUD_STYLE_COUNT) ? (ActionHudStyle)style : ACTION_HUD_WORDS;
}

static int32_t ReadCosmetic(const ButtonPlace* place, const char* setting) {
    char name[CVAR_NAME_SIZE];

    snprintf(name, sizeof(name), COSMETIC_PREFIX "%s.%s", place->cosmetic, setting);
    return CVarGetInteger(name, 0);
}

static Color_RGB8 FindColor(const ButtonPlace* place) {
    char name[CVAR_NAME_SIZE];

    if (place->color.r == place->color.g && place->color.g == place->color.b) {
        return place->color;
    }
    if (!ReadCosmetic(place, "Changed")) {
        return place->color;
    }
    snprintf(name, sizeof(name), COSMETIC_PREFIX "%s.Value", place->cosmetic);
    return CVarGetColor24(name, place->color);
}

static ScreenSpot FindSpot(TooieActionButton button) {
    const ButtonPlace* place = &kPlaces[button];
    const ButtonPlace* leader =
        (button == TOOIE_ACTION_BUTTON_Z || button == TOOIE_ACTION_BUTTON_R) ? &kPlaces[TOOIE_ACTION_BUTTON_B] : place;
    const float asideX = place->left - leader->left;
    const float asideY = place->top - leader->top;
    const bool hasMargins = ReadCosmetic(place, "UseMargins") != 0;
    const float marginTop = hasMargins ? -CVarGetInteger(COSMETIC_PREFIX "Margin.T", 0) : 0.0f;
    const float marginRight = hasMargins ? CVarGetInteger(COSMETIC_PREFIX "Margin.R", 0) : 0.0f;
    const float marginLeft = hasMargins ? CVarGetInteger(COSMETIC_PREFIX "Margin.L", 0) : 0.0f;
    const float customX = ReadCosmetic(place, "PosX") + asideX;
    ScreenSpot spot = { 0.0f, ReadCosmetic(place, "PosY") + asideY + marginTop, true };

    switch (ReadCosmetic(place, "PosType")) {
        case ANCHOR_ORIGINAL:
            spot.left = OTRGetRectDimensionFromRightEdge(place->left + marginRight);
            spot.top = place->top + marginTop;
            break;
        case ANCHOR_LEFT:
            spot.left = OTRGetRectDimensionFromLeftEdge(customX + marginLeft);
            break;
        case ANCHOR_RIGHT:
            spot.left = OTRGetRectDimensionFromRightEdge(customX + marginRight);
            break;
        case ANCHOR_HIDDEN:
            spot.isShown = false;
            break;
        default:
            spot.left = customX;
            break;
    }
    return spot;
}

static void DrawSquare(Gfx** gfx, float left, float top, float size) {
    const int32_t step = (int32_t)((1 << 10) * DISC_TEXELS / size);

    gSPWideTextureRectangle((*gfx)++, (s32)(left * 4.0f), (s32)(top * 4.0f), (s32)((left + size) * 4.0f),
                            (s32)((top + size) * 4.0f), G_TX_RENDERTILE, 0, 0, step, step);
}

static void DrawDisc(Gfx** gfx, const ScreenSpot* spot, const ButtonPlace* place, u16 alpha) {
    const Color_RGB8 color = FindColor(place);

    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, color.r, color.g, color.b, alpha);
    gDPLoadTextureBlock((*gfx)++, sDiscTex, G_IM_FMT_IA, G_IM_SIZ_8b, DISC_TEXELS, DISC_TEXELS, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    DrawSquare(gfx, spot->left, spot->top, place->size);
}

static void DrawIcon(Gfx** gfx, const ScreenSpot* spot, const ButtonPlace* place, const void* icon, u16 alpha) {
    const float size = place->size * ICON_SHARE;
    const float inset = (place->size - size) * 0.5f;

    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, 255, 255, 255, alpha);
    gDPLoadTextureBlock((*gfx)++, icon, G_IM_FMT_RGBA, G_IM_SIZ_32b, TOOIE_ICON_TEXELS, TOOIE_ICON_TEXELS, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    DrawSquare(gfx, spot->left + inset, spot->top + inset, size);
}

static void DrawLetter(Gfx** gfx, const ScreenSpot* spot, const ButtonPlace* place, u16 alpha) {
    BtTexture glyph;

    if (place->letter == '\0' || !bt_get_font_glyph(BT_FONT_TEXT, place->letter, &glyph)) {
        return;
    }

    const TooieScreenImage letter = { .imageKind = BT_HUD_IMAGE_GLYPH,
                                      .assetId = BT_FONT_TEXT,
                                      .index = place->letter,
                                      .left = spot->left - 1.0f,
                                      .top = spot->top - 2.0f,
                                      .width = LETTER_HEIGHT * glyph.width / glyph.height,
                                      .height = LETTER_HEIGHT,
                                      .color = { 255, 255, 255, (uint8_t)alpha } };

    TooieHud_DrawScreenImage(gfx, &letter);
}

// B also does what Link's A offers him: the game's own word for it.
static bool IsInteraction(u16 action) {
    switch (action) {
        case DO_ACTION_CHECK:
        case DO_ACTION_ENTER:
        case DO_ACTION_OPEN:
        case DO_ACTION_SPEAK:
        case DO_ACTION_GRAB:
        case DO_ACTION_DROP:
        case DO_ACTION_THROW:
            return true;
        default:
            return false;
    }
}

// The label turns over as OoT's does: segment 0 leaves (states 0 and 1), then segment 1 comes in.
static const void* FindInteractionLabel(const InterfaceContext* interfaceCtx) {
    if (!IsInteraction(interfaceCtx->unk_1F0) || TooieTaxi_IsPackInUse()) {
        return NULL;
    }
    return interfaceCtx->doActionSegment[(interfaceCtx->unk_1EC == 1 || interfaceCtx->unk_1EC == 2) ? 1 : 0];
}

static void DrawLabel(Gfx** gfx, const ScreenSpot* spot, const ButtonPlace* place, const void* label, u16 alpha) {
    const float width = LABEL_WIDTH * LABEL_SCALE;
    const float height = LABEL_HEIGHT * LABEL_SCALE;
    const float left = spot->left + (place->size - width) * 0.5f;
    const float top = spot->top + (place->size - height) * 0.5f;
    const int32_t step = (int32_t)((1 << 10) / LABEL_SCALE);

    gDPPipeSync((*gfx)++);
    gDPSetCombineLERP((*gfx)++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, PRIMITIVE,
                      ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0);
    gDPSetPrimColor((*gfx)++, 0, 0, 255, 255, 255, alpha);
    gDPSetEnvColor((*gfx)++, 0, 0, 0, 0);
    gDPLoadTextureBlock_4b((*gfx)++, label, G_IM_FMT_IA, LABEL_WIDTH, LABEL_HEIGHT, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                           G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, (s32)(left * 4.0f), (s32)(top * 4.0f), (s32)((left + width) * 4.0f),
                            (s32)((top + height) * 4.0f), G_TX_RENDERTILE, 0, 0, step, step);
}

// Banjo-Kazooie's bold letters, or Banjo-Tooie's own font without that ROM.
static void DrawWord(Gfx** gfx, const BkFontWord* word) {
    if (BkFont_DrawWord(gfx, word)) {
        return;
    }

    const TooieText text = {
        .text = word->text,
        .x = word->centreX,
        .top = word->centreY - TooieText_GetLineHeight(WORD_SCALE) * 0.5f,
        .maxWidth = word->maxWidth,
        .align = TOOIE_TEXT_CENTER,
        .color = { 255, 255, 255, word->alpha },
        .scale = WORD_SCALE,
        .hasShadow = true,
    };

    TooieText_Draw(gfx, &text);
}

static bool IsEgg(TooieAction action) {
    return action == TOOIE_ACTION_EGG_CHANGE || action == TOOIE_ACTION_EGG_FIRE;
}

// R keeps the picture: it tells which egg is selected.
static bool IsPictured(TooieAction action) {
    return ReadStyle() == ACTION_HUD_PICTURES || action == TOOIE_ACTION_EGG_CHANGE;
}

static void DrawAction(Gfx** gfx, const ScreenSpot* spot, const ButtonPlace* place, TooieAction action, u16 alpha) {
    BkFontWord word = {
        .text = TooieActionWords_Find(action),
        .centreX = spot->left + place->size * 0.5f,
        .centreY = spot->top + place->size * 0.5f,
        .maxWidth = WORD_MAX_WIDTH,
        .maxHeight = WORD_MAX_HEIGHT,
        .alpha = (uint8_t)alpha,
    };

    if (!IsPictured(action)) {
        DrawWord(gfx, &word);
        return;
    }

    const void* icon = TooieActionIcons_Find(action);

    if (icon != NULL) {
        DrawIcon(gfx, spot, place, icon, alpha);
    }
    if (IsEgg(action)) {
        word.centreY = spot->top + place->size;
        word.maxHeight = CAPTION_MAX_HEIGHT;
        DrawWord(gfx, &word);
    }
}

static void DrawButton(PlayState* play, Gfx** gfx, TooieActionButton button) {
    const ButtonPlace* place = &kPlaces[button];
    const void* label = (button == TOOIE_ACTION_BUTTON_B) ? FindInteractionLabel(&play->interfaceCtx) : NULL;
    const TooieAction action = (label == NULL) ? TooieActions_Find(button) : TOOIE_ACTION_NONE;
    ScreenSpot spot = FindSpot(button);
    // Every one fades with A: the game dims B where Link may not draw his sword, but Banjo attacks anywhere.
    const u16 alpha = play->interfaceCtx.aAlpha;

    if ((label == NULL && action == TOOIE_ACTION_NONE) || !spot.isShown || alpha == 0) {
        return;
    }
    spot.top += (button == TOOIE_ACTION_BUTTON_C_UP) ? 0.0f : sDrop;
    DrawDisc(gfx, &spot, place, alpha);
    if (label != NULL) {
        DrawLabel(gfx, &spot, place, label, alpha);
    } else {
        DrawAction(gfx, &spot, place, action, alpha);
    }
    DrawLetter(gfx, &spot, place, alpha);
}

// C-up stays with its C buttons, right of the longest meter.
static void FollowMeter(void) {
    const ScreenSpot b = FindSpot(TOOIE_ACTION_BUTTON_B);
    const ScreenSpot a = FindSpot(TOOIE_ACTION_BUTTON_A);
    const float bottom = TooieHud_FindMeterBottom(b.left, a.left + kPlaces[TOOIE_ACTION_BUTTON_A].size);
    const float wanted = (bottom > b.top) ? bottom + DROP_GAP - b.top : 0.0f;

    sDrop += CLAMP(wanted - sDrop, -DROP_STEP, DROP_STEP);
}

void TooieActionHud_Draw(PlayState* play) {
    if (ReadStyle() == ACTION_HUD_OFF || TooieBody_IsPartnerControlled() || play->msgCtx.msgMode != MSGMODE_NONE ||
        Play_InCsMode(play)) {
        return;
    }
    TooieActions_Update();
    FollowMeter();
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);

    Gfx* gfx = OVERLAY_DISP;

    for (int32_t button = 0; button < TOOIE_ACTION_BUTTON_COUNT; button++) {
        DrawButton(play, &gfx, button);
    }
    OVERLAY_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawStyleMenu(void) {
    int32_t style = ReadStyle();

    ModUI_Text("Banjo's button actions");
    if (ModUI_Combo("##BanjoButtonActions", &style, kStyleLabels, ACTION_HUD_STYLE_COUNT)) {
        CVarSetInteger(ACTION_HUD_CVAR, style);
        CVarSave();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip("A, B, Z, R and C-Up show the move each does right now, as a word or as a picture; R always "
                         "shows the selected egg. A move you do not have yet shows nothing.");
    }
}

void TooieActionHud_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "Banjo's button actions";
    widget.onChange = DrawStyleMenu;
    api->RegisterMenuWidget(&widget);
}
