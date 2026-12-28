#include "tooie_drops_note.h"

#include <string.h>

#include "bk_rom.h"
#include "bk_sprite.h"

// ch/musicnote.c: ASSET_6D6_SPRITE_MUSIC_NOTE and the scale its update keeps.
#define SPRITE_MUSIC_NOTE 0x6D6
#define MUSIC_NOTE_SCALE 0.42857143f
// The sprite header shows each frame for two of the game's 30 frames a second.
#define FRAMES_PER_SECOND 15.0f
#define TEXEL_FRACTION 32
#define CUTOUT_ALPHA_THRESHOLD 0x80

typedef struct NoteView {
    const BkSpriteFrame* frame;
    bool isMirrored;
} NoteView;

static const BkSprite* GetNoteSprite(void) {
    static BkSprite sSprite;
    static bool sIsTried = false;

    if (!sIsTried && BkRom_LoadOnce()) {
        sIsTried = true;
        BkSprite_Load(&sSprite, SPRITE_MUSIC_NOTE);
    }
    return sSprite.frameCount > 1 ? &sSprite : NULL;
}

// The frames cover half a turn, edge to edge; the way back plays mirrored for the other half (func_8032CD60).
static NoteView PickView(PlayState* play, const BkSprite* sprite) {
    const uint32_t step = (uint32_t)(play->gameplayFrames * Tooie_GetDeltaSeconds() * FRAMES_PER_SECOND);
    const uint32_t stepsPerTurn = (sprite->frameCount - 1) * 2;
    const uint32_t phase = step % stepsPerTurn;
    const bool isMirrored = phase >= sprite->frameCount;
    const NoteView view = { &sprite->frames[isMirrored ? stepsPerTurn - phase : phase], isMirrored };

    return view;
}

static Vtx* MakeQuad(PlayState* play, const BkSprite* sprite, const BkSpriteFrame* frame) {
    Vtx* quad = Graph_Alloc(play->state.gfxCtx, 4 * sizeof(Vtx));

    for (int32_t corner = 0; corner < 4; corner++) {
        const s16 x = (corner == 1 || corner == 2) ? sprite->width : 0;
        const s16 y = (corner >= 2) ? sprite->height : 0;

        quad[corner].v.ob[0] = x - frame->originX;
        quad[corner].v.ob[1] = frame->originY - y;
        quad[corner].v.ob[2] = 0;
        quad[corner].v.flag = 0;
        quad[corner].v.tc[0] = x * TEXEL_FRACTION;
        quad[corner].v.tc[1] = y * TEXEL_FRACTION;
        memset(quad[corner].v.cn, 0xFF, sizeof(quad[corner].v.cn));
    }
    return quad;
}

static void PlaceBillboard(PlayState* play, Vec3f foot, float unitsPerTexel, bool isMirrored) {
    Matrix_Translate(foot.x, foot.y, foot.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(isMirrored ? -unitsPerTexel : unitsPerTexel, unitsPerTexel, 1.0f, MTXMODE_APPLY);
}

// Banjo-Kazooie draws it unlit, a cutout at full brightness.
static void SetupDraw(Gfx** gfx) {
    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_1CYCLE);
    gDPSetRenderMode((*gfx)++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
    gDPSetAlphaCompare((*gfx)++, G_AC_THRESHOLD);
    gDPSetBlendColor((*gfx)++, 0, 0, 0, CUTOUT_ALPHA_THRESHOLD);
    gSPClearGeometryMode((*gfx)++, G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode((*gfx)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gDPSetCombineMode((*gfx)++, G_CC_DECALRGBA, G_CC_DECALRGBA);
    gDPSetTexturePersp((*gfx)++, G_TP_PERSP);
    gDPSetTextureFilter((*gfx)++, G_TF_BILERP);
    gSPTexture((*gfx)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
}

static void DrawFrame(PlayState* play, Gfx** gfx, const BkSprite* sprite, const BkSpriteFrame* frame) {
    gSPMatrix((*gfx)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetTextureLUT((*gfx)++, G_TT_RGBA16);
    gDPLoadTLUT_pal16((*gfx)++, 0, frame->palette);
    gDPLoadTextureBlock_4b((*gfx)++, frame->pixels, G_IM_FMT_CI, sprite->width, sprite->height, 0,
                           G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                           G_TX_NOLOD);
    gSPVertex((*gfx)++, (uintptr_t)MakeQuad(play, sprite, frame), 4, 0);
    gSP2Triangles((*gfx)++, 0, 2, 1, 0, 0, 3, 2, 0);
    gDPPipeSync((*gfx)++);
    gDPSetTextureLUT((*gfx)++, G_TT_NONE);
}

bool TooieDropsNote_Draw(PlayState* play, Vec3f foot, float scale) {
    const BkSprite* sprite = GetNoteSprite();

    if (sprite == NULL) {
        return false;
    }

    const NoteView view = PickView(play, sprite);
    const float unitsPerTexel =
        sprite->canvasUnits * MUSIC_NOTE_SCALE * TOOIE_GAME_UNITS_PER_BT_UNIT * scale / sprite->width;

    PlaceBillboard(play, foot, unitsPerTexel, view.isMirrored);

    OPEN_DISPS(play->state.gfxCtx);
    SetupDraw(&POLY_OPA_DISP);
    DrawFrame(play, &POLY_OPA_DISP, sprite, view.frame);
    CLOSE_DISPS(play->state.gfxCtx);
    return true;
}
