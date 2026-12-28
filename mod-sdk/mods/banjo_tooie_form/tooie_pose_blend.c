#include "tooie_pose_blend.h"

#include <math.h>
#include <string.h>

#include "tooie_bone_math.h"

#define BLEND_SECONDS 0.2f
#define LEVEL_DEGREES 1.0f

typedef struct PoseBlend {
    TooieBonePose from;
    TooieBonePose shown;
    int32_t modelId;
    int32_t source;
    float progress;
    bool hasShown;
} PoseBlend;

static PoseBlend sBlend = { .progress = 1.0f };

void TooiePoseBlend_Reset(void) {
    sBlend.hasShown = false;
    sBlend.progress = 1.0f;
}

static void BlendBone(const BtBoneTransform* from, float share, BtBoneTransform* to) {
    TooieBone_BlendQuaternions(from->rotation, to->rotation, share, to->rotation);
    for (int32_t axis = 0; axis < 3; axis++) {
        to->scale[axis] = from->scale[axis] + (to->scale[axis] - from->scale[axis]) * share;
        to->translation[axis] = from->translation[axis] + (to->translation[axis] - from->translation[axis]) * share;
    }
}

// libbt draws a pose it is given upright: a dive or a flight leaning the whole model is left alone.
static bool IsModelLevel(const BtBanjo* banjo) {
    BtModelTransform placement;

    return bt_banjo_get_model_transform(banjo, &placement) && fabsf(placement.rotation[0]) < LEVEL_DEGREES &&
           fabsf(placement.rotation[2]) < LEVEL_DEGREES;
}

static void NoteSource(int32_t source, int32_t modelId) {
    if (!sBlend.hasShown || modelId != sBlend.modelId) {
        sBlend.progress = 1.0f;
    } else if (source != sBlend.source) {
        sBlend.from = sBlend.shown;
        sBlend.progress = 0.0f;
    }
    sBlend.source = source;
    sBlend.modelId = modelId;
}

void TooiePoseBlend_Show(BtBanjo* banjo, int32_t source) {
    static BtPose sWorn;

    if (!bt_banjo_get_pose(banjo, &sWorn)) {
        sBlend.hasShown = false;
        return;
    }
    NoteSource(source, sWorn.modelId);
    TooieBone_ReadPose(&sWorn, &sBlend.shown);
    sBlend.hasShown = true;
    if (sBlend.progress >= 1.0f || !IsModelLevel(banjo)) {
        return;
    }
    sBlend.progress = fminf(sBlend.progress + Tooie_GetDeltaSeconds() / BLEND_SECONDS, 1.0f);

    const float eased = sBlend.progress * sBlend.progress * (3.0f - 2.0f * sBlend.progress);

    for (uint32_t index = 0; index < sBlend.shown.count; index++) {
        BlendBone(&sBlend.from.bones[index], eased, &sBlend.shown.bones[index]);
    }
    bt_banjo_play_bone_pose(banjo, sBlend.shown.bones, sBlend.shown.count);
}
