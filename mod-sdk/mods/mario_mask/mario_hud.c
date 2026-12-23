#include "mario_hud.h"

#include <assert.h>

#include MARIO_FONT_HEADER
#include MARIO_HOST_ASSETS_HEADER
#include "mario_icons.h"

#define FIRST_GLYPH 0x21
#define GLYPH_COUNT (0x7F - FIRST_GLYPH)
#define GLYPH_SIZE 16
#define DPAD_SIZE 32
#define TEXEL_STEP (1 << 10)
#define SHADOW_ALPHA 200
#define LIST_MAX 4
#define LIST_LENGTH 8192

#include "mario_hud_glyphs.inc.h"

static Gfx sLists[LIST_MAX][LIST_LENGTH];
static int32_t sListCount;
static uint32_t sListFrame;

Gfx* MarioHud_Begin(PlayState* play) {
    if (sListFrame != play->state.frames) {
        sListFrame = play->state.frames;
        sListCount = 0;
    }
    if (sListCount == LIST_MAX) {
        return NULL;
    }

    Gfx* gfx = sLists[sListCount];

    MARIO_SETUP_OVERLAY(&gfx);
    return gfx;
}

void MarioHud_End(PlayState* play, Gfx* gfx) {
    assert(gfx < &sLists[sListCount][LIST_LENGTH]);
    gSPEndDisplayList(gfx++);
    OPEN_DISPS(play->state.gfxCtx);
    gSPDisplayList(OVERLAY_DISP++, sLists[sListCount]);
    CLOSE_DISPS(play->state.gfxCtx);
    sListCount++;
}

void MarioHud_Fill(Gfx** gfx, MarioBox box, Color_RGBA8 color) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode((*gfx)++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor((*gfx)++, 0, 0, color.r, color.g, color.b, color.a);
    gDPFillWideRectangle((*gfx)++, box.left, box.top, box.left + box.width, box.top + box.height);
}

void MarioHud_Frame(Gfx** gfx, MarioBox box, Color_RGBA8 color) {
    MarioHud_Fill(gfx, (MarioBox){ box.left, box.top, box.width, 1 }, color);
    MarioHud_Fill(gfx, (MarioBox){ box.left, box.top + box.height - 1, box.width, 1 }, color);
    MarioHud_Fill(gfx, (MarioBox){ box.left, box.top, 1, box.height }, color);
    MarioHud_Fill(gfx, (MarioBox){ box.left + box.width - 1, box.top, 1, box.height }, color);
}

static void SetupTexture(Gfx** gfx, Color_RGBA8 color) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetTextureFilter((*gfx)++, G_TF_BILERP);
    gDPSetTextureLUT((*gfx)++, G_TT_NONE);
    gDPSetPrimColor((*gfx)++, 0, 0, color.r, color.g, color.b, color.a);
}

// Loaded as a tile: the block load stops at 2048 texels, a third of the bigger pictures.
static void LoadPicture(Gfx** gfx, const void* texture, int32_t size) {
    gDPSetTileCustom((*gfx)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, size, size, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK,
                     G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetTextureImage((*gfx)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, size, texture);
    gDPLoadSync((*gfx)++);
    gDPLoadTile((*gfx)++, G_TX_LOADTILE, 0, 0, (size - 1) << 2, (size - 1) << 2);
}

void MarioHud_Picture(Gfx** gfx, const void* texture, int32_t size, MarioBox box, Color_RGBA8 color) {
    if (texture == NULL) {
        return;
    }
    SetupTexture(gfx, color);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    LoadPicture(gfx, texture, size);
    gSPWideTextureRectangle((*gfx)++, box.left * 4, box.top * 4, (box.left + box.width) * 4, (box.top + box.height) * 4,
                            G_TX_RENDERTILE, 0, 0, size * TEXEL_STEP / box.width, size * TEXEL_STEP / box.height);
}

// Some are paths of the mod's textures, which only the block load reads.
void MarioHud_Icon(Gfx** gfx, const void* texture, MarioBox box, Color_RGBA8 color) {
    if (texture == NULL) {
        return;
    }
    SetupTexture(gfx, color);
    gDPSetCombineMode((*gfx)++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPLoadTextureBlock((*gfx)++, texture, G_IM_FMT_RGBA, G_IM_SIZ_32b, MARIO_ICON_SIZE, MARIO_ICON_SIZE, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, box.left * 4, box.top * 4, (box.left + box.width) * 4, (box.top + box.height) * 4,
                            G_TX_RENDERTILE, 0, 0, MARIO_ICON_SIZE * TEXEL_STEP / box.width,
                            MARIO_ICON_SIZE * TEXEL_STEP / box.height);
}

void MarioHud_DPad(Gfx** gfx, MarioBox box, uint8_t alpha) {
    SetupTexture(gfx, (Color_RGBA8){ 255, 255, 255, alpha });
    gDPSetCombineMode((*gfx)++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPLoadTextureBlock((*gfx)++, gDPadTex, G_IM_FMT_IA, G_IM_SIZ_16b, DPAD_SIZE, DPAD_SIZE, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, box.left * 4, box.top * 4, (box.left + box.width) * 4, (box.top + box.height) * 4,
                            G_TX_RENDERTILE, 0, 0, DPAD_SIZE * TEXEL_STEP / box.width,
                            DPAD_SIZE * TEXEL_STEP / box.height);
}

static void DrawGlyph(Gfx** gfx, int32_t glyph, float left, float top, float scale) {
    const float size = GLYPH_SIZE * scale;
    const int32_t step = (int32_t)(TEXEL_STEP / scale);

    gDPLoadTextureBlock_4b((*gfx)++, kGlyphs[glyph], G_IM_FMT_I, GLYPH_SIZE, GLYPH_SIZE, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                           G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle((*gfx)++, (int32_t)(left * 4.0f), (int32_t)(top * 4.0f), (int32_t)((left + size) * 4.0f),
                            (int32_t)((top + size) * 4.0f), G_TX_RENDERTILE, 0, 0, step, step);
}

static float GetCharacterWidth(char character) {
    return kGlyphWidths[CLAMP((unsigned char)character - FIRST_GLYPH + 1, 0, GLYPH_COUNT)];
}

static void DrawLine(Gfx** gfx, const MarioLabel* label, float shift, Color_RGBA8 color) {
    float left = label->left + shift;

    SetupTexture(gfx, color);
    gDPSetCombineLERP((*gfx)++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE,
                      0);
    for (const char* character = label->text; *character != '\0'; character++) {
        const int32_t glyph = (unsigned char)*character - FIRST_GLYPH;

        if (glyph >= 0 && glyph < GLYPH_COUNT) {
            DrawGlyph(gfx, glyph, left, label->top + shift, label->scale);
        }
        left += GetCharacterWidth(*character) * label->scale;
    }
}

float MarioHud_GetTextWidth(const char* text, float scale) {
    float width = 0.0f;

    for (; *text != '\0'; text++) {
        width += GetCharacterWidth(*text) * scale;
    }
    return width;
}

void MarioHud_Text(Gfx** gfx, const MarioLabel* label) {
    DrawLine(gfx, label, 1.0f, (Color_RGBA8){ 0, 0, 0, MIN(label->color.a, SHADOW_ALPHA) });
    DrawLine(gfx, label, 0.0f, label->color);
}
