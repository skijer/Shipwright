#include "rayman_link_hands.h"

#include "rayman_held_item_mesh.h"
#include "rayman_items.h"
#include "rayman_limb_trace.h"
#include "rayman_model.h"
#include "rayman_parts.h"
#include "rayman_retarget.h"

typedef struct LimbAnchor {
    RaymanPartGroup group;
    int32_t limb;
} LimbAnchor;

static const LimbAnchor kLimbAnchors[] = {
    { RAYMAN_PART_HEAD, PLAYER_LIMB_HEAD },         { RAYMAN_PART_RIGHT_HAND, PLAYER_LIMB_R_HAND },
    { RAYMAN_PART_LEFT_HAND, PLAYER_LIMB_L_HAND },  { RAYMAN_PART_RIGHT_FOOT, PLAYER_LIMB_R_FOOT },
    { RAYMAN_PART_LEFT_FOOT, PLAYER_LIMB_L_FOOT },
};

// Drawn in place of a bare hand: a limb with a display list still records its body part position.
static Gfx sNothing[] = { gsSPEndDisplayList() };

static Vec3f sAnchors[PLAYER_LIMB_MAX];
static bool sHasAnchor[PLAYER_LIMB_MAX];
// Where Player_Draw would have put each moved limb, for the limb trace.
static Vec3f sLinkOrigins[PLAYER_LIMB_MAX];
static bool sIsDrawingLink;

static int32_t FindAnchorChannel(const RaymanPose* pose, RaymanPartGroup group) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];

        if (RaymanParts_GetGroup(object) == group && RaymanParts_IsAnchor(object)) {
            return (int32_t)channel;
        }
    }
    return -1;
}

void RaymanLinkHands_Place(const RaymanPose* pose, Vec3f position, int16_t yaw) {
    for (int32_t index = 0; index < ARRAY_COUNT(kLimbAnchors); index++) {
        const int32_t limb = kLimbAnchors[index].limb;
        const int32_t channel = FindAnchorChannel(pose, kLimbAnchors[index].group);

        sHasAnchor[limb] = channel >= 0;
        if (!sHasAnchor[limb]) {
            continue;
        }

        const Vec3f limbInPart = RaymanRetarget_GetLinkLimbInPart(pose->objectIndex[channel]);

        sAnchors[limb] = RaymanModel_GetChannelPoint(pose, (uint32_t)channel, limbInPart, position, yaw);
    }
    if (RaymanLimbTrace_IsOn()) {
        RaymanLimbTrace_LogPose(gPlayState, GET_PLAYER(gPlayState), pose, yaw);
    }
}

// The bottle is drawn apart from the hand holding it, so it shows without Link's hand.
static bool IsLeftItemShown(const Player* player) {
    return player->leftHandType == PLAYER_MODELTYPE_LH_BOOMERANG || player->leftHandType == PLAYER_MODELTYPE_LH_HAMMER;
}

static bool IsRightItemShown(const Player* player) {
    switch (player->rightHandType) {
        case PLAYER_MODELTYPE_RH_BOW_SLINGSHOT:
        case PLAYER_MODELTYPE_RH_BOW_SLINGSHOT_2:
        case PLAYER_MODELTYPE_RH_OCARINA:
        case PLAYER_MODELTYPE_RH_OOT:
        case PLAYER_MODELTYPE_RH_HOOKSHOT:
            return true;
        default:
            return false;
    }
}

// Cutscenes put the ocarina in Link's hand without an item of Rayman's in use.
static bool ShouldDrawLinkItems(const Player* player) {
    return RaymanItems_IsLinkUsingItem() || IsLeftItemShown(player) || IsRightItemShown(player) ||
           player->itemAction == PLAYER_IA_DEKU_STICK;
}

void RaymanLinkHands_DrawLinkItems(PlayState* play, Player* player) {
    if (!ShouldDrawLinkItems(player)) {
        return;
    }
    // Rayman's own draw holds up the item Link shows or gets (rayman_item_get.c); Link's would draw it a second time.
    const int16_t shownItem = player->unk_862;

    player->unk_862 = 0;
    sIsDrawingLink = true;
    player->actor.draw(&player->actor, play);
    sIsDrawingLink = false;
    player->unk_862 = shownItem;
}

// The limb hangs from its parent's matrix, current here; its joint offset is solved so its origin lands on Rayman.
static void MoveOntoRayman(int32_t limb, Vec3f* jointPosition) {
    MtxF parent;
    MtxF inverse;

    if (!sHasAnchor[limb]) {
        return;
    }
    Matrix_Get(&parent);
    SkinMatrix_Vec3fMtxFMultXYZ(&parent, jointPosition, &sLinkOrigins[limb]);
    if (SkinMatrix_Invert(&parent, &inverse) != 0) {
        return;
    }
    SkinMatrix_Vec3fMtxFMultXYZ(&inverse, &sAnchors[limb], jointPosition);
}

static void ShowOnlyHeldItems(Player* player, int32_t limbIndex, Gfx** dList, Gfx* limbDList, Vec3f* pos) {
    if (!sIsDrawingLink) {
        return;
    }
    switch (limbIndex) {
        case PLAYER_LIMB_L_HAND:
            *dList = IsLeftItemShown(player) ? RaymanHeldItemMesh_RemoveLinkHand(gPlayState, *dList) : sNothing;
            MoveOntoRayman(limbIndex, pos);
            break;
        case PLAYER_LIMB_R_HAND:
            *dList = IsRightItemShown(player) ? RaymanHeldItemMesh_RemoveLinkHand(gPlayState, *dList) : sNothing;
            MoveOntoRayman(limbIndex, pos);
            break;
        case PLAYER_LIMB_HEAD:
        case PLAYER_LIMB_L_FOOT:
        case PLAYER_LIMB_R_FOOT:
            *dList = NULL;
            MoveOntoRayman(limbIndex, pos);
            break;
        default:
            *dList = NULL;
            break;
    }
}

static void TraceLinkLimb(PlayState* play, Player* player, int32_t limbIndex) {
    const bool isTraced = limbIndex == PLAYER_LIMB_L_HAND || limbIndex == PLAYER_LIMB_R_HAND ||
                          limbIndex == PLAYER_LIMB_L_FOOT || limbIndex == PLAYER_LIMB_R_FOOT;

    if (sIsDrawingLink && isTraced && sHasAnchor[limbIndex] && RaymanLimbTrace_IsOn()) {
        RaymanLimbTrace_LogDrawnLimb(play, limbIndex, sLinkOrigins[limbIndex]);
    }
}

void RaymanLinkHands_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayerResolveLimbDraw, ShowOnlyHeldItems);
    SOH_REGISTER_HOOK(api, OnPlayerPostLimbDraw, TraceLinkLimb);
}
