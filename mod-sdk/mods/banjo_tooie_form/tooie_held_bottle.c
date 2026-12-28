#include "tooie_held_bottle.h"

#include "tooie_link_skeleton.h"
#include "tooie_poses.h"
#include "tooie_transform.h"
#include "objects/object_link_boy/object_link_boy.h"
#include "objects/object_link_child/object_link_child.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#define POINT_LEFT_HAND 5
// The bottle's grip, in Link's hand limb units: his palm.
#define GRIP_DISTANCE 250.0f
// Paws over this share of the body's height hold the catch up; lower, he walked off with it.
#define RAISED_SHARE 0.8f
#define NO_BOTTLE (-1)

s32 Player_ActionToBottle(Player* player, s32 itemAction);

typedef struct CatchText {
    uint16_t textId;
    int32_t itemAction;
} CatchText;

static const CatchText kCatchTexts[] = {
    { 0x46, PLAYER_IA_BOTTLE_FAIRY },
    { 0x47, PLAYER_IA_BOTTLE_FISH },
    { 0x5D, PLAYER_IA_BOTTLE_FIRE },
    { 0x7A, PLAYER_IA_BOTTLE_BUG },
};

// z_player_lib.c's sBottleColors, by bottle content from PLAYER_IA_BOTTLE on.
static const Color_RGB8 kContentColors[] = {
    { 255, 255, 255 }, { 80, 80, 255 },   { 255, 100, 255 }, { 0, 0, 255 }, { 255, 0, 255 },
    { 255, 0, 255 },   { 200, 200, 100 }, { 255, 0, 0 },     { 0, 0, 255 }, { 0, 255, 0 },
    { 255, 255, 255 }, { 255, 255, 255 }, { 80, 80, 255 },
};

static int32_t FindCaughtAction(PlayState* play) {
    if (play->msgCtx.msgMode == MSGMODE_NONE) {
        return NO_BOTTLE;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kCatchTexts); index++) {
        if (kCatchTexts[index].textId == play->msgCtx.textId) {
            return kCatchTexts[index].itemAction;
        }
    }
    return NO_BOTTLE;
}

bool TooieHeldBottle_IsShowingCatch(PlayState* play) {
    return FindCaughtAction(play) != NO_BOTTLE;
}

static void DrawBottle(PlayState* play, Player* player, int32_t content) {
    Gfx* bottle = (Gfx*)(LINK_IS_ADULT ? gLinkAdultBottleDL : gLinkChildBottleDL);
    const Color_RGB8* color = &kContentColors[content];

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    if (GameInteractor_Should(VB_PLAYER_DRAW_BOTTLE, true, player, play)) {
        gDPSetEnvColor(POLY_XLU_DISP++, color->r, color->g, color->b, 0);
        gSPDisplayList(POLY_XLU_DISP++, bottle);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static void PlaceInHand(PlayState* play, Player* player, Vec3f paw) {
    TooieLinkLimbs limbs;
    MtxF hand;

    TooieLinkSkeleton_GetCurrent(play, player, &limbs);
    hand = limbs.limb[PLAYER_LIMB_L_HAND];
    hand.mf[3][0] = 0.0f;
    hand.mf[3][1] = 0.0f;
    hand.mf[3][2] = 0.0f;
    Matrix_Translate(paw.x, paw.y, paw.z, MTXMODE_NEW);
    Matrix_RotateY(player->actor.shape.rot.y * (M_PI / 32768.0f), MTXMODE_APPLY);
    Matrix_Mult(&hand, MTXMODE_APPLY);
}

static void PlaceUpright(Player* player, Vec3f paws) {
    Matrix_Translate(paws.x, paws.y, paws.z, MTXMODE_NEW);
    Matrix_RotateY(player->actor.shape.rot.y * (M_PI / 32768.0f), MTXMODE_APPLY);
    Matrix_Scale(player->actor.scale.x, player->actor.scale.y, player->actor.scale.z, MTXMODE_APPLY);
}

void TooieHeldBottle_Draw(PlayState* play, Player* player, const BtBanjo* banjo) {
    const int32_t caught = FindCaughtAction(play);
    const int32_t content = Player_ActionToBottle(player, (caught != NO_BOTTLE) ? caught : player->itemAction);
    const bool isInHand = player->leftHandType == PLAYER_MODELTYPE_LH_BOTTLE;
    float point[3];

    if (content < 0 || (caught == NO_BOTTLE && !isInHand) || !bt_banjo_get_model_point(banjo, POINT_LEFT_HAND, point)) {
        return;
    }
    if (caught != NO_BOTTLE) {
        const Vec3f paws = TooiePoses_GetHands(player, banjo);

        if (paws.y < player->actor.world.pos.y + TooieTransform_GetBodyHeight() * RAISED_SHARE) {
            return;
        }
        PlaceUpright(player, paws);
    } else {
        PlaceInHand(play, player, Tooie_ToGameUnits(point));
    }
    Matrix_Translate(0.0f, -GRIP_DISTANCE, 0.0f, MTXMODE_APPLY);
    DrawBottle(play, player, content);
}
