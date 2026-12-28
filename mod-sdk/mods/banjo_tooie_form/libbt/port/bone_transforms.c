#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pose.h"

/* Bone transform lists (core2 1EB93C0) and the quaternion slerp of 1EB2EF0. */
#define MAX_BONE_TRANSFORM_LISTS 256
#define SLERP_EPSILON 0.00001f
#define HALF_PI 1.5707963f

static BoneTransformList* lists[MAX_BONE_TRANSFORM_LISTS];

s32 AllocateBoneTransformList(void)
{
    for (s32 index = 0; index < MAX_BONE_TRANSFORM_LISTS; index++) {
        if (lists[index] != NULL) {
            continue;
        }
        lists[index] = malloc(sizeof(BoneTransformList));
        if (lists[index] == NULL) {
            return 0;
        }
        ResetBoneTransformList(lists[index]);
        return index + 1;
    }
    LogMessage(BT_LOG_ERROR, "bone transform lists exhausted (%d)", MAX_BONE_TRANSFORM_LISTS);
    return 0;
}

void FreeBoneTransformList(s32 handle)
{
    if (GetBoneTransformList(handle) == NULL) {
        return;
    }
    free(lists[handle - 1]);
    lists[handle - 1] = NULL;
}

BoneTransformList* GetBoneTransformList(s32 handle)
{
    if (handle <= 0 || handle > MAX_BONE_TRANSFORM_LISTS) {
        return NULL;
    }
    return lists[handle - 1];
}

/* func_800DFAD0 */
void ResetBoneTransformList(BoneTransformList* list)
{
    for (s32 bone = 0; bone < BONE_TRANSFORM_COUNT; bone++) {
        BoneTransform* transform = &list->bones[bone];
        memset(transform, 0, sizeof(*transform));
        transform->rotation[3] = 1.0f;
        transform->scale[0] = 1.0f;
        transform->scale[1] = 1.0f;
        transform->scale[2] = 1.0f;
    }
}

static bool AreQuaternionsEqual(const f32 a[4], const f32 b[4])
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

/* func_800D9888; near-opposite inputs rotate through a perpendicular quaternion and keep from's w. */
static void SlerpQuaternion(f32 out[4], const f32 from[4], const f32 to[4], f32 weight)
{
    f32 cosine = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3];
    if (1.0f + cosine <= SLERP_EPSILON) {
        f32 perpendicular[3] = { -from[1], from[0], -from[3] };
        f32 fromWeight = sinf((1.0f - weight) * HALF_PI);
        f32 toWeight = sinf(weight * HALF_PI);
        out[0] = perpendicular[0] * toWeight + fromWeight * from[0];
        out[1] = perpendicular[1] * toWeight + fromWeight * from[1];
        out[2] = perpendicular[2] * toWeight + fromWeight * from[2];
        out[3] = from[2];
        return;
    }
    f32 fromWeight = 1.0f - weight;
    f32 toWeight = weight;
    if (1.0f - cosine > SLERP_EPSILON) {
        f32 angle = acosf(cosine);
        f32 sine = sinf(angle);
        if (sine != 0.0f) {
            fromWeight = sinf((1.0f - weight) * angle) / sine;
            toWeight = sinf(weight * angle) / sine;
        }
    }
    for (s32 axis = 0; axis < 4; axis++) {
        out[axis] = to[axis] * toWeight + fromWeight * from[axis];
    }
}

/* func_800D9AD4: slerps along the shorter arc. */
static void SlerpQuaternionShortest(f32 out[4], const f32 from[4], const f32 to[4], f32 weight)
{
    f32 differenceLength = 0.0f;
    f32 sumLength = 0.0f;
    for (s32 axis = 0; axis < 4; axis++) {
        differenceLength += (from[axis] - to[axis]) * (from[axis] - to[axis]);
        sumLength += (from[axis] + to[axis]) * (from[axis] + to[axis]);
    }
    if (differenceLength <= sumLength) {
        SlerpQuaternion(out, from, to, weight);
        return;
    }
    f32 negated[4] = { -to[0], -to[1], -to[2], -to[3] };
    SlerpQuaternion(out, from, negated, weight);
}

static f32 Lerp(f32 from, f32 to, f32 weight)
{
    return (to - from) * weight + from;
}

/* func_800DFD64 */
void BlendBoneTransformLists(BoneTransformList* out, const BoneTransformList* from, const BoneTransformList* to, f32 weight)
{
    for (s32 bone = 0; bone < BONE_TRANSFORM_COUNT; bone++) {
        BoneTransform* result = &out->bones[bone];
        const BoneTransform* start = &from->bones[bone];
        const BoneTransform* end = &to->bones[bone];
        f32 rotation[4];
        if (AreQuaternionsEqual(start->rotation, end->rotation)) {
            memcpy(rotation, start->rotation, sizeof(rotation));
        } else {
            SlerpQuaternionShortest(rotation, start->rotation, end->rotation, weight);
        }
        memcpy(result->rotation, rotation, sizeof(rotation));
        for (s32 axis = 0; axis < 3; axis++) {
            result->scale[axis] = Lerp(start->scale[axis], end->scale[axis], weight);
            result->translation[axis] = Lerp(start->translation[axis], end->translation[axis], weight);
        }
    }
}

static BoneTransform* FindBoneTransform(s32 handle, s32 bone)
{
    BoneTransformList* list = GetBoneTransformList(handle);
    if (list == NULL || bone < 0 || bone >= BONE_TRANSFORM_COUNT) {
        return NULL;
    }
    return &list->bones[bone];
}

void func_800DFC20(s32 handle, s32 bone, f32 translation[3])
{
    BoneTransform* transform = FindBoneTransform(handle, bone);
    if (transform == NULL) {
        translation[0] = 0.0f;
        translation[1] = 0.0f;
        translation[2] = 0.0f;
        return;
    }
    memcpy(translation, transform->translation, sizeof(transform->translation));
}

void func_800DFFA0(s32 handle, s32 bone, f32 translation[3])
{
    BoneTransform* transform = FindBoneTransform(handle, bone);
    if (transform != NULL) {
        memcpy(transform->translation, translation, sizeof(transform->translation));
    }
}

void func_800DFF64(s32 handle, s32 bone, f32 scale[3])
{
    BoneTransform* transform = FindBoneTransform(handle, bone);
    if (transform != NULL) {
        memcpy(transform->scale, scale, sizeof(transform->scale));
    }
}
