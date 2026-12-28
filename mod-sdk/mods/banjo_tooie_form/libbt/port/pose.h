#ifndef LIBBT_POSE_H
#define LIBBT_POSE_H

/* Skeletal pose data: bone transform lists (core2 1EB93C0), animation sampling (1EB9940) and skeletons. */
#include "port.h"

/* func_800DFD10 allocates every list with 0x6D entries; animation files address them by bone id. */
#define BONE_TRANSFORM_COUNT 0x6D

typedef struct BoneTransform {
    f32 rotation[4];
    f32 scale[3];
    f32 translation[3];
} BoneTransform;

typedef struct BoneTransformList {
    BoneTransform bones[BONE_TRANSFORM_COUNT];
} BoneTransformList;

/* Lists are passed to decomp code as small integer handles so they survive its s32 parameters. */
s32 AllocateBoneTransformList(void);
void FreeBoneTransformList(s32 handle);
BoneTransformList* GetBoneTransformList(s32 handle);
void ResetBoneTransformList(BoneTransformList* list);
void BlendBoneTransformLists(BoneTransformList* out, const BoneTransformList* from, const BoneTransformList* to, f32 weight);

/* out may be parent or local. */
void MultiplyQuaternions(f32 out[4], const f32 parent[4], const f32 local[4]);
/* Adds what the game turned and stretched this frame on single bones of the player to its animated bones. */
void ApplyBoneOverrides(PlayerState* player, BoneTransformList* bones);

void SampleAnimation(const u8* animation, f32 progress, bool isLooping, BoneTransformList* out);

void EvaluatePlayerPose(PlayerState* player);
bool GetPlayerPose(PlayerState* player, BtPose* outPose);

/* BtModelTransform.matrix from its rotation, pivot, offset and scale; then the host's body scale about the feet. */
void ComposeModelMatrix(BtModelTransform* transform);
void ScaleAboutFeet(BtModelTransform* transform, f32 bodyScale);

#endif
