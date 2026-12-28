#include "tooie_pause_style.h"

#include "tooie_hud.h"
#include "tooie_text.h"

#define FRAME_SPRITE 0xC27
#define FRAME_TILE_SIZE 32
#define FRAME_TEXEL_STEP 2.0f
#define OUTLINE 1
#define TEXTBOX_FRAME 2
#define PROMPT_BUTTON_SIZE 12.0f
#define PROMPT_GAP 2.0f
#define PROMPT_TEXT_DROP 2.0f

static const Color_RGBA8 kTextboxColor = { 0, 0, 0, 255 };
static const Color_RGBA8 kOutlineColor = { 0, 0, 0, 255 };
static const Color_RGBA8 kPromptColor = { 255, 255, 255, 255 };

void TooiePauseStyle_DrawFill(Gfx** gfx, TooieBox box, Color_RGBA8 color) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode((*gfx)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor((*gfx)++, 0, 0, color.r, color.g, color.b, color.a);
    gDPFillRectangle((*gfx)++, box.left, box.top, box.left + box.width, box.top + box.height);
}

static void DrawOutline(Gfx** gfx, TooieBox box, int32_t thickness, Color_RGBA8 color) {
    TooiePauseStyle_DrawFill(gfx, (TooieBox){ box.left, box.top, box.width, thickness }, color);
    TooiePauseStyle_DrawFill(gfx, (TooieBox){ box.left, box.top + box.height - thickness, box.width, thickness },
                             color);
    TooiePauseStyle_DrawFill(gfx, (TooieBox){ box.left, box.top, thickness, box.height }, color);
    TooiePauseStyle_DrawFill(gfx, (TooieBox){ box.left + box.width - thickness, box.top, thickness, box.height },
                             color);
}

// The fill sprite repeats over the strip at twice its texel size, so its bumps read as a cast gold rim.
static void DrawGoldStrip(Gfx** gfx, const BtTexture* gold, TooieBox strip, uint8_t alpha) {
    const int32_t step = (int32_t)((1 << 10) / FRAME_TEXEL_STEP);

    gDPPipeSync((*gfx)++);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor((*gfx)++, 0, 0, 255, 255, 255, alpha);
    gDPLoadTextureBlock((*gfx)++, (void*)gold->rgba, G_IM_FMT_RGBA, G_IM_SIZ_32b, gold->width, gold->height, 0,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, strip.left * 4, strip.top * 4, (strip.left + strip.width) * 4,
                            (strip.top + strip.height) * 4, G_TX_RENDERTILE, strip.left << 4, strip.top << 4, step,
                            step);
}

void TooiePauseStyle_DrawGoldFrame(Gfx** gfx, TooieBox box, int32_t thickness, uint8_t alpha) {
    BtTexture gold;
    const Color_RGBA8 outline = { kOutlineColor.r, kOutlineColor.g, kOutlineColor.b, alpha };
    const TooieBox inner = { box.left + OUTLINE, box.top + OUTLINE, box.width - OUTLINE * 2, box.height - OUTLINE * 2 };

    DrawOutline(gfx, box, OUTLINE, outline);
    if (!bt_get_sprite(FRAME_SPRITE, 0, &gold) || gold.width != FRAME_TILE_SIZE || gold.height != FRAME_TILE_SIZE) {
        return;
    }
    Gfx_SetupDL_39Ptr(gfx);
    DrawGoldStrip(gfx, &gold, (TooieBox){ inner.left, inner.top, inner.width, thickness }, alpha);
    DrawGoldStrip(gfx, &gold, (TooieBox){ inner.left, inner.top + inner.height - thickness, inner.width, thickness },
                  alpha);
    DrawGoldStrip(gfx, &gold, (TooieBox){ inner.left, inner.top, thickness, inner.height }, alpha);
    DrawGoldStrip(gfx, &gold, (TooieBox){ inner.left + inner.width - thickness, inner.top, thickness, inner.height },
                  alpha);
    DrawOutline(gfx,
                (TooieBox){ inner.left + thickness, inner.top + thickness, inner.width - thickness * 2,
                            inner.height - thickness * 2 },
                OUTLINE, outline);
}

void TooiePauseStyle_DrawTextbox(Gfx** gfx, TooieBox box) {
    TooiePauseStyle_DrawFill(gfx, box, kTextboxColor);
    TooiePauseStyle_DrawGoldFrame(gfx, box, TEXTBOX_FRAME, 255);
}

bool TooiePauseStyle_DrawSprite(Gfx** gfx, int32_t spriteId, uint32_t frame, float left, float top, float size,
                                Color_RGBA8 color) {
    const TooieScreenImage image = {
        BT_HUD_IMAGE_SPRITE, spriteId, frame, left, top, size, size, { color.r, color.g, color.b, color.a },
    };

    Gfx_SetupDL_39Ptr(gfx);
    return TooieHud_DrawScreenImage(gfx, &image);
}

uint32_t TooiePauseStyle_CountFrames(int32_t spriteId) {
    return bt_get_sprite_frame_count(spriteId);
}

float TooiePauseStyle_MeasurePrompt(const char* label) {
    return PROMPT_BUTTON_SIZE + PROMPT_GAP + TooieText_Measure(label, 0.0f);
}

float TooiePauseStyle_DrawPrompt(Gfx** gfx, int32_t buttonSprite, const char* label, float left, float top) {
    const TooieText text = {
        .text = label,
        .x = left + PROMPT_BUTTON_SIZE + PROMPT_GAP,
        .top = top + PROMPT_TEXT_DROP,
        .align = TOOIE_TEXT_LEFT,
        .color = kPromptColor,
        .hasShadow = true,
    };

    TooiePauseStyle_DrawSprite(gfx, buttonSprite, 0, left, top, PROMPT_BUTTON_SIZE, kPromptColor);
    TooieText_Draw(gfx, &text);
    return TooiePauseStyle_MeasurePrompt(label);
}
