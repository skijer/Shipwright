#include "bk_retarget.h"

#include <assert.h>
#include <math.h>
#include <string.h>

#include "tooie_bone_math.h"

// Banjo-Tooie units two pivots may differ by and still be the same joint (ids alone mean other bones in other models).
#define PIVOT_MATCH_TOLERANCE 3.0f
#define SAME_PIVOT_TOLERANCE 0.01f
#define NOT_FOUND (-1)

static float Distance(const float a[3], const float b[3]) {
    const float x = a[0] - b[0];
    const float y = a[1] - b[1];
    const float z = a[2] - b[2];

    return sqrtf(x * x + y * y + z * z);
}

static int32_t FindModelBone(const BkModel* model, int32_t boneId) {
    for (uint16_t index = 0; index < model->boneCount; index++) {
        if (BkModel_GetBone(model, index).boneId == boneId) {
            return index;
        }
    }
    return NOT_FOUND;
}

static bool HasSkeletonBone(const BtPose* skeleton, int32_t boneId) {
    for (uint32_t index = 0; index < skeleton->boneCount; index++) {
        if (skeleton->bones[index].boneId == boneId) {
            return true;
        }
    }
    return false;
}

// Banjo-Kazooie doubles some joints (a child bone on the same pivot) where Banjo-Tooie keeps one: the skin hangs on
// the innermost of them.
static int32_t FindInnermostTwin(const BkModel* model, int32_t index, const BtPose* skeleton) {
    const BkBone outer = BkModel_GetBone(model, (uint16_t)index);

    for (uint16_t child = 0; child < model->boneCount; child++) {
        const BkBone bone = BkModel_GetBone(model, child);

        if (bone.parentIndex == index && Distance(bone.pivot, outer.pivot) < SAME_PIVOT_TOLERANCE &&
            !HasSkeletonBone(skeleton, bone.boneId)) {
            return FindInnermostTwin(model, child, skeleton);
        }
    }
    return index;
}

// The column-vector rotation of a row-vector matrix, its scale divided out; returns the mean scale.
static float ReadRotation(const BkMatrix matrix, float out[3][3]) {
    float scale = 0.0f;

    for (int32_t column = 0; column < 3; column++) {
        const float* axis = matrix[column];
        const float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        const float inverse = (length > 0.0f) ? 1.0f / length : 0.0f;

        scale += length / 3.0f;
        for (int32_t row = 0; row < 3; row++) {
            out[row][column] = axis[row] * inverse;
        }
    }
    return scale;
}

// Where the model's bone `index` sits now and how it is turned, in Banjo-Tooie units.
static void ReadModelJoint(const BkModel* model, const BkMatrix* posedBones, int32_t index, float scale,
                           float outJoint[3]) {
    const BkBone bone = BkModel_GetBone(model, (uint16_t)index);
    const float* pivot = bone.pivot;
    const BkMatrix* matrix = &posedBones[index];

    for (int32_t axis = 0; axis < 3; axis++) {
        outJoint[axis] = (pivot[0] * (*matrix)[0][axis] + pivot[1] * (*matrix)[1][axis] +
                          pivot[2] * (*matrix)[2][axis] + (*matrix)[3][axis]) *
                         scale;
    }
}

static int32_t FindMatchingModelBone(const BkModel* model, const BtBone* bone, float scale) {
    const int32_t index = FindModelBone(model, bone->boneId);

    if (index == NOT_FOUND) {
        return NOT_FOUND;
    }

    const BkBone modelBone = BkModel_GetBone(model, (uint16_t)index);
    const float scaledPivot[3] = { modelBone.pivot[0] * scale, modelBone.pivot[1] * scale, modelBone.pivot[2] * scale };

    return (Distance(scaledPivot, bone->pivot) < PIVOT_MATCH_TOLERANCE) ? index : NOT_FOUND;
}

float BkRetarget_GetUnitScale(const BkModel* model, const BtPose* skeleton) {
    return (model->boneScale > 0.0f) ? skeleton->skeletonScale / model->boneScale : 1.0f;
}

// Assumes skeleton lists parents before their children, as the game's skeletons do.
uint32_t BkRetarget_Solve(const BkModel* model, const BkMatrix* posedBones, const BtPose* skeleton,
                          BtBoneTransform* out) {
    const float scale = BkRetarget_GetUnitScale(model, skeleton);
    TooieBoneFrame frames[BT_MAX_BONES];

    assert(skeleton->boneCount <= BT_MAX_BONES);
    for (uint32_t index = 0; index < skeleton->boneCount; index++) {
        const BtBone* bone = &skeleton->bones[index];
        const TooieBoneFrame* parent = (bone->parentIndex >= 0) ? &frames[bone->parentIndex] : &kTooieRootFrame;
        const int32_t match = FindMatchingModelBone(model, bone, scale);
        float joint[3];

        assert(bone->parentIndex < (int32_t)index);
        if (match == NOT_FOUND) {
            TooieBone_PlaceJoint(parent, bone->pivot, joint);
            TooieBone_WriteLocal(parent, bone, parent->quaternion, joint, skeleton->skeletonScale, &out[index],
                                 &frames[index]);
            frames[index].scale = parent->scale;
            continue;
        }

        float rotation[3][3];
        float worldTurn[4];
        const float modelScale = ReadRotation(posedBones[FindInnermostTwin(model, match, skeleton)], rotation);

        TooieBone_RotationToQuaternion(rotation, worldTurn);
        ReadModelJoint(model, posedBones, match, scale, joint);
        TooieBone_WriteLocal(parent, bone, worldTurn, joint, skeleton->skeletonScale, &out[index], &frames[index]);
        frames[index].scale = modelScale;
        for (int32_t axis = 0; axis < 3; axis++) {
            out[index].scale[axis] = (parent->scale > 0.0f) ? modelScale / parent->scale : 0.0f;
        }
    }
    return skeleton->boneCount;
}

// The model bone's turn from the reference pose to the posed one, in model space.
static void ReadTurnSinceReference(const BkDeltaRetarget* source, int16_t modelBoneId, float out[4]) {
    const int32_t index = FindModelBone(source->model, modelBoneId);
    float posedRotation[3][3];
    float referenceRotation[3][3];
    float posed[4];
    float reference[4];
    float inverseReference[4];

    if (index == NOT_FOUND) {
        memcpy(out, kTooieRootFrame.quaternion, sizeof(kTooieRootFrame.quaternion));
        return;
    }
    ReadRotation(source->posedBones[index], posedRotation);
    ReadRotation(source->referenceBones[index], referenceRotation);
    TooieBone_RotationToQuaternion(posedRotation, posed);
    TooieBone_RotationToQuaternion(referenceRotation, reference);
    TooieBone_InvertQuaternion(reference, inverseReference);
    TooieBone_MultiplyQuaternions(posed, inverseReference, out);
}

static const BkBonePair* FindPair(const BkDeltaRetarget* source, int32_t skeletonBoneId) {
    for (uint32_t index = 0; index < source->pairCount; index++) {
        if (source->pairs[index].skeletonBoneId == skeletonBoneId) {
            return &source->pairs[index];
        }
    }
    return NULL;
}

uint32_t BkRetarget_SolveDeltas(const BkDeltaRetarget* source, const BtPose* basePose, BtBoneTransform* out) {
    TooieBoneFrame base[BT_MAX_BONES];
    TooieBoneFrame frames[BT_MAX_BONES];

    assert(basePose->boneCount <= BT_MAX_BONES);
    for (uint32_t index = 0; index < basePose->boneCount; index++) {
        const BtBone* bone = &basePose->bones[index];
        const bool hasParent = bone->parentIndex >= 0;
        const TooieBoneFrame* parent = hasParent ? &frames[bone->parentIndex] : &kTooieRootFrame;
        const TooieBoneFrame* baseParent = hasParent ? &base[bone->parentIndex] : &kTooieRootFrame;
        const BkBonePair* pair = FindPair(source, bone->boneId);
        float baseJoint[3];
        float fromBaseParent[3];
        float inBaseParent[3];
        float joint[3];
        float turnFromParent[4];
        float inverseBaseParent[4];
        float worldTurn[4];

        assert(bone->parentIndex < (int32_t)index);
        TooieBone_ReadPoseFrame(bone, &base[index]);
        TooieBone_ReadPoseJoint(bone, baseJoint);
        for (int32_t axis = 0; axis < 3; axis++) {
            fromBaseParent[axis] = baseJoint[axis] - baseParent->origin[axis];
        }
        TooieBone_RotateBack(baseParent->rotation, fromBaseParent, inBaseParent);
        TooieBone_PlaceJoint(parent, inBaseParent, joint);
        if (pair != NULL) {
            float turn[4];

            ReadTurnSinceReference(source, pair->modelBoneId, turn);
            TooieBone_MultiplyQuaternions(turn, base[index].quaternion, worldTurn);
        } else {
            TooieBone_InvertQuaternion(baseParent->quaternion, inverseBaseParent);
            TooieBone_MultiplyQuaternions(inverseBaseParent, base[index].quaternion, turnFromParent);
            TooieBone_MultiplyQuaternions(parent->quaternion, turnFromParent, worldTurn);
        }
        TooieBone_WriteLocal(parent, bone, worldTurn, joint, basePose->skeletonScale, &out[index], &frames[index]);
    }
    return basePose->boneCount;
}
