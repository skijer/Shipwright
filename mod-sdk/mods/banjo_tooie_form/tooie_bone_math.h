// Quaternions (x, y, z, w) and bone frames in a Banjo-Tooie model's space, shared by the retargets.
#ifndef TOOIE_BONE_MATH_H
#define TOOIE_BONE_MATH_H

#include "libbt.h"

// A bone's frame in model space: x lands at rotation * x + origin.
typedef struct TooieBoneFrame {
    float quaternion[4];
    float rotation[3][3];
    float origin[3];
    float scale;
} TooieBoneFrame;

typedef struct TooieBonePose {
    BtBoneTransform bones[BT_MAX_BONES];
    uint32_t count;
} TooieBonePose;

extern const TooieBoneFrame kTooieRootFrame;

void TooieBone_MultiplyQuaternions(const float left[4], const float right[4], float out[4]);
void TooieBone_InvertQuaternion(const float quaternion[4], float out[4]);
void TooieBone_QuaternionToRotation(const float q[4], float out[3][3]);
void TooieBone_RotationToQuaternion(const float m[3][3], float out[4]);
// The shorter way round from one turn to the other, share 0 to 1.
void TooieBone_BlendQuaternions(const float from[4], const float to[4], float share, float out[4]);
// The shortest turn taking direction `from` onto direction `to`; neither needs unit length.
void TooieBone_MakeArc(const float from[3], const float to[3], float out[4]);
void TooieBone_Rotate(const float rotation[3][3], const float point[3], float out[3]);
void TooieBone_RotateBack(const float rotation[3][3], const float point[3], float out[3]);
void TooieBone_PlaceJoint(const TooieBoneFrame* parent, const float pivot[3], float out[3]);
void TooieBone_SetFrame(TooieBoneFrame* frame, const float quaternion[4], const float joint[3], const float pivot[3]);
void TooieBone_WriteLocal(const TooieBoneFrame* parent, const BtBone* bone, const float worldTurn[4],
                          const float joint[3], float skeletonScale, BtBoneTransform* out, TooieBoneFrame* outFrame);
void TooieBone_ReadPoseFrame(const BtBone* bone, TooieBoneFrame* out);
void TooieBone_ReadPoseJoint(const BtBone* bone, float out[3]);
// What a model wears now, as the channels bt_banjo_play_bone_pose takes.
void TooieBone_ReadPose(const BtPose* worn, TooieBonePose* out);

#endif
