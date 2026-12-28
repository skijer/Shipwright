#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "pose.h"
#include "../decomp/include/core2/1EBA250.h"

/*
 * Bone overrides (core2 1EBA250): turns, stretches and shifts the game adds each frame to single bones of the drawn
 * player over its animation: the snowball's roll, the van's wheels, the submarine's propeller, Kazooie's torpedo spin.
 */
#define OVERRIDE_CAPACITY 16
#define DEGREES_TO_RADIANS 0.017453292f

typedef enum OverrideKind {
    OVERRIDE_ROTATION = 0,
    OVERRIDE_SCALE = 3,
} OverrideKind;

static Unkfunc_800E0960_1 listsByController[LIBBT_MAX_CONTROLLERS];
static Unkfunc_800E0960_2 entriesByController[LIBBT_MAX_CONTROLLERS][OVERRIDE_CAPACITY];

Unkfunc_800E0960_1* func_80092AD8(PlayerState* self)
{
    const BtBanjo* banjo = FindBanjo(self);
    if (banjo == NULL) {
        return NULL;
    }
    Unkfunc_800E0960_1* list = &listsByController[banjo->controllerIndex];
    list->unk0 = entriesByController[banjo->controllerIndex];
    list->unk6 = OVERRIDE_CAPACITY;
    return list;
}

/* The Breegull Blaster clears a list of its own that libbt does not allocate. */
void func_800E0ACC(Unkfunc_800E0960_1* list)
{
    if (list != NULL) {
        list->unk4 = 0;
    }
}

void func_800E0AF0(Unkfunc_800E0960_1* list, f32 weight)
{
    if (list != NULL) {
        list->unkC = weight;
    }
}

static void AddOverride(Unkfunc_800E0960_1* list, OverrideKind kind, u8 bone, f32 weight, const f32 value[3])
{
    if (list == NULL || list->unk4 >= list->unk6) {
        return;
    }
    Unkfunc_800E0960_2* entry = &list->unk0[list->unk4++];
    entry->unk0 = weight;
    memcpy(entry->unk4, value, sizeof(entry->unk4));
    entry->unk10 = bone;
    entry->unk11 = (u8)kind;
}

void func_800E0AFC(Unkfunc_800E0960_1* list, u8 bone, f32 weight, f32 pitch, f32 yaw, f32 roll)
{
    AddOverride(list, OVERRIDE_ROTATION, bone, weight, (f32[3]){ pitch, yaw, roll });
}

void func_800E0B8C(Unkfunc_800E0960_1* list, u8 bone, f32 weight, f32 x, f32 y, f32 z)
{
    AddOverride(list, OVERRIDE_SCALE, bone, weight, (f32[3]){ x, y, z });
}

/* func_800D952C: degrees about x, then y, then z. */
static void MakeQuaternion(const f32 degrees[3], f32 weight, f32 out[4])
{
    f32 sine[3];
    f32 cosine[3];
    for (s32 axis = 0; axis < 3; axis++) {
        f32 half = degrees[axis] * weight * 0.5f * DEGREES_TO_RADIANS;
        sine[axis] = sinf(half);
        cosine[axis] = cosf(half);
    }
    out[0] = sine[0] * cosine[1] * cosine[2] - cosine[0] * sine[1] * sine[2];
    out[1] = cosine[0] * sine[1] * cosine[2] + sine[0] * cosine[1] * sine[2];
    out[2] = cosine[0] * cosine[1] * sine[2] - sine[0] * sine[1] * cosine[2];
    out[3] = cosine[0] * cosine[1] * cosine[2] + sine[0] * sine[1] * sine[2];
}

/* func_800E0CB4 and func_800E0E94, for the positive weights the player's code uses. */
static void ApplyOverride(const Unkfunc_800E0960_2* entry, f32 weight, BoneTransform* bone)
{
    if (entry->unk11 == OVERRIDE_SCALE) {
        for (s32 axis = 0; axis < 3; axis++) {
            bone->scale[axis] *= 1.0f + (entry->unk4[axis] - 1.0f) * weight;
        }
        return;
    }
    f32 turn[4];
    MakeQuaternion(entry->unk4, weight, turn);
    MultiplyQuaternions(bone->rotation, bone->rotation, turn);
}

void ApplyBoneOverrides(PlayerState* player, BoneTransformList* bones)
{
    const Unkfunc_800E0960_1* list = func_80092AD8(player);
    for (s32 index = 0; list != NULL && index < list->unk4; index++) {
        const Unkfunc_800E0960_2* entry = &list->unk0[index];
        if (entry->unk10 < BONE_TRANSFORM_COUNT) {
            ApplyOverride(entry, entry->unk0 * list->unkC, &bones->bones[entry->unk10]);
        }
    }
}
