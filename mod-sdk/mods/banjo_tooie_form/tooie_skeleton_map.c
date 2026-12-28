#include "tooie_skeleton_map.h"

#include "tooie_bone_math.h"
#include "tooie_pose_table.h"

#define MUMBO_IDLE_ANIMATION 0xB5
#define MUMBO_TRANSFORMATION 0xD

const LimbAxes kTooieLimbAxes[LIMB_BUILD_COUNT] = {
    [LIMB_BUILD_HIPS] = { { -1, 0, 0 }, { 0, -1, 0 } },       [LIMB_BUILD_CHEST] = { { 1, 0, 0 }, { 0, 1, 0 } },
    [LIMB_BUILD_HEAD] = { { 0, -1, 0 }, { 1, 0, 0 } },        [LIMB_BUILD_SEGMENT] = { { 1, 0, 0 }, { 0, -1, 0 } },
    [LIMB_BUILD_HAND_OR_FOOT] = { { 0, 1, 0 }, { 1, 0, 0 } },
};

const ArmLimbs kTooieArms[ARM_COUNT] = {
    { 14, 8, 16, PLAYER_LIMB_L_SHOULDER, PLAYER_LIMB_L_FOREARM, PLAYER_LIMB_L_HAND },
    { 28, 22, 30, PLAYER_LIMB_R_SHOULDER, PLAYER_LIMB_R_FOREARM, PLAYER_LIMB_R_HAND },
};

// Banjo's bind pose stretches his legs out to the sides; Mumbo's stands.
static const TooieSkeletonMap kBanjoMap = {
    .idleAnimation = TOOIE_ANIM_STAND_IDLE,
    .joints = {
        { 43, PLAYER_LIMB_LOWER, LIMB_BUILD_HIPS, { 0, 1, 0 } },
        { 3, PLAYER_LIMB_LOWER, LIMB_BUILD_HIPS, { 0, 1, 0 } },
        { 1, PLAYER_LIMB_UPPER, LIMB_BUILD_CHEST, { 0, 1, 0 } },
        { 18, PLAYER_LIMB_HEAD, LIMB_BUILD_HEAD, { 0, 1, 0 } },
        { 14, PLAYER_LIMB_L_SHOULDER, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 8, PLAYER_LIMB_L_FOREARM, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 16, PLAYER_LIMB_L_HAND, LIMB_BUILD_HAND_OR_FOOT, { 1, 0, 0 } },
        { 28, PLAYER_LIMB_R_SHOULDER, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 22, PLAYER_LIMB_R_FOREARM, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 30, PLAYER_LIMB_R_HAND, LIMB_BUILD_HAND_OR_FOOT, { -1, 0, 0 } },
        { 10, PLAYER_LIMB_L_THIGH, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 12, PLAYER_LIMB_L_SHIN, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 6, PLAYER_LIMB_L_FOOT, LIMB_BUILD_HAND_OR_FOOT, { 1, 0, 0 } },
        { 24, PLAYER_LIMB_R_THIGH, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 26, PLAYER_LIMB_R_SHIN, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 20, PLAYER_LIMB_R_FOOT, LIMB_BUILD_HAND_OR_FOOT, { -1, 0, 0 } },
    },
    .legs = { { 10, 12, 6, PLAYER_LIMB_L_FOOT }, { 24, 26, 20, PLAYER_LIMB_R_FOOT } },
    .foot = { 17.9f, -10.7f, 24.3f },
    .paw = { 11.0f, 8.0f },
    .rounds = { { 18, { 0.0f, 12.0f, 8.0f }, 18.0f }, { 1, { 0.0f, 6.0f, 3.0f }, 17.0f } },
    .snoutTip = { 0.0f, 9.0f, 45.0f },
    .raisedPaw = { 13.0f, 42.0f, 6.0f },
    .drinkingPaw = { 7.0f, -7.0f, 40.0f },
    .headBoneId = 18,
    .jawBoneId = 74,
};
static const TooieSkeletonMap kMumboMap = {
    .idleAnimation = MUMBO_IDLE_ANIMATION,
    .joints = {
        { 3, PLAYER_LIMB_LOWER, LIMB_BUILD_HIPS, { 0, 1, 0 } },
        { 1, PLAYER_LIMB_UPPER, LIMB_BUILD_CHEST, { 0, 1, 0 } },
        { 18, PLAYER_LIMB_HEAD, LIMB_BUILD_HEAD, { 0, 1, 0 } },
        { 14, PLAYER_LIMB_L_SHOULDER, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 8, PLAYER_LIMB_L_FOREARM, LIMB_BUILD_SEGMENT, { 1, 0, 0 } },
        { 16, PLAYER_LIMB_L_HAND, LIMB_BUILD_HAND_OR_FOOT, { 1, 0, 0 } },
        { 28, PLAYER_LIMB_R_SHOULDER, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 22, PLAYER_LIMB_R_FOREARM, LIMB_BUILD_SEGMENT, { -1, 0, 0 } },
        { 30, PLAYER_LIMB_R_HAND, LIMB_BUILD_HAND_OR_FOOT, { -1, 0, 0 } },
        { 10, PLAYER_LIMB_L_THIGH, LIMB_BUILD_SEGMENT, { 0, -1, 0 } },
        { 12, PLAYER_LIMB_L_SHIN, LIMB_BUILD_SEGMENT, { 0, -1, 0 } },
        { 6, PLAYER_LIMB_L_FOOT, LIMB_BUILD_HAND_OR_FOOT, { 0, -1, 0 } },
        { 24, PLAYER_LIMB_R_THIGH, LIMB_BUILD_SEGMENT, { 0, -1, 0 } },
        { 26, PLAYER_LIMB_R_SHIN, LIMB_BUILD_SEGMENT, { 0, -1, 0 } },
        { 20, PLAYER_LIMB_R_FOOT, LIMB_BUILD_HAND_OR_FOOT, { 0, -1, 0 } },
    },
    .legs = { { 10, 12, 6, PLAYER_LIMB_L_FOOT }, { 24, 26, 20, PLAYER_LIMB_R_FOOT } },
    .foot = { 23.0f, -15.0f, 45.0f },
    .paw = { 28.0f, 18.0f },
    .rounds = { { 18, { 0.0f, 55.0f, 12.0f }, 58.0f }, { 1, { 0.0f, 15.0f, 0.0f }, 30.0f } },
    .snoutTip = { 0.0f, 0.0f, 62.0f },
    .raisedPaw = { 38.0f, 165.0f, 10.0f },
    .drinkingPaw = { 12.0f, 12.0f, 78.0f },
    .headBoneId = 18,
    .jawBoneId = 53,
    .propBoneIds = { 61, 85 },
};

const TooieSkeletonMap* TooieSkeletonMap_Find(const BtBanjo* banjo) {
    BtPlayerState state;

    switch (bt_banjo_get_character(banjo)) {
        case BT_CHARACTER_BANJO_KAZOOIE:
        case BT_CHARACTER_BANJO:
            return &kBanjoMap;
        case BT_CHARACTER_TRANSFORMED:
            bt_banjo_get_state(banjo, &state);
            return (state.transformation == MUMBO_TRANSFORMATION) ? &kMumboMap : NULL;
        default:
            return NULL;
    }
}

const float* TooieSkeletonMap_GetBindDirection(const TooieSkeletonMap* map, int32_t boneId) {
    for (int32_t index = 0; index < JOINT_MAP_COUNT; index++) {
        if (map->joints[index].boneId == boneId) {
            return map->joints[index].along;
        }
    }
    return kTooieRootFrame.origin;
}
