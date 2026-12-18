#include "rayman_pose_blend.h"

#include <math.h>

#include "rayman_parts.h"
#include "rayman_rotation.h"

#define BLEND_SECONDS 0.25f
#define NO_CHANNEL (-1)

// Which part a channel carries, so the same part is found in another animation's channel order.
typedef struct ChannelSlot {
    RaymanPartGroup group;
    bool isAnchor;
    int32_t occurrence;
} ChannelSlot;

typedef struct BlendState {
    RaymanShownPose last;
    RaymanShownPose from;
    float progress;
    bool hasLast;
    bool wasRetargeted;
} BlendState;

static BlendState sBlend;

void RaymanPoseBlend_Reset(void) {
    sBlend.hasLast = false;
}

static ChannelSlot GetSlot(const RaymanPose* pose, uint32_t channel) {
    const int16_t object = pose->objectIndex[channel];
    ChannelSlot slot = { RaymanParts_GetGroup(object), RaymanParts_IsAnchor(object), 0 };

    for (uint32_t earlier = 0; earlier < channel; earlier++) {
        const int16_t other = pose->objectIndex[earlier];

        if (RaymanParts_GetGroup(other) == slot.group && RaymanParts_IsAnchor(other) == slot.isAnchor) {
            slot.occurrence++;
        }
    }
    return slot;
}

static int32_t FindSlot(const RaymanPose* pose, ChannelSlot wanted) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const ChannelSlot slot = GetSlot(pose, channel);

        if (slot.group == wanted.group && slot.isAnchor == wanted.isAnchor && slot.occurrence == wanted.occurrence) {
            return (int32_t)channel;
        }
    }
    return NO_CHANNEL;
}

// A channel's matrix is a rotation with each column scaled by the animation's own scale.
static RaymanQuaternion SplitMatrix(const RaymanMatrix* matrix, float* scales) {
    float rotation[3][3];

    for (int32_t column = 0; column < 3; column++) {
        scales[column] =
            fmaxf(sqrtf(SQ(matrix->m[0][column]) + SQ(matrix->m[1][column]) + SQ(matrix->m[2][column])), 0.0001f);
        for (int32_t row = 0; row < 3; row++) {
            rotation[row][column] = matrix->m[row][column] / scales[column];
        }
    }
    return RaymanRotation_ToQuaternion(rotation);
}

static void BlendMatrices(const RaymanMatrix* from, const RaymanMatrix* to, float share, RaymanMatrix* out) {
    float fromScales[3];
    float toScales[3];
    const RaymanQuaternion fromTurn = SplitMatrix(from, fromScales);
    const RaymanQuaternion toTurn = SplitMatrix(to, toScales);
    float rotation[3][3];

    RaymanRotation_FromQuaternion(RaymanRotation_Blend(fromTurn, toTurn, share), rotation);
    for (int32_t column = 0; column < 3; column++) {
        const float scale = fromScales[column] + (toScales[column] - fromScales[column]) * share;

        for (int32_t row = 0; row < 3; row++) {
            out->m[row][column] = rotation[row][column] * scale;
        }
    }
    for (int32_t row = 0; row < 3; row++) {
        out->m[row][3] = from->m[row][3] + (to->m[row][3] - from->m[row][3]) * share;
    }
}

static void BlendPoses(const RaymanShownPose* from, const RaymanShownPose* to, float share, RaymanShownPose* out) {
    out->pose.channelCount = to->pose.channelCount;
    for (uint32_t channel = 0; channel < to->pose.channelCount; channel++) {
        const int32_t source = FindSlot(&from->pose, GetSlot(&to->pose, channel));

        out->pose.objectIndex[channel] = to->pose.objectIndex[channel];
        if (source == NO_CHANNEL) {
            out->pose.world[channel] = to->pose.world[channel];
        } else {
            BlendMatrices(&from->pose.world[source], &to->pose.world[channel], share, &out->pose.world[channel]);
        }
    }
    out->yaw = (int16_t)(from->yaw + (int16_t)(to->yaw - from->yaw) * share);
}

void RaymanPoseBlend_Show(const RaymanShownPose* target, bool isRetargeted, RaymanShownPose* shown) {
    if (!sBlend.hasLast) {
        sBlend.progress = 1.0f;
    } else if (isRetargeted != sBlend.wasRetargeted) {
        sBlend.from = sBlend.last;
        sBlend.progress = 0.0f;
    }
    sBlend.wasRetargeted = isRetargeted;
    sBlend.progress = fminf(sBlend.progress + Rayman_GetDeltaSeconds() / BLEND_SECONDS, 1.0f);
    if (sBlend.progress >= 1.0f) {
        *shown = *target;
    } else {
        const float eased = sBlend.progress * sBlend.progress * (3.0f - 2.0f * sBlend.progress);

        BlendPoses(&sBlend.from, target, eased, shown);
    }
    sBlend.last = *shown;
    sBlend.hasLast = true;
}
