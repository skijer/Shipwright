#include "mario_coins.h"

#include <stdio.h>

#ifdef S2H_MOD
#include "overlays/actors/ovl_En_Gamelupy/z_en_gamelupy.h"
#include "overlays/actors/ovl_En_Sc_Ruppe/z_en_sc_ruppe.h"
#include "overlays/actors/ovl_En_Scopecoin/z_en_scopecoin.h"
#else
#include "overlays/actors/ovl_En_Ex_Ruppy/z_en_ex_ruppy.h"
#include "overlays/actors/ovl_En_G_Switch/z_en_g_switch.h"
#endif
#include "mario_form.h"
#include "mario_hud.h"
#include "mario_rom.h"
#include "mario_world.h"

// SM64 (US): the HUD's letters are in segment 2, the coin in common1; offsets are the decomp's.
#define SEGMENT2_ROM_OFFSET 0x108A40
#define GLYPH_TEXTURE_SIZE 0x200
#define TIMES_TEXTURE 0x4200
#define COIN_GLYPH_TEXTURE 0x4400
#define COIN_TEXTURE 0x5780
#define COIN_TEXTURE_SIZE 0x800
#define COIN_FRAMES 4
#define COIN_SIDE 32

#define GLYPH_SIDE 16
#define DIGIT_COUNT 10
#define TIMES_GLYPH DIGIT_COUNT
#define COIN_GLYPH (DIGIT_COUNT + 1)
#define GLYPH_COUNT (DIGIT_COUNT + 2)
#define DIGIT_ADVANCE 12
#define COUNTER_LEFT 26
#define COUNTER_TOP 206
#define COUNTER_NUMBER 30

#define HEART_HEALTH 0x10
#define HEART_EXTRA_HEALTH (2 * HEART_HEALTH)
#define HEART_COINS 1
// Tall as a get-item model.
#define GIVEN_COIN_SIZE 70.0f

typedef enum CoinKind {
    COIN_GREEN,
    COIN_BLUE,
    COIN_RED,
    COIN_GOLD,
    COIN_PURPLE,
    COIN_SILVER,
    COIN_KIND_COUNT,
    COIN_NONE = COIN_KIND_COUNT
} CoinKind;

// `size` is in SM64's units.
typedef struct CoinLook {
    Color_RGB8 color;
    float size;
    int16_t health;
} CoinLook;

// Named by rupee: the blue one (5) is SM64's red coin and the red one (20) its blue coin, the more valuable.
static const CoinLook kLooks[COIN_KIND_COUNT] = {
    [COIN_GREEN] = { { 255, 255, 0 }, 64.0f, HEART_HEALTH / 2 },
    [COIN_BLUE] = { { 255, 0, 0 }, 70.0f, HEART_HEALTH },
    [COIN_RED] = { { 120, 120, 255 }, 80.0f, 2 * HEART_HEALTH },
    [COIN_GOLD] = { { 255, 150, 20 }, 120.0f, 5 * HEART_HEALTH },
    [COIN_PURPLE] = { { 200, 70, 255 }, 90.0f, 3 * HEART_HEALTH },
    [COIN_SILVER] = { { 225, 230, 245 }, 70.0f, HEART_HEALTH },
};

static const SOHModApi* sApi;
static uint8_t sGlyphs[GLYPH_COUNT][GLYPH_SIDE * GLYPH_SIDE * 4];
static bool sAreGlyphsRead;
static bool sIsCounterDue;

static const uint8_t* GetCoinTextures(void) {
    const uint8_t* bank = MarioRom_GetBank(MARIO_ROM_COMMON1);

    return (bank == NULL) ? NULL : bank + COIN_TEXTURE;
}

static bool IsMario(void) {
    return sApi->IsFormActive(MARIO_FORM_KEY) && GetCoinTextures() != NULL;
}

static bool ReadGlyphsOnce(void) {
    const uint8_t* bank = sAreGlyphsRead ? NULL : MarioRom_GetBank(SEGMENT2_ROM_OFFSET);

    if (bank == NULL) {
        return sAreGlyphsRead;
    }
    for (int32_t digit = 0; digit < DIGIT_COUNT; digit++) {
        MarioRom_ReadRgba16(bank + digit * GLYPH_TEXTURE_SIZE, GLYPH_SIDE * GLYPH_SIDE, sGlyphs[digit]);
    }
    MarioRom_ReadRgba16(bank + TIMES_TEXTURE, GLYPH_SIDE * GLYPH_SIDE, sGlyphs[TIMES_GLYPH]);
    MarioRom_ReadRgba16(bank + COIN_GLYPH_TEXTURE, GLYPH_SIDE * GLYPH_SIDE, sGlyphs[COIN_GLYPH]);
    sAreGlyphsRead = true;
    return true;
}

// A billboard standing on the current matrix's origin.
static void DrawCoin(PlayState* play, CoinKind kind, float height, float bottom) {
    static Vtx sQuad[4] = {
        VTX(-50, 0, 0, 0, COIN_SIDE << 5, 255, 255, 255, 255),
        VTX(50, 0, 0, COIN_SIDE << 5, COIN_SIDE << 5, 255, 255, 255, 255),
        VTX(50, 100, 0, COIN_SIDE << 5, 0, 255, 255, 255, 255),
        VTX(-50, 100, 0, 0, 0, 255, 255, 255, 255),
    };
    const Color_RGB8* color = &kLooks[kind].color;
    // SM64 shows each picture for two of its thirty frames a second.
    const int32_t frame = (play->gameplayFrames * 3 / 4) % COIN_FRAMES;
    const uint8_t* texture = GetCoinTextures() + frame * COIN_TEXTURE_SIZE;

    OPEN_DISPS(play->state.gfxCtx);
    MARIO_SETUP_OPA(play->state.gfxCtx);
    Matrix_Push();
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(height / 100.0f, height / 100.0f, height / 100.0f, MTXMODE_APPLY);
    Matrix_Translate(0.0f, bottom * 100.0f, 0.0f, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPClearGeometryMode(POLY_OPA_DISP++, G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN);
    gDPSetCombineMode(POLY_OPA_DISP++, G_CC_MODULATEIA_PRIM, G_CC_PASS2);
    gDPSetRenderMode(POLY_OPA_DISP++, G_RM_PASS, G_RM_AA_ZB_TEX_EDGE2);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, color->r, color->g, color->b, 255);
    gSPTexture(POLY_OPA_DISP++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock(POLY_OPA_DISP++, texture, G_IM_FMT_IA, G_IM_SIZ_16b, COIN_SIDE, COIN_SIDE, 0,
                        G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP, 5, 5, G_TX_NOLOD, G_TX_NOLOD);
    gSPVertex(POLY_OPA_DISP++, (uintptr_t)sQuad, 4, 0);
    gSP2Triangles(POLY_OPA_DISP++, 0, 1, 2, 0, 0, 2, 3, 0);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

static CoinKind GetDropKind(int32_t dropId) {
    switch (dropId) {
        case ITEM00_RUPEE_GREEN:
            return COIN_GREEN;
        case ITEM00_RUPEE_BLUE:
            return COIN_BLUE;
        case ITEM00_RUPEE_RED:
            return COIN_RED;
        case MARIO_DROP_RUPEE_GOLD:
            return COIN_GOLD;
        case ITEM00_RUPEE_PURPLE:
            return COIN_PURPLE;
        default:
            return COIN_NONE;
    }
}

// The game's rupee actors count green, blue, red, gold, purple and silver.
static CoinKind GetActorKind(const Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_ITEM00:
            return GetDropKind(actor->params);
#ifdef S2H_MOD
        case ACTOR_EN_GAMELUPY:
            return (CoinKind)((const EnGamelupy*)actor)->type;
        case ACTOR_EN_SC_RUPPE:
            return (CoinKind)((const EnScRuppe*)actor)->ruppeIndex;
        case ACTOR_EN_SCOPECOIN: {
            const CoinKind kind = (CoinKind)((const EnScopecoin*)actor)->rupeeIndex;

            // Its seventh is one more red.
            return (kind < COIN_KIND_COUNT) ? kind : COIN_RED;
        }
#else
        case ACTOR_EN_EX_RUPPY: {
            const EnExRuppy* rupee = (const EnExRuppy*)actor;

            return rupee->invisible ? COIN_NONE : (CoinKind)rupee->colorIdx;
        }
        case ACTOR_EN_G_SWITCH: {
            const EnGSwitch* rupee = (const EnGSwitch*)actor;
            const bool isRupee = rupee->type == ENGSWITCH_SILVER_RUPEE || rupee->type == ENGSWITCH_TARGET_RUPEE;

            return (isRupee && !rupee->broken) ? (CoinKind)rupee->colorIdx : COIN_NONE;
        }
#endif
        default:
            return COIN_NONE;
    }
}

static bool IsBlinkedOut(const Actor* actor) {
    return actor->id == ACTOR_EN_ITEM00 && MARIO_DROP_IS_BLINKED_OUT((const EnItem00*)actor);
}

static void DrawActorAsCoin(Actor* actor, PlayState* play, bool* shouldDraw) {
    const CoinKind kind = GetActorKind(actor);

    if (kind < COIN_GREEN || kind >= COIN_KIND_COUNT || !*shouldDraw || !IsMario()) {
        return;
    }
    *shouldDraw = false;
    if (IsBlinkedOut(actor)) {
        return;
    }
    Matrix_Push();
    Matrix_Translate(actor->world.pos.x, actor->world.pos.y, actor->world.pos.z, MTXMODE_NEW);
    DrawCoin(play, kind, kLooks[kind].size / MARIO_WORLD_SCALE, 0.0f);
    Matrix_Pop();
}

static CoinKind GetModelKind(int32_t drawId) {
    switch (drawId) {
        case GID_RUPEE_GREEN:
            return COIN_GREEN;
        case GID_RUPEE_BLUE:
            return COIN_BLUE;
        case GID_RUPEE_RED:
            return COIN_RED;
        case MARIO_MODEL_RUPEE_GOLD:
            return COIN_GOLD;
        case GID_RUPEE_PURPLE:
            return COIN_PURPLE;
#ifdef S2H_MOD
        case GID_RUPEE_SILVER:
            return COIN_SILVER;
#endif
        default:
            return COIN_NONE;
    }
}

static void DrawModelAsCoin(PlayState* play, int32_t drawId, bool* isHandled) {
    const CoinKind kind = GetModelKind(drawId);

    if (kind == COIN_NONE || *isHandled || !IsMario()) {
        return;
    }
    *isHandled = true;
    DrawCoin(play, kind, GIVEN_COIN_SIZE, -0.5f);
}

#ifdef S2H_MOD
static void ReplaceActor(Actor* actor, bool* shouldDraw) {
    DrawActorAsCoin(actor, gPlayState, shouldDraw);
}

static void ReplaceModel(PlayState* play, s16* drawId, bool* isHandled) {
    DrawModelAsCoin(play, *drawId, isHandled);
}
#else
static void ReplaceActor(Actor* actor, PlayState* play, bool* shouldDraw) {
    DrawActorAsCoin(actor, play, shouldDraw);
}

// Items offered by plain id leave the player's entry empty and only name their model in his own field.
static int32_t GetEntryModel(PlayState* play, const GetItemEntry* entry) {
    Player* player = GET_PLAYER(play);
    const bool isEmptyHeldEntry = entry == &player->getItemEntry && entry->objectId == OBJECT_INVALID;

    return isEmptyHeldEntry ? MARIO_GIVEN_MODEL(player) - 1 : entry->gid;
}

static void ReplaceModel(PlayState* play, GetItemEntry* entry, bool* isHandled) {
    if (entry->drawFunc == NULL) {
        DrawModelAsCoin(play, GetEntryModel(play, entry), isHandled);
    }
}
#endif

static CoinKind GetItemKind(int32_t item) {
    switch (item) {
        case ITEM_RUPEE_GREEN:
            return COIN_GREEN;
        case ITEM_RUPEE_BLUE:
            return COIN_BLUE;
        case ITEM_RUPEE_RED:
            return COIN_RED;
        case MARIO_ITEM_RUPEE_GOLD:
            return COIN_GOLD;
        case ITEM_RUPEE_PURPLE:
            return COIN_PURPLE;
#ifdef S2H_MOD
        case ITEM_RUPEE_SILVER:
            return COIN_SILVER;
#endif
        default:
            return COIN_NONE;
    }
}

static void Heal(PlayState* play, int16_t health) {
    if (MARIO_PLAYER_HEALTH < MARIO_PLAYER_HEALTH_CAPACITY) {
        Health_ChangeBy(play, health);
    }
}

// On top of what the game gives for the item.
static void AddMarioReward(PlayState* play, uint8_t* item, bool* isHandled) {
    if (*isHandled || !IsMario()) {
        return;
    }
    if (*item == MARIO_ITEM_HEART) {
        Heal(play, HEART_EXTRA_HEALTH);
        Rupees_ChangeBy(HEART_COINS);
        return;
    }

    const CoinKind kind = GetItemKind(*item);

    if (kind != COIN_NONE) {
        Heal(play, kLooks[kind].health);
    }
}

static void TakeOverCounter(bool* shouldDraw, va_list args) {
    if (!*shouldDraw || !IsMario() || !ReadGlyphsOnce()) {
        return;
    }
    *shouldDraw = false;
    sIsCounterDue = true;
}

static void DrawGlyph(Gfx** gfx, int32_t glyph, int32_t left, uint8_t alpha) {
    MarioHud_Picture(gfx, sGlyphs[glyph], GLYPH_SIDE, (MarioBox){ left, COUNTER_TOP, GLYPH_SIDE, GLYPH_SIDE },
                     (Color_RGBA8){ 255, 255, 255, alpha });
}

static void DrawCounter(PlayState* play) {
    const uint8_t alpha = (uint8_t)CLAMP(play->interfaceCtx.magicAlpha, 0, 255);
    char number[8];

    if (!sIsCounterDue) {
        return;
    }
    sIsCounterDue = false;

    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }

    int32_t left = OTRGetRectDimensionFromLeftEdge(COUNTER_LEFT);

    DrawGlyph(&gfx, COIN_GLYPH, left, alpha);
    DrawGlyph(&gfx, TIMES_GLYPH, left + GLYPH_SIDE, alpha);
    left += COUNTER_NUMBER;
    snprintf(number, sizeof(number), "%d", MARIO_PLAYER_RUPEES);
    for (const char* digit = number; *digit >= '0' && *digit <= '9'; digit++) {
        DrawGlyph(&gfx, *digit - '0', left, alpha);
        left += DIGIT_ADVANCE;
    }
    MarioHud_End(play, gfx);
}

void MarioCoins_Register(const SOHModApi* api) {
    sApi = api;
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(api, ShouldActorDraw, ReplaceActor);
    api->RegisterVB(VB_DRAW_RUPEE_ICON, TakeOverCounter);
    api->RegisterVB(VB_DRAW_RUPEE_COUNTER, TakeOverCounter);
#else
    SOH_REGISTER_HOOK(api, OnActorDraw, ReplaceActor);
    api->RegisterVB(VB_RENDER_RUPEE_COUNTER, TakeOverCounter);
#endif
    SOH_REGISTER_HOOK(api, OnGetItemDraw, ReplaceModel);
    SOH_REGISTER_HOOK(api, OnResolveItemGive, AddMarioReward);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawCounter);
}
