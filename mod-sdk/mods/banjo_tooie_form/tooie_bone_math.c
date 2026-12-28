#include "tooie_bone_math.h"

#include <assert.h>
#include <math.h>
#include <string.h>

#define MIN_ARC_SHARE 0.0001f

const TooieBoneFrame kTooieRootFrame = {
    { 0.0f, 0.0f, 0.0f, 1.0f }, { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, { 0, 0, 0 }, 1.0f
};

void TooieBone_MultiplyQuaternions(const float left[4], const float right[4], float out[4]) {
    const float product[4] = {
        left[3] * right[0] + left[0] * right[3] + left[1] * right[2] - left[2] * right[1],
        left[3] * right[1] - left[0] * right[2] + left[1] * right[3] + left[2] * right[0],
        left[3] * right[2] + left[0] * right[1] - left[1] * right[0] + left[2] * right[3],
        left[3] * right[3] - left[0] * right[0] - left[1] * right[1] - left[2] * right[2],
    };

    memcpy(out, product, sizeof(product));
}

void TooieBone_QuaternionToRotation(const float q[4], float out[3][3]) {
    const float x = q[0];
    const float y = q[1];
    const float z = q[2];
    const float w = q[3];

    out[0][0] = 1.0f - 2.0f * (y * y + z * z);
    out[0][1] = 2.0f * (x * y - w * z);
    out[0][2] = 2.0f * (x * z + w * y);
    out[1][0] = 2.0f * (x * y + w * z);
    out[1][1] = 1.0f - 2.0f * (x * x + z * z);
    out[1][2] = 2.0f * (y * z - w * x);
    out[2][0] = 2.0f * (x * z - w * y);
    out[2][1] = 2.0f * (y * z + w * x);
    out[2][2] = 1.0f - 2.0f * (x * x + y * y);
}

void TooieBone_RotationToQuaternion(const float m[3][3], float out[4]) {
    const float trace = m[0][0] + m[1][1] + m[2][2];

    if (trace > 0.0f) {
        const float s = sqrtf(trace + 1.0f) * 2.0f;

        out[0] = (m[2][1] - m[1][2]) / s;
        out[1] = (m[0][2] - m[2][0]) / s;
        out[2] = (m[1][0] - m[0][1]) / s;
        out[3] = 0.25f * s;
    } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
        const float s = sqrtf(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;

        out[0] = 0.25f * s;
        out[1] = (m[0][1] + m[1][0]) / s;
        out[2] = (m[0][2] + m[2][0]) / s;
        out[3] = (m[2][1] - m[1][2]) / s;
    } else if (m[1][1] > m[2][2]) {
        const float s = sqrtf(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;

        out[0] = (m[0][1] + m[1][0]) / s;
        out[1] = 0.25f * s;
        out[2] = (m[1][2] + m[2][1]) / s;
        out[3] = (m[0][2] - m[2][0]) / s;
    } else {
        const float s = sqrtf(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;

        out[0] = (m[0][2] + m[2][0]) / s;
        out[1] = (m[1][2] + m[2][1]) / s;
        out[2] = 0.25f * s;
        out[3] = (m[1][0] - m[0][1]) / s;
    }
}

void TooieBone_Rotate(const float rotation[3][3], const float point[3], float out[3]) {
    for (int32_t row = 0; row < 3; row++) {
        out[row] = rotation[row][0] * point[0] + rotation[row][1] * point[1] + rotation[row][2] * point[2];
    }
}

void TooieBone_RotateBack(const float rotation[3][3], const float point[3], float out[3]) {
    for (int32_t row = 0; row < 3; row++) {
        out[row] = rotation[0][row] * point[0] + rotation[1][row] * point[1] + rotation[2][row] * point[2];
    }
}

void TooieBone_PlaceJoint(const TooieBoneFrame* parent, const float pivot[3], float out[3]) {
    TooieBone_Rotate(parent->rotation, pivot, out);
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] += parent->origin[axis];
    }
}

void TooieBone_SetFrame(TooieBoneFrame* frame, const float quaternion[4], const float joint[3], const float pivot[3]) {
    float turnedPivot[3];

    frame->scale = 1.0f;
    memcpy(frame->quaternion, quaternion, sizeof(frame->quaternion));
    TooieBone_QuaternionToRotation(quaternion, frame->rotation);
    TooieBone_Rotate(frame->rotation, pivot, turnedPivot);
    for (int32_t axis = 0; axis < 3; axis++) {
        frame->origin[axis] = joint[axis] - turnedPivot[axis];
    }
}

void TooieBone_InvertQuaternion(const float quaternion[4], float out[4]) {
    out[0] = -quaternion[0];
    out[1] = -quaternion[1];
    out[2] = -quaternion[2];
    out[3] = quaternion[3];
}

// Writes the bone's channels that turn it to worldTurn and put its joint at joint, and its frame for its children.
void TooieBone_WriteLocal(const TooieBoneFrame* parent, const BtBone* bone, const float worldTurn[4],
                          const float joint[3], float skeletonScale, BtBoneTransform* out, TooieBoneFrame* outFrame) {
    float inverseParent[4];
    float fromParent[3];

    *out = (BtBoneTransform){ bone->boneId, { 0.0f, 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0 } };
    TooieBone_InvertQuaternion(parent->quaternion, inverseParent);
    TooieBone_MultiplyQuaternions(inverseParent, worldTurn, out->rotation);
    for (int32_t axis = 0; axis < 3; axis++) {
        fromParent[axis] = joint[axis] - parent->origin[axis];
    }
    TooieBone_RotateBack(parent->rotation, fromParent, out->translation);
    for (int32_t axis = 0; axis < 3; axis++) {
        out->translation[axis] = (out->translation[axis] - bone->pivot[axis]) / skeletonScale;
    }
    TooieBone_SetFrame(outFrame, worldTurn, joint, bone->pivot);
}

void TooieBone_ReadPoseJoint(const BtBone* bone, float out[3]) {
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = bone->matrix[axis] * bone->pivot[0] + bone->matrix[4 + axis] * bone->pivot[1] +
                    bone->matrix[8 + axis] * bone->pivot[2] + bone->matrix[12 + axis];
    }
}

// A pose's matrices hold each axis as a row, scaled; the frame keeps the turn apart from the mean scale.
void TooieBone_ReadPoseFrame(const BtBone* bone, TooieBoneFrame* out) {
    out->scale = 0.0f;
    for (int32_t column = 0; column < 3; column++) {
        const float* axis = &bone->matrix[column * 4];
        const float length = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        const float inverse = (length > 0.0f) ? 1.0f / length : 0.0f;

        out->scale += length / 3.0f;
        for (int32_t row = 0; row < 3; row++) {
            out->rotation[row][column] = axis[row] * inverse;
        }
    }
    TooieBone_RotationToQuaternion(out->rotation, out->quaternion);
    memcpy(out->origin, &bone->matrix[12], sizeof(out->origin));
}

static void NormalizeQuaternion(float q[4]) {
    const float length = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);

    for (int32_t index = 0; index < 4; index++) {
        q[index] /= length;
    }
}

void TooieBone_BlendQuaternions(const float from[4], const float to[4], float share, float out[4]) {
    const float dot = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
    const float sign = (dot < 0.0f) ? -1.0f : 1.0f;

    for (int32_t index = 0; index < 4; index++) {
        out[index] = from[index] * (1.0f - share) + to[index] * sign * share;
    }
    NormalizeQuaternion(out);
}

void TooieBone_MakeArc(const float from[3], const float to[3], float out[4]) {
    const float dot = from[0] * to[0] + from[1] * to[1] + from[2] * to[2];
    const float lengths = sqrtf((from[0] * from[0] + from[1] * from[1] + from[2] * from[2]) *
                                (to[0] * to[0] + to[1] * to[1] + to[2] * to[2]));

    out[0] = from[1] * to[2] - from[2] * to[1];
    out[1] = from[2] * to[0] - from[0] * to[2];
    out[2] = from[0] * to[1] - from[1] * to[0];
    out[3] = lengths + dot;
    // Opposite directions leave the axis undefined: any turn is as short, none is applied.
    if (out[3] <= lengths * MIN_ARC_SHARE) {
        memcpy(out, kTooieRootFrame.quaternion, sizeof(kTooieRootFrame.quaternion));
        return;
    }
    NormalizeQuaternion(out);
}

void TooieBone_ReadPose(const BtPose* worn, TooieBonePose* out) {
    TooieBoneFrame frames[BT_MAX_BONES];

    out->count = worn->boneCount;
    for (uint32_t index = 0; index < worn->boneCount; index++) {
        const BtBone* bone = &worn->bones[index];
        const TooieBoneFrame* parent = (bone->parentIndex >= 0) ? &frames[bone->parentIndex] : &kTooieRootFrame;
        TooieBoneFrame written;
        float joint[3];

        assert(bone->parentIndex < (int32_t)index);
        TooieBone_ReadPoseFrame(bone, &frames[index]);
        TooieBone_ReadPoseJoint(bone, joint);
        TooieBone_WriteLocal(parent, bone, frames[index].quaternion, joint, worn->skeletonScale, &out->bones[index],
                             &written);
        for (int32_t axis = 0; axis < 3; axis++) {
            out->bones[index].scale[axis] = (parent->scale > 0.0f) ? frames[index].scale / parent->scale : 0.0f;
        }
    }
}
