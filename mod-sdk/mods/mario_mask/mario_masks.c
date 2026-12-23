#include "mario_masks.h"

#include "mario_body.h"
#include "mario_world.h"

// Link's head-limb units (+x ahead, -y up) to SM64's head joint (+x up, +y ahead): both heads as wide.
#define LINK_TO_JOINT 0.216f
#define JOINT_UP 40.0f
#define JOINT_AHEAD 34.0f
// Mask lists may load Link's head matrix back from segment 0x0D at 0x1C0: the eighth limb with a display list.
#define HEAD_MATRIX_COUNT 8

// The current matrix as the head's in Link's limb matrices, which his skipped draw never made.
static void SetHeadSegment(PlayState* play) {
    Mtx* heads = MARIO_ALLOC_GFX(play->state.gfxCtx, HEAD_MATRIX_COUNT * sizeof(Mtx));

    for (int32_t index = 0; index < HEAD_MATRIX_COUNT; index++) {
        MARIO_STORE_MATRIX(&heads[index]);
    }
    OPEN_DISPS(play->state.gfxCtx);
    gSPSegment(POLY_OPA_DISP++, 0x0D, (uintptr_t)heads);
    CLOSE_DISPS(play->state.gfxCtx);
}

#ifdef S2H_MOD
#include "objects/object_mask_truth/object_mask_truth.h"
#include "objects/object_mask_kerfay/object_mask_kerfay.h"
#include "objects/object_mask_yofukasi/object_mask_yofukasi.h"
#include "objects/object_mask_rabit/object_mask_rabit.h"
#include "objects/object_mask_ki_tan/object_mask_ki_tan.h"
#include "objects/object_mask_json/object_mask_json.h"
#include "objects/object_mask_romerny/object_mask_romerny.h"
#include "objects/object_mask_zacho/object_mask_zacho.h"
#include "objects/object_mask_posthat/object_mask_posthat.h"
#include "objects/object_mask_meoto/object_mask_meoto.h"
#include "objects/object_mask_bigelf/object_mask_bigelf.h"
#include "objects/object_mask_gibudo/object_mask_gibudo.h"
#include "objects/object_mask_gero/object_mask_gero.h"
#include "objects/object_mask_dancer/object_mask_dancer.h"
#include "objects/object_mask_skj/object_mask_skj.h"
#include "objects/object_mask_stone/object_mask_stone.h"
#include "objects/object_mask_bree/object_mask_bree.h"
#include "objects/object_mask_bakuretu/object_mask_bakuretu.h"
#include "objects/object_mask_bu_san/object_mask_bu_san.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"

#define BLAST_COOLDOWN 310

void Player_UseItem(PlayState* play, Player* player, ItemId item);
s32 Player_ActionHandler_13(Player* player, PlayState* play);
void Player_Action_11(Player* player, PlayState* play);
void Player_Action_12(Player* player, PlayState* play);
void func_80839978(PlayState* play, Player* player);
void func_80839A10(PlayState* play, Player* player);
s32 func_80127438(PlayState* play, Player* player, s32 mask);
void Player_DrawCouplesMask(PlayState* play, Player* player);
void Player_DrawCircusLeadersMask(PlayState* play, Player* player);
void Player_DrawBlastMask(PlayState* play, Player* player);
void Player_DrawBunnyHood(PlayState* play);
void Player_DrawGreatFairysMask(PlayState* play, Player* player);

// In the order of PLAYER_MASK_TRUTH on.
static const char* const kMaskLists[] = {
    object_mask_truth_DL_0001A0,
    gKafeisMaskDL,
    object_mask_yofukasi_DL_000490,
    object_mask_rabit_DL_000610,
    object_mask_ki_tan_DL_0004A0,
    object_mask_json_DL_0004C0,
    object_mask_romerny_DL_0007A0,
    object_mask_zacho_DL_000700,
    object_mask_posthat_DL_000290,
    object_mask_meoto_DL_0005A0,
    object_mask_bigelf_DL_0016F0,
    object_mask_gibudo_DL_000250,
    gDonGeroMaskDL,
    object_mask_dancer_DL_000EF0,
    object_mask_skj_DL_0009F0,
    object_mask_stone_DL_000820,
    object_mask_bree_DL_0003C0,
    object_mask_bakuretu_DL_0005C0,
    object_mask_bu_san_DL_000710,
};

bool MarioMasks_IsForLinkOnly(uint8_t item) {
    return (item >= ITEM_MASK_DEKU && item <= ITEM_MASK_FIERCE_DEITY) || item == ITEM_MASK_GIANT;
}

void MarioMasks_PutOnLink(const SOHModApi* api, PlayState* play, Player* player, uint8_t item) {
    api->SetActiveForm(NULL);
    Player_UseItem(play, player, item);
    Player_ActionHandler_13(player, play);
}

bool MarioMasks_IsWearable(uint8_t item) {
    return item >= ITEM_MASK_TRUTH && item < ITEM_MASK_GIANT;
}

void MarioMasks_Wear(PlayState* play, Player* player, uint8_t item) {
    Player_UseItem(play, player, item);
}

static void Explode(PlayState* play, Player* player) {
    const Vec3f* face = &player->actor.focus.pos;
    EnBom* bomb;

    if (player->blastMaskTimer != 0) {
        return;
    }
    bomb = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, face->x, face->y, face->z, BOMB_EXPLOSIVE_TYPE_BOMB,
                               0, 0, BOMB_TYPE_BODY);
    if (bomb != NULL) {
        bomb->timer = 0;
        player->blastMaskTimer = BLAST_COOLDOWN;
    }
}

bool MarioMasks_UseB(PlayState* play, Player* player, bool isPressed) {
    switch (player->currentMask) {
        case PLAYER_MASK_BLAST:
            if (isPressed) {
                Explode(play, player);
            }
            return true;
        case PLAYER_MASK_BREMEN:
            if (isPressed) {
                func_80839978(play, player);
            }
            return true;
        case PLAYER_MASK_KAMARO:
            if (isPressed) {
                func_80839A10(play, player);
            }
            return true;
        default:
            return false;
    }
}

bool MarioMasks_IsBusy(const Player* player) {
    return player->actionFunc == Player_Action_11 || player->actionFunc == Player_Action_12;
}

static bool IsOnButton(uint8_t item) {
    for (uint8_t button = EQUIP_SLOT_C_LEFT; button <= EQUIP_SLOT_C_RIGHT; button++) {
        if (MARIO_EQUIPPED_ITEM(button) == item) {
            return true;
        }
    }
    for (uint8_t button = MARIO_ITEM_BUTTON_DRIGHT; button <= MARIO_ITEM_BUTTON_DUP; button++) {
        if (MARIO_EQUIPPED_ITEM(button) == item) {
            return true;
        }
    }
    return false;
}

// As on Link, a mask no longer on a button comes off.
void MarioMasks_Update(PlayState* play, Player* player) {
    if (player->currentMask == PLAYER_MASK_NONE) {
        return;
    }

    const uint8_t item = Player_MaskIdToItemId(player->currentMask - 1);

    if (!IsOnButton(item)) {
        MarioMasks_Wear(play, player, item);
    }
}

// Each draws what moves on its mask; the mask's own list follows.
static void PrepareMask(PlayState* play, Player* player) {
    switch (player->currentMask) {
        case PLAYER_MASK_COUPLE:
            Player_DrawCouplesMask(play, player);
            break;
        case PLAYER_MASK_CIRCUS_LEADER:
            Player_DrawCircusLeadersMask(play, player);
            break;
        case PLAYER_MASK_BLAST:
            Player_DrawBlastMask(play, player);
            break;
        case PLAYER_MASK_BUNNY:
            Player_DrawBunnyHood(play);
            break;
        case PLAYER_MASK_GREAT_FAIRY:
            Player_DrawGreatFairysMask(play, player);
            break;
        default:
            break;
    }
}

static bool IsDrawable(PlayState* play, Player* player) {
    return player->currentMask != PLAYER_MASK_NONE && player->currentMask < PLAYER_MASK_GIANT &&
           func_80127438(play, player, player->currentMask);
}

static void DrawMask(PlayState* play, Player* player) {
    OPEN_DISPS(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    PrepareMask(play, player);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)kMaskLists[player->currentMask - 1]);
    CLOSE_DISPS(play->state.gfxCtx);
}
#else
#include "objects/object_link_child/object_link_child.h"

#define BUNNY_EAR_COUNT 2

static const char* const kMaskLists[PLAYER_MASK_MAX - 1] = {
    gLinkChildKeatonMaskDL, gLinkChildSkullMaskDL, gLinkChildSpookyMaskDL, gLinkChildBunnyHoodDL,
    gLinkChildGoronMaskDL,  gLinkChildZoraMaskDL,  gLinkChildGerudoMaskDL, gLinkChildMaskOfTruthDL,
};

// The game's ears at rest, in the hood's own units.
static const Vec3f kEarPositions[BUNNY_EAR_COUNT] = { { 97.0f, -1203.0f, -240.0f }, { 97.0f, -1203.0f, 240.0f } };
static Vec3s sEarRotations[BUNNY_EAR_COUNT] = { { 0x3E2, 0xDBE, -0x348A }, { -0x3E2, -0xDBE, -0x348A } };

bool MarioMasks_IsForLinkOnly(uint8_t item) {
    return false;
}

void MarioMasks_PutOnLink(const SOHModApi* api, PlayState* play, Player* player, uint8_t item) {
}

// The trade masks go through the game's own item use, with the other trade items.
bool MarioMasks_IsWearable(uint8_t item) {
    return false;
}

void MarioMasks_Wear(PlayState* play, Player* player, uint8_t item) {
}

bool MarioMasks_UseB(PlayState* play, Player* player, bool isPressed) {
    return false;
}

bool MarioMasks_IsBusy(const Player* player) {
    return false;
}

void MarioMasks_Update(PlayState* play, Player* player) {
}

static bool IsDrawable(PlayState* play, Player* player) {
    return player->currentMask != PLAYER_MASK_NONE && player->currentMask < PLAYER_MASK_MAX;
}

static Mtx* PlaceEars(PlayState* play) {
    Mtx* ears = MARIO_ALLOC_GFX(play->state.gfxCtx, BUNNY_EAR_COUNT * sizeof(Mtx));

    Matrix_Push();
    for (int32_t ear = 0; ear < BUNNY_EAR_COUNT; ear++) {
        Matrix_SetTranslateRotateYXZ(kEarPositions[ear].x, kEarPositions[ear].y, kEarPositions[ear].z,
                                     &sEarRotations[ear]);
        MARIO_STORE_MATRIX(&ears[ear]);
    }
    Matrix_Pop();
    return ears;
}

static void DrawMask(PlayState* play, Player* player) {
    OPEN_DISPS(play->state.gfxCtx);
    if (player->currentMask == PLAYER_MASK_BUNNY) {
        gSPSegment(POLY_OPA_DISP++, 0x0B, (uintptr_t)PlaceEars(play));
    }
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)kMaskLists[player->currentMask - 1]);
    CLOSE_DISPS(play->state.gfxCtx);
}
#endif

static void FitToHead(const MtxF* head, MtxF* out) {
    for (int32_t axis = 0; axis < 3; axis++) {
        const float up = head->mf[0][axis];
        const float ahead = head->mf[1][axis];

        out->mf[0][axis] = ahead * LINK_TO_JOINT;
        out->mf[1][axis] = -up * LINK_TO_JOINT;
        out->mf[2][axis] = head->mf[2][axis] * LINK_TO_JOINT;
        out->mf[3][axis] = head->mf[3][axis] + up * JOINT_UP + ahead * JOINT_AHEAD;
        out->mf[axis][3] = 0.0f;
    }
    out->mf[3][3] = 1.0f;
}

void MarioMasks_Draw(PlayState* play, Player* player) {
    MtxF head;
    MtxF fitted;

    if (!IsDrawable(play, player) || !MarioBody_GetHead(&head)) {
        return;
    }
    FitToHead(&head, &fitted);
    MARIO_SETUP_OPA(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Put(&fitted);
    SetHeadSegment(play);
    DrawMask(play, player);
    Matrix_Pop();
}
