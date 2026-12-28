#include "tooie_hud.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_action_hud.h"
#include "tooie_health.h"
#include "tooie_item_buttons.h"
#include "tooie_move_icons.h"

int16_t OTRGetRectDimensionFromLeftEdge(float value);
int16_t OTRGetRectDimensionFromRightEdge(float value);

#define TMEM_BYTES 4096
#define RGBA32_BYTES 4
#define MAX_HUD_DRAWS 256
#define MAX_CACHED_IMAGES 128
#define QUARTER_TURN_DEGREES 90.0f
// RGBA32 rows load cleanly into TMEM only in multiples of 4 texels (16 bytes, one line in each bank).
#define TMEM_RGBA32_ROW_ALIGN 4
// Banjo-Tooie's 304x228 framebuffer is 4:3 like OoT's 320x240: one scale fits both axes.
#define HUD_TO_SCREEN ((float)SCREEN_WIDTH / BT_HUD_SCREEN_WIDTH)
// The egg and feather counters hang from the right edge; at Banjo-Tooie's size they crowd OoT's item buttons.
#define RIGHT_COUNTER_SCALE 0.7f
// The game dims a button it disables to this alpha.
#define REFUSED_ITEM_ALPHA 70
// The meter hangs from the top; the counters start below this row.
#define METER_ROW_BOTTOM 34.0f

// width counts the transparent padding columns on the right; visibleWidth is the image the draw asked for.
typedef struct HudImage {
    uint32_t width;
    uint32_t visibleWidth;
    uint32_t height;
    const uint8_t* rgba;
} HudImage;

typedef struct ScreenBox {
    float left;
    float top;
    float width;
    float height;
} ScreenBox;

// A draw's texel rectangle cut out of its image and turned. Never freed: the renderer caches textures by address,
// so a reused allocation would draw the old texels.
typedef struct CachedImage {
    BtHudImageKind imageKind;
    int32_t assetId;
    uint32_t index;
    int32_t texelRect[4];
    uint32_t quarterTurns;
    HudImage image;
} CachedImage;

// Link's HUD alphas, stashed while Banjo's HUD is drawn instead.
typedef struct LinkHudAlphas {
    s16 isMinimapOff;
    u16 a;
    u16 b;
    u16 cLeft;
    u16 cDown;
    u16 cRight;
    u16 health;
    u16 dpadUp;
    u16 dpadDown;
    u16 dpadLeft;
    u16 dpadRight;
    u16 magic;
    u16 minimap;
    s16 start;
} LinkHudAlphas;

static const SOHModApi* sApi;
static LinkHudAlphas sLinkAlphas;
static bool sIsLinkHudHidden;
static uint32_t sDrawCount;
static int32_t sLastHealth = -1;
static bool sIsHiddenForProbe;
static BtHudDraw sDraws[MAX_HUD_DRAWS];
static uint32_t sHudDrawCount;
static CachedImage sCachedImages[MAX_CACHED_IMAGES];
static uint32_t sCachedImageCount;

static bool IsBanjoHudShown(PlayState* play) {
    return play != NULL && sApi->IsFormActive(TOOIE_FORM_KEY) && play->pauseCtx.state == 0 &&
           play->pauseCtx.debugState == 0;
}

static LinkHudAlphas ReadLinkHudAlphas(const InterfaceContext* interfaceCtx) {
    LinkHudAlphas alphas;

    alphas.isMinimapOff = R_MINIMAP_DISABLED;
    alphas.a = interfaceCtx->aAlpha;
    alphas.b = interfaceCtx->bAlpha;
    alphas.cLeft = interfaceCtx->cLeftAlpha;
    alphas.cDown = interfaceCtx->cDownAlpha;
    alphas.cRight = interfaceCtx->cRightAlpha;
    alphas.health = interfaceCtx->healthAlpha;
    alphas.dpadUp = interfaceCtx->dpadUpAlpha;
    alphas.dpadDown = interfaceCtx->dpadDownAlpha;
    alphas.dpadLeft = interfaceCtx->dpadLeftAlpha;
    alphas.dpadRight = interfaceCtx->dpadRightAlpha;
    alphas.magic = interfaceCtx->magicAlpha;
    alphas.minimap = interfaceCtx->minimapAlpha;
    alphas.start = interfaceCtx->startAlpha;
    return alphas;
}

static void WriteLinkHudAlphas(InterfaceContext* interfaceCtx, const LinkHudAlphas* alphas) {
    R_MINIMAP_DISABLED = alphas->isMinimapOff;
    interfaceCtx->aAlpha = alphas->a;
    interfaceCtx->bAlpha = alphas->b;
    interfaceCtx->cLeftAlpha = alphas->cLeft;
    interfaceCtx->cDownAlpha = alphas->cDown;
    interfaceCtx->cRightAlpha = alphas->cRight;
    interfaceCtx->healthAlpha = alphas->health;
    interfaceCtx->dpadUpAlpha = alphas->dpadUp;
    interfaceCtx->dpadDownAlpha = alphas->dpadDown;
    interfaceCtx->dpadLeftAlpha = alphas->dpadLeft;
    interfaceCtx->dpadRightAlpha = alphas->dpadRight;
    interfaceCtx->magicAlpha = alphas->magic;
    interfaceCtx->minimapAlpha = alphas->minimap;
    interfaceCtx->startAlpha = alphas->start;
}

static u16 ShowItemButton(u16 alpha, TooieItemButton button) {
    const bool isUsable = TooieMoveIcons_IsMoveShown(button) ||
                          (!TooieMoveIcons_IsButtonEmptied(button) && !TooieItemButtons_IsRefused(button));

    return isUsable ? alpha : MIN(alpha, REFUSED_ITEM_ALPHA);
}

static LinkHudAlphas KeepItemButtons(const LinkHudAlphas* link) {
    LinkHudAlphas shown = { .isMinimapOff = true };

    shown.cLeft = ShowItemButton(link->cLeft, TOOIE_ITEM_BUTTON_C_LEFT);
    shown.cDown = ShowItemButton(link->cDown, TOOIE_ITEM_BUTTON_C_DOWN);
    shown.cRight = ShowItemButton(link->cRight, TOOIE_ITEM_BUTTON_C_RIGHT);
    shown.dpadUp = ShowItemButton(link->dpadUp, TOOIE_ITEM_BUTTON_D_UP);
    shown.dpadDown = ShowItemButton(link->dpadDown, TOOIE_ITEM_BUTTON_D_DOWN);
    shown.dpadLeft = ShowItemButton(link->dpadLeft, TOOIE_ITEM_BUTTON_D_LEFT);
    shown.dpadRight = ShowItemButton(link->dpadRight, TOOIE_ITEM_BUTTON_D_RIGHT);
    return shown;
}

// Link's HUD only turns invisible for the draw: between frames the game's fades keep their own alphas. The minimap
// is switched off outright, since its compass arrows and markers draw at full alpha past a threshold. The item buttons
// stay, the items Banjo cannot use dimmed.
static void HideLinkHudForDraw(void) {
    if (sIsLinkHudHidden || !IsBanjoHudShown(gPlayState)) {
        return;
    }
    sLinkAlphas = ReadLinkHudAlphas(&gPlayState->interfaceCtx);

    const LinkHudAlphas shown = KeepItemButtons(&sLinkAlphas);

    WriteLinkHudAlphas(&gPlayState->interfaceCtx, &shown);
    sIsLinkHudHidden = true;
}

static void RestoreLinkHud(PlayState* play) {
    if (!sIsLinkHudHidden || play == NULL) {
        return;
    }
    WriteLinkHudAlphas(&play->interfaceCtx, &sLinkAlphas);
    sIsLinkHudHidden = false;
}

// OoT's hearts (or Banjo's own health) become honeycombs: one with any health left is full, as Tooie has no halves and
// a player with health left always has a lit one. Any change, even a quarter heart, brings the meter out.
static BtHudInput ReadHudInput(PlayState* play) {
    BtHudInput input = { 0 };
    int32_t units;

    TooieHealth_ReadMeter(&input.health, &input.maxHealth, &units);

    const bool hasHealthChanged = sLastHealth >= 0 && units != sLastHealth;

    sLastHealth = units;
    input.deltaSeconds = Tooie_GetDeltaSeconds();
    input.isBusy = play->msgCtx.msgMode != MSGMODE_NONE || Play_InCsMode(play);
    input.hasHealthChanged = hasHealthChanged;
    return input;
}

static void StepBanjoHud(void) {
    PlayState* play = gPlayState;

    RestoreLinkHud(play);
    if (!IsBanjoHudShown(play)) {
        sHudDrawCount = 0;
        return;
    }

    const BtHudInput input = ReadHudInput(play);

    bt_hud_step(&input);
    sHudDrawCount = bt_hud_get_draws(sDraws, MAX_HUD_DRAWS);
}

static bool ReadImage(const BtHudDraw* draw, HudImage* outImage) {
    BtTexture texture;
    bool isRead = false;

    switch (draw->imageKind) {
        case BT_HUD_IMAGE_SPRITE:
            isRead = bt_get_sprite(draw->assetId, draw->index, &texture);
            break;
        case BT_HUD_IMAGE_GLYPH:
            isRead = bt_get_font_glyph((BtFont)draw->assetId, (char)draw->index, &texture);
            break;
        case BT_HUD_IMAGE_MODEL_TEXTURE:
            isRead = bt_get_model_texture(draw->assetId, draw->index, &texture);
            break;
        default:
            return false;
    }
    if (!isRead) {
        return false;
    }
    outImage->width = texture.width;
    outImage->visibleWidth = texture.width;
    outImage->height = texture.height;
    outImage->rgba = texture.rgba;
    return true;
}

static uint32_t GetQuarterTurns(const BtHudDraw* draw) {
    return (uint32_t)lroundf(draw->rotation / QUARTER_TURN_DEGREES) & 3;
}

static bool IsWholeImage(const BtHudDraw* draw, const HudImage* image) {
    return GetQuarterTurns(draw) == 0 && image->width % TMEM_RGBA32_ROW_ALIGN == 0 && draw->texelRect[0] == 0.0f &&
           draw->texelRect[1] == 0.0f && draw->texelRect[2] == (float)image->width &&
           draw->texelRect[3] == (float)image->height;
}

static const uint8_t* SampleTexel(const HudImage* image, float u, float v) {
    const int32_t x = CLAMP((int32_t)floorf(u), 0, (int32_t)image->width - 1);
    const int32_t y = CLAMP((int32_t)floorf(v), 0, (int32_t)image->height - 1);

    return &image->rgba[((size_t)y * image->width + x) * RGBA32_BYTES];
}

// Clockwise quarter turns: destination (x, y) reads the cut-out at the turned position.
static void ReadTurnedPosition(uint32_t quarterTurns, uint32_t cutWidth, uint32_t cutHeight, uint32_t x, uint32_t y,
                               uint32_t* outX, uint32_t* outY) {
    switch (quarterTurns) {
        case 1:
            *outX = y;
            *outY = cutHeight - 1 - x;
            break;
        case 2:
            *outX = cutWidth - 1 - x;
            *outY = cutHeight - 1 - y;
            break;
        case 3:
            *outX = cutWidth - 1 - y;
            *outY = x;
            break;
        default:
            *outX = x;
            *outY = y;
            break;
    }
}

static bool CutImage(const BtHudDraw* draw, const HudImage* source, uint32_t quarterTurns, HudImage* outImage) {
    const float spanU = draw->texelRect[2] - draw->texelRect[0];
    const float spanV = draw->texelRect[3] - draw->texelRect[1];
    const uint32_t cutWidth = MAX((uint32_t)lroundf(fabsf(spanU)), 1);
    const uint32_t cutHeight = MAX((uint32_t)lroundf(fabsf(spanV)), 1);
    const bool isSideways = quarterTurns & 1;
    const uint32_t width = isSideways ? cutHeight : cutWidth;
    const uint32_t height = isSideways ? cutWidth : cutHeight;
    const uint32_t paddedWidth = (width + TMEM_RGBA32_ROW_ALIGN - 1) / TMEM_RGBA32_ROW_ALIGN * TMEM_RGBA32_ROW_ALIGN;
    uint8_t* rgba = calloc((size_t)paddedWidth * height, RGBA32_BYTES);

    if (rgba == NULL) {
        return false;
    }
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            uint32_t cutX;
            uint32_t cutY;

            ReadTurnedPosition(quarterTurns, cutWidth, cutHeight, x, y, &cutX, &cutY);

            const float u = draw->texelRect[0] + (cutX + 0.5f) * spanU / cutWidth;
            const float v = draw->texelRect[1] + (cutY + 0.5f) * spanV / cutHeight;

            memcpy(&rgba[((size_t)y * paddedWidth + x) * RGBA32_BYTES], SampleTexel(source, u, v), RGBA32_BYTES);
        }
    }
    outImage->width = paddedWidth;
    outImage->visibleWidth = width;
    outImage->height = height;
    outImage->rgba = rgba;
    return true;
}

static bool IsSameCut(const CachedImage* cached, const BtHudDraw* draw, uint32_t quarterTurns) {
    if (cached->imageKind != draw->imageKind || cached->assetId != draw->assetId || cached->index != draw->index ||
        cached->quarterTurns != quarterTurns) {
        return false;
    }
    for (uint32_t edge = 0; edge < 4; edge++) {
        if (cached->texelRect[edge] != (int32_t)lroundf(draw->texelRect[edge] * 4.0f)) {
            return false;
        }
    }
    return true;
}

static bool FindCutImage(const BtHudDraw* draw, const HudImage* source, HudImage* outImage) {
    const uint32_t quarterTurns = GetQuarterTurns(draw);

    for (uint32_t index = 0; index < sCachedImageCount; index++) {
        if (IsSameCut(&sCachedImages[index], draw, quarterTurns)) {
            *outImage = sCachedImages[index].image;
            return true;
        }
    }
    if (sCachedImageCount == MAX_CACHED_IMAGES) {
        return false;
    }

    CachedImage* cached = &sCachedImages[sCachedImageCount];

    if (!CutImage(draw, source, quarterTurns, &cached->image)) {
        return false;
    }
    cached->imageKind = draw->imageKind;
    cached->assetId = draw->assetId;
    cached->index = draw->index;
    cached->quarterTurns = quarterTurns;
    for (uint32_t edge = 0; edge < 4; edge++) {
        cached->texelRect[edge] = (int32_t)lroundf(draw->texelRect[edge] * 4.0f);
    }
    sCachedImageCount++;
    *outImage = cached->image;
    return true;
}

static bool PrepareImage(const BtHudDraw* draw, HudImage* outImage) {
    HudImage source;

    if (!ReadImage(draw, &source)) {
        return false;
    }
    if (IsWholeImage(draw, &source)) {
        *outImage = source;
        return true;
    }
    return FindCutImage(draw, &source, outImage);
}

// RGBA32 textures go to TMEM in strips that each fit its 4 KiB.
static void DrawImage(Gfx** gfx, const HudImage* image, float left, float top, float width, float height) {
    const uint32_t rowBytes = image->width * RGBA32_BYTES;
    const uint32_t stripRows = MAX(TMEM_BYTES / rowBytes, 1);
    const float scaleX = width / image->visibleWidth;
    const float paddedWidth = image->width * scaleX;
    const float scaleY = height / image->height;
    const int32_t stepS = (int32_t)((1 << 10) / scaleX);
    const int32_t stepT = (int32_t)((1 << 10) / scaleY);

    for (uint32_t row = 0; row < image->height; row += stripRows) {
        const uint32_t rows = MIN(stripRows, image->height - row);
        const float stripTop = top + row * scaleY;

        gDPLoadTextureBlock((*gfx)++, (void*)(image->rgba + row * rowBytes), G_IM_FMT_RGBA, G_IM_SIZ_32b, image->width,
                            rows, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK,
                            G_TX_NOLOD, G_TX_NOLOD);
        gSPWideTextureRectangle((*gfx)++, (s32)(left * 4.0f), (s32)(stripTop * 4.0f),
                                (s32)((left + paddedWidth) * 4.0f), (s32)((stripTop + rows * scaleY) * 4.0f),
                                G_TX_RENDERTILE, 0, 0, stepS, stepT);
    }
}

// Counters keep their 4:3 place against the edge they belong to; centred ones stay centred.
static float GetAnchorShift(BtHudAnchor anchor) {
    switch (anchor) {
        case BT_HUD_ANCHOR_LEFT:
            return OTRGetRectDimensionFromLeftEdge(0.0f);
        case BT_HUD_ANCHOR_RIGHT:
            return OTRGetRectDimensionFromRightEdge((float)SCREEN_WIDTH) - (float)SCREEN_WIDTH;
        default:
            return 0.0f;
    }
}

// Shrinks toward the bottom-right corner, so the counters keep their margins in proportion.
static float GetAnchorScale(BtHudAnchor anchor) {
    return (anchor == BT_HUD_ANCHOR_RIGHT) ? RIGHT_COUNTER_SCALE : 1.0f;
}

static ScreenBox FindScreenBox(const BtHudDraw* draw) {
    const bool isSideways = GetQuarterTurns(draw) & 1;
    const float scale = GetAnchorScale(draw->anchor);
    const float width = (isSideways ? draw->size[1] : draw->size[0]) * scale * HUD_TO_SCREEN;
    const float height = (isSideways ? draw->size[0] : draw->size[1]) * scale * HUD_TO_SCREEN;
    const float hudX = BT_HUD_SCREEN_WIDTH - (BT_HUD_SCREEN_WIDTH - draw->center[0]) * scale;
    const float hudY = BT_HUD_SCREEN_HEIGHT - (BT_HUD_SCREEN_HEIGHT - draw->center[1]) * scale;
    const float centerX = hudX * HUD_TO_SCREEN + GetAnchorShift(draw->anchor);
    const float centerY = hudY * HUD_TO_SCREEN;

    return (ScreenBox){ centerX - width * 0.5f, centerY - height * 0.5f, width, height };
}

float TooieHud_FindMeterBottom(float left, float right) {
    float bottom = 0.0f;

    for (uint32_t index = 0; index < sHudDrawCount; index++) {
        const ScreenBox box = FindScreenBox(&sDraws[index]);

        if (sDraws[index].color[3] != 0 && box.top < METER_ROW_BOTTOM && box.left < right &&
            box.left + box.width > left) {
            bottom = fmaxf(bottom, box.top + box.height);
        }
    }
    return bottom;
}

static void DrawHudDraw(Gfx** gfx, const BtHudDraw* draw) {
    HudImage image;

    if (draw->color[3] == 0 || !PrepareImage(draw, &image)) {
        return;
    }

    const ScreenBox box = FindScreenBox(draw);

    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, draw->color[0], draw->color[1], draw->color[2], draw->color[3]);
    DrawImage(gfx, &image, box.left, box.top, box.width, box.height);
}

static void DrawBanjoHud(PlayState* play) {
    RestoreLinkHud(play);
    if (!IsBanjoHudShown(play) || sIsHiddenForProbe) {
        return;
    }
    TooieActionHud_Draw(play);
    if (sHudDrawCount == 0) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_39Overlay(play->state.gfxCtx);

    Gfx* gfx = OVERLAY_DISP;

    for (uint32_t index = 0; index < sHudDrawCount; index++) {
        DrawHudDraw(&gfx, &sDraws[index]);
    }
    OVERLAY_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
    sDrawCount++;
}

uint32_t TooieHud_CountDraws(void) {
    return sDrawCount;
}

void TooieHud_SetHiddenForProbe(bool isHidden) {
    sIsHiddenForProbe = isHidden;
}

uint32_t TooieHud_ReadDraws(BtHudDraw* outDraws, uint32_t capacity) {
    const uint32_t count = MIN(sHudDrawCount, capacity);

    memcpy(outDraws, sDraws, count * sizeof(BtHudDraw));
    return count;
}

void TooieHud_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayDrawEnd, HideLinkHudForDraw);
    SOH_REGISTER_HOOK(api, OnInterfaceUpdate, StepBanjoHud);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawBanjoHud);
}

bool TooieHud_DrawScreenImage(Gfx** gfx, const TooieScreenImage* image) {
    BtHudDraw draw = { 0 };
    HudImage source;

    draw.imageKind = image->imageKind;
    draw.assetId = image->assetId;
    draw.index = image->index;
    if (!ReadImage(&draw, &source)) {
        return false;
    }
    draw.texelRect[2] = (float)source.visibleWidth;
    draw.texelRect[3] = (float)source.height;
    draw.center[0] = (image->left + image->width * 0.5f) / HUD_TO_SCREEN;
    draw.center[1] = (image->top + image->height * 0.5f) / HUD_TO_SCREEN;
    draw.size[0] = image->width / HUD_TO_SCREEN;
    draw.size[1] = image->height / HUD_TO_SCREEN;
    memcpy(draw.color, image->color, sizeof(draw.color));
    draw.anchor = BT_HUD_ANCHOR_CENTER;
    DrawHudDraw(gfx, &draw);
    return true;
}
