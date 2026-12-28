#include "generated/entrypoints.h"
#undef _babackpack_entrypoint_3
#define babackpack_entrypoint_3 babackpack_entrypoint_3_shared

#include <stddef.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pose.h"
#include "../bk/bk.h"
#include "assets.h"
#include "../decomp/include/ba/anim.h"
#include "../decomp/include/ba/yaw.h"
#include "../decomp/include/core2/1E78170.h"
#include "../decomp/include/core2/1EC3810.h"
#include "../decomp/include/core2/1E79FD0.h"
#include "model.h"
#include "fx.h"
#include "../decomp/include/ba/backpack.h"

void* func_80092B04(PlayerState* self, s32 isReleased);
void func_8009216C(PlayerState* self, f32 position[3], f32 rotation[3]);
void player_getCoords(PlayerState* self, f32* position);

/*
 * Player model and skeleton access (core2 1E6B900, 1E8BFE0, db/skeleton) and the bone matrix builder
 * of 1E88110 (func_800AE820). Model assets are big-endian: magic 0xB, skeleton offset at 0x18.
 * Skeleton: f32 scale, s16 count, pad, then { f32 pivot[3], s16 boneId, s16 parentIndex } per bone.
 */
#define MODEL_MAGIC 0xB
#define MODEL_SKELETON_OFFSET 0x18
#define SKELETON_HEADER_SIZE 8
#define SKELETON_BONE_SIZE 0x10
#define BANJO_KAZOOIE_MODEL 0x607
#define MAP_NONE (-1)
#define GLOWBO_MODEL 0x766
#define BLASTER_HANDS_MODEL 0x982
#define BLASTER_HANDS_PALETTE 0xC3A
#define DRAGON_BLASTER_HANDS_MODEL 0x725
#define GLOWBO_EYES_SELECTOR 1

typedef struct SkeletonBone {
    f32 pivot[3];
    s32 boneId;
    s32 parentIndex;
} SkeletonBone;

typedef struct WorldBoneRotation {
    f32 rotation[4];
    f32 scale[3];
} WorldBoneRotation;

/* D_80117DF0: maps that dress Banjo in model variant 1; every other map uses variant 0. */
static const s16 mapsWithBanjoVariant1[] = { 0xB8, 0xD6, 0x1A7, 0x1A8, 0x1A9, 0x112, 0x127, 0x128, 0x136, MAP_NONE };

/* D_80117DD8: { Banjo-Kazooie, Banjo with Dragon Kazooie } per variant. */
static const s16 banjoKazooieModels[2][2] = { { 0x62A, 0x838 }, { 0x62B, 0x839 } };

/* func_80093FD4 and func_80093F30: model 0x607 stands for the Banjo-Kazooie model of the current map. */
static s32 ResolveBanjoKazooieModel(void)
{
    s32 map = (s32)map_getCurrent();
    s32 variant = 0;
    for (const s16* entry = mapsWithBanjoVariant1; *entry != MAP_NONE; entry++) {
        if (*entry == map) {
            variant = 1;
            break;
        }
    }
    return banjoKazooieModels[variant][bs_getDragonKazooieState() != 0 ? 1 : 0];
}

/*
 * The ROM caches the resolved model in an unk50 field past the declared struct and takes a second
 * "release" argument for its model cache; both are unnecessary here.
 */
void* func_80093F7C(PlayerState* self)
{
    return asset_load(ResolveBanjoKazooieModel());
}

void func_800DBFD8(UNKfunc_800DBEB0_ARG0* vectors);

/*
 * func_80092A1C, the model teardown, ported as far as libbt allocates: the vector list func_80092898 made.
 * The bone matrices and the backpack's model belong to the renderer libbt does not run.
 */
void func_80092A1C(PlayerState* self)
{
    func_800DBFD8(self->unk50->unk4);
    self->unk50->unk4 = NULL;
}

/* Non-matching subset: records the model id; renderer and model-cache registration are not ported. */
void func_80092EC8(PlayerState* self, s32 modelId)
{
    if (modelId == self->unk50->unkC) {
        return;
    }
    self->unk50->unkC = (s16)modelId;
}

/* func_800A0C44: Kazooie rides in the backpack with folded wings and open eyes. */
void func_800A0C44(PlayerState* self)
{
    func_800A0CF4(self, 0);
    func_800A0CE8(self, 0);
    func_800A0CDC(self, 0);
    func_800A0D74(self, 0.0f);
    func_800A0D84(self, 0.0f);
    func_800A0DB8(self, 1);
    func_800A0DD0(self, 0);
    func_800A0CD0(self, 1);
    func_800A0DC4(self, 0);
}

static s32 MapEyelidToSelector(f32 closedness, f32 frameCount)
{
    return (s32)ml_mapNormal_f(closedness, 1.0f, frameCount);
}

static void SelectBanjoKazooieParts(const BaUnknown138* parts)
{
    if (parts->unk17 == 0) {
        func_800DF744(9, parts->unk10);
        func_800DF744(0xF, parts->unk10);
        func_800DF744(0xA, parts->unkE);
        func_800DF744(0x10, parts->unkE);
        func_800DF744(0xB, parts->unkD);
        func_800DF744(0x11, parts->unkD);
        func_800DF744(0x22, parts->unkF);
        func_800DF744(0x26, parts->unkF);
        func_800DF744(0x23, parts->unkF);
        func_800DF744(0x27, parts->unkF);
        func_800DF744(0x2A, parts->unk11 + 1);
        func_800DF744(0x2E, parts->unk11 + 1);
        func_800DF744(0x2B, parts->unk11 + 1);
        func_800DF744(0x2F, parts->unk11 + 1);
    }
    func_800DF744(3, parts->unk12);
    func_800DF744(4, parts->unk12);
    func_800DF744(7, parts->unk12);
    func_800DF744(0x12, parts->unk12);
    func_800DF744(0x35, MapEyelidToSelector(parts->unk0, 8.0f));
    func_800DF744(0x39, MapEyelidToSelector(parts->unk0, 8.0f));
    func_800DF744(0x34, MapEyelidToSelector(parts->unk4, 8.0f));
    func_800DF744(0x38, MapEyelidToSelector(parts->unk4, 8.0f));
}

static void SelectKazooieParts(const BaUnknown138* parts)
{
    func_800DF744(3, parts->unk15 != 0 ? 2 : 1);
    func_800DF744(6, parts->unkF);
    func_800DF744(7, parts->unkF);
    func_800DF744(4, parts->unk11 + 1);
    func_800DF744(5, parts->unk11 + 1);
    func_800DF744(0x33, MapEyelidToSelector(parts->unk0, 5.0f));
    func_800DF744(0x32, MapEyelidToSelector(parts->unk4, 5.0f));
}

static void SelectEyes(const BaUnknown138* parts, f32 frameCount)
{
    func_800DF744(0x33, MapEyelidToSelector(parts->unk0, frameCount));
    func_800DF744(0x32, MapEyelidToSelector(parts->unk4, frameCount));
}

/* D_80119250 and D_80119254, indexed by func_800A940C's vehicle state. */
static const u8 vehicleWheelSelections[] = { 2, 1, 4, 3 };
static const u8 vehicleBodySelections[] = { 3, 2, 1, 4 };

static u8 SelectByVehicleState(const u8* selections, s32 state)
{
    return (state >= 0 && state < 4) ? selections[state] : 0;
}

static const BtBanjo* FindPosedBanjo(const PlayerState* player);

/* Selector 9 holds Kazooie's body, 0xA/0x10 and 0xB/0x11 her wings, as func_800A0D14, CE8 and CDC show them. */
static void ShowOrHidePosedKazooie(const PlayerState* self)
{
    static const s32 kazooieSelectors[] = { 9, 0xF, 0xA, 0x10, 0xB, 0x11 };
    const BtBanjo* posed = FindPosedBanjo(self);
    if (posed == NULL || !posed->isPoseKazooieSet) {
        return;
    }
    for (size_t index = 0; index < sizeof(kazooieSelectors) / sizeof(kazooieSelectors[0]); index++) {
        func_800DF744(kazooieSelectors[index], posed->isPoseKazooieOut);
    }
}

/* func_800A0714: sets the geo selectors of the player's model before it is drawn. */
void func_800A0714(PlayerState* self, s32 modelId)
{
    const BaUnknown138* parts = self->unk138;
    func_800DF3E0();
    switch (modelId) {
        case 0x607:
        case 0x608:
        case 0x61F:
        case 0x992:
            SelectBanjoKazooieParts(parts);
            ShowOrHidePosedKazooie(self);
            return;
        case 0x61C:
        case 0x83A:
        case 0x993:
            SelectKazooieParts(parts);
            return;
        case 0x665:
            func_800DF744(4, parts->unk13);
            func_800DF744(5, parts->unk14);
            func_800DF744(1, MapEyelidToSelector(parts->unk4, 4.0f));
            return;
        case 0x60D:
            func_800DF744(1, MapEyelidToSelector(parts->unk0, 4.0f));
            func_800DF744(2, MapEyelidToSelector(parts->unk4, 4.0f));
            return;
        case 0x609:
            SelectEyes(parts, 4.0f);
            return;
        case 0x60B:
        case 0x60C:
        case 0x623:
        case 0x624:
        case 0x626:
        case 0x998:
            SelectEyes(parts, 5.0f);
            return;
        case 0x988: {
            u8 selection = SelectByVehicleState(vehicleWheelSelections, func_800A940C(self->unk184));
            func_800DF744(5, selection);
            func_800DF744(4, selection);
            func_800DF744(3, parts->unk16);
            return;
        }
        case 0x98D:
            func_800DF744(4, SelectByVehicleState(vehicleBodySelections, func_800A940C(self->unk184)));
            return;
        case 0x984:
        case 0x986:
            func_800DF744(1, parts->unk16);
            return;
        default:
            return;
    }
}

static bool IsModel(const u8* asset)
{
    return asset != NULL && ReadBigEndian32(asset) == MODEL_MAGIC;
}

void* func_800B27E0(void* model)
{
    const u8* bytes = model;
    if (!IsModel(bytes)) {
        return NULL;
    }
    u32 skeletonOffset = ReadBigEndian32(bytes + MODEL_SKELETON_OFFSET);
    return skeletonOffset == 0 ? NULL : (void*)(bytes + skeletonOffset);
}

f32 _dbskeleton_entrypoint_1(void* skeleton)
{
    if (skeleton == NULL) {
        return 1.0f;
    }
    return ReadBigEndianFloat(skeleton);
}

static void UpdateModelVectors(PlayerState* player);

/* The draw step (func_80092444) evaluates the pose after the update; root motion reads it next frame. */
void EvaluatePlayerPose(PlayerState* player)
{
    if (!AreRomAssetsLoaded()) {
        return;
    }
    func_8008CA98(player);
    UpdateModelVectors(player);
}

static SkeletonBone ReadSkeletonBone(const u8* skeleton, s32 index)
{
    const u8* entry = skeleton + SKELETON_HEADER_SIZE + (size_t)index * SKELETON_BONE_SIZE;
    SkeletonBone bone;
    for (s32 axis = 0; axis < 3; axis++) {
        bone.pivot[axis] = ReadBigEndianFloat(entry + axis * 4);
    }
    bone.boneId = ReadBigEndian16(entry + 12);
    bone.parentIndex = (s16)ReadBigEndian16(entry + 14);
    return bone;
}

void MultiplyQuaternions(f32 out[4], const f32 parent[4], const f32 local[4])
{
    f32 x = parent[0] * local[3] + parent[1] * local[2] - parent[2] * local[1] + parent[3] * local[0];
    f32 y = parent[1] * local[3] - parent[0] * local[2] + parent[2] * local[0] + parent[3] * local[1];
    f32 z = parent[0] * local[1] - parent[1] * local[0] + parent[2] * local[3] + parent[3] * local[2];
    f32 w = parent[3] * local[3] - (parent[0] * local[0] + parent[1] * local[1] + parent[2] * local[2]);
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = w;
}

static const BoneTransform* FindAnimatedBone(const BoneTransformList* list, s32 boneId)
{
    static const BoneTransform identity = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f } };
    if (boneId < 0 || boneId >= BONE_TRANSFORM_COUNT) {
        return &identity;
    }
    return &list->bones[boneId];
}

/* func_800AE8A8: rotations compose as quaternions, scales multiply per axis without rotating. */
static void AccumulateRotations(const SkeletonBone* bones, s32 count, const BoneTransformList* list, WorldBoneRotation* world)
{
    for (s32 index = 0; index < count; index++) {
        WorldBoneRotation parent = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f } };
        if (bones[index].parentIndex >= 0 && bones[index].parentIndex < count) {
            parent = world[bones[index].parentIndex];
        }
        const BoneTransform* local = FindAnimatedBone(list, bones[index].boneId);
        MultiplyQuaternions(world[index].rotation, parent.rotation, local->rotation);
        for (s32 axis = 0; axis < 3; axis++) {
            world[index].scale[axis] = parent.scale[axis] * local->scale[axis];
        }
    }
}

/* func_800AEAA0: N64 row-vector layout, rows are the scaled images of the x, y and z axes. */
static void WriteRotationMatrix(const WorldBoneRotation* world, f32 matrix[16])
{
    const f32* q = world->rotation;
    f32 xx = q[0] * (q[0] + q[0]);
    f32 xy = q[0] * (q[1] + q[1]);
    f32 xz = q[0] * (q[2] + q[2]);
    f32 yy = q[1] * (q[1] + q[1]);
    f32 yz = q[1] * (q[2] + q[2]);
    f32 zz = q[2] * (q[2] + q[2]);
    f32 wx = q[3] * (q[0] + q[0]);
    f32 wy = q[3] * (q[1] + q[1]);
    f32 wz = q[3] * (q[2] + q[2]);
    memset(matrix, 0, sizeof(f32) * 16);
    matrix[0] = (1.0f - yy - zz) * world->scale[0];
    matrix[1] = (xy + wz) * world->scale[0];
    matrix[2] = (xz - wy) * world->scale[0];
    matrix[4] = (xy - wz) * world->scale[1];
    matrix[5] = (1.0f - xx - zz) * world->scale[1];
    matrix[6] = (yz + wx) * world->scale[1];
    matrix[8] = (xz + wy) * world->scale[2];
    matrix[9] = (yz - wx) * world->scale[2];
    matrix[10] = (1.0f - xx - yy) * world->scale[2];
    matrix[15] = 1.0f;
}

/* func_800AEBA8: offset = parent * (pivot + translation * skeletonScale) - own rotation * pivot. */
static void WriteTranslation(const SkeletonBone* bone, const BoneTransform* local, f32 skeletonScale, const f32* parentMatrix, f32 matrix[16])
{
    static const f32 identity[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    const f32* parent = parentMatrix != NULL ? parentMatrix : identity;
    f32 joint[3];
    for (s32 axis = 0; axis < 3; axis++) {
        joint[axis] = local->translation[axis] * skeletonScale + bone->pivot[axis];
    }
    for (s32 axis = 0; axis < 3; axis++) {
        f32 placed = parent[12 + axis] + parent[axis] * joint[0] + parent[4 + axis] * joint[1] + parent[8 + axis] * joint[2];
        f32 pivotOffset = matrix[axis] * bone->pivot[0] + matrix[4 + axis] * bone->pivot[1] + matrix[8 + axis] * bone->pivot[2];
        matrix[12 + axis] = placed - pivotOffset;
    }
}

static const BtBanjo* FindPosedBanjo(const PlayerState* player)
{
    const BtBanjo* banjo = FindBanjo(player);
    return banjo != NULL && banjo->hasPoseOverride ? banjo : NULL;
}

static const BoneTransformList* GetCurrentPlayerBones(PlayerState* player)
{
    const BtBanjo* posed = FindPosedBanjo(player);
    if (posed != NULL) {
        return posed->poseOverride;
    }
    return GetBoneTransformList(func_8008B4D4(baanim_getAnimCtrlPtr(player)));
}

static s32 GetDrawnPlayerModel(PlayerState* player)
{
    s32 modelId = player->unk50->unkC;
    return modelId == BANJO_KAZOOIE_MODEL ? ResolveBanjoKazooieModel() : modelId;
}

/* Poses skeleton (a model asset's) with list; false when the skeleton is missing or too big for BtPose. */
static bool BuildPose(const u8* skeleton, const BoneTransformList* list, s32 modelId, BtPose* outPose)
{
    memset(outPose, 0, sizeof(*outPose));
    if (skeleton == NULL || list == NULL) {
        return false;
    }
    s32 count = (s16)ReadBigEndian16(skeleton + 4);
    if (count <= 0 || count > BT_MAX_BONES) {
        LogMessage(BT_LOG_WARNING, "model 0x%X skeleton has %d bones (max %d)", modelId, count, BT_MAX_BONES);
        return false;
    }
    SkeletonBone bones[BT_MAX_BONES];
    WorldBoneRotation world[BT_MAX_BONES];
    for (s32 index = 0; index < count; index++) {
        bones[index] = ReadSkeletonBone(skeleton, index);
    }
    AccumulateRotations(bones, count, list, world);
    outPose->modelId = modelId;
    outPose->skeletonScale = ReadBigEndianFloat(skeleton);
    outPose->boneCount = (u32)count;
    for (s32 index = 0; index < count; index++) {
        BtBone* bone = &outPose->bones[index];
        bone->boneId = bones[index].boneId;
        bone->parentIndex = bones[index].parentIndex;
        memcpy(bone->pivot, bones[index].pivot, sizeof(bone->pivot));
        WriteRotationMatrix(&world[index], bone->matrix);
    }
    for (s32 index = 0; index < count; index++) {
        s32 parentIndex = bones[index].parentIndex;
        const f32* parentMatrix = (parentIndex >= 0 && parentIndex < count) ? outPose->bones[parentIndex].matrix : NULL;
        const BoneTransform* local = FindAnimatedBone(list, bones[index].boneId);
        WriteTranslation(&bones[index], local, outPose->skeletonScale, parentMatrix, outPose->bones[index].matrix);
    }
    return true;
}

bool GetPlayerPose(PlayerState* player, BtPose* outPose)
{
    memset(outPose, 0, sizeof(*outPose));
    if (!AreRomAssetsLoaded()) {
        return false;
    }
    const BoneTransformList* animated = GetCurrentPlayerBones(player);
    if (animated == NULL) {
        return false;
    }
    BoneTransformList bones = *animated;
    if (FindPosedBanjo(player) == NULL) {
        ApplyBoneOverrides(player, &bones);
    }
    const u8* skeleton = func_800B27E0(func_80092B04(player, 1));
    return BuildPose(skeleton, &bones, GetDrawnPlayerModel(player), outPose);
}

void func_800A06E8(PlayerState* self);

#define DEGREES_TO_RADIANS (3.14159265f / 180.0f)

static void MultiplyMatrices(const f32 left[16], const f32 right[16], f32 out[16])
{
    f32 product[16];
    for (s32 column = 0; column < 4; column++) {
        for (s32 row = 0; row < 4; row++) {
            f32 sum = 0.0f;
            for (s32 inner = 0; inner < 4; inner++) {
                sum += left[inner * 4 + row] * right[column * 4 + inner];
            }
            product[column * 4 + row] = sum;
        }
    }
    memcpy(out, product, sizeof(product));
}

static void MakeTranslation(const f32 offset[3], f32 out[16])
{
    memset(out, 0, sizeof(f32) * 16);
    out[0] = 1.0f;
    out[5] = 1.0f;
    out[10] = 1.0f;
    out[15] = 1.0f;
    out[12] = offset[0];
    out[13] = offset[1];
    out[14] = offset[2];
}

/* Column-major rotation by degrees about axis 0 (x), 1 (y) or 2 (z), the way mlMtxRot* turn. */
static void MakeRotation(s32 axis, f32 degrees, f32 out[16])
{
    static const f32 zero[3] = { 0.0f, 0.0f, 0.0f };
    MakeTranslation(zero, out);
    f32 sine = sinf(degrees * DEGREES_TO_RADIANS);
    f32 cosine = cosf(degrees * DEGREES_TO_RADIANS);
    s32 first = axis == 0 ? 1 : (axis == 1 ? 2 : 0);
    s32 second = axis == 0 ? 2 : (axis == 1 ? 0 : 1);
    out[first * 4 + first] = cosine;
    out[first * 4 + second] = sine;
    out[second * 4 + first] = -sine;
    out[second * 4 + second] = cosine;
}

/* func_80092444 draws at T(position + unk44) R(pitch, yaw, roll) S(unk1C) T(-(unk2C + unk44)). */
void ComposeModelMatrix(BtModelTransform* transform)
{
    f32 step[16];
    f32 unplace[3];
    MakeTranslation(transform->pivot, transform->matrix);
    MakeRotation(1, transform->rotation[1], step);
    MultiplyMatrices(transform->matrix, step, transform->matrix);
    MakeRotation(0, transform->rotation[0], step);
    MultiplyMatrices(transform->matrix, step, transform->matrix);
    MakeRotation(2, transform->rotation[2], step);
    MultiplyMatrices(transform->matrix, step, transform->matrix);
    for (s32 axis = 0; axis < 3; axis++) {
        for (s32 row = 0; row < 3; row++) {
            transform->matrix[axis * 4 + row] *= transform->scale;
        }
        unplace[axis] = -(transform->pivot[axis] + transform->offset[axis]);
    }
    MakeTranslation(unplace, step);
    MultiplyMatrices(transform->matrix, step, transform->matrix);
}

/* func_800923A8: with unk88 set the model draws through the environment colour unk89..unk8C, white otherwise. */
static void ReadPlayerTint(const BaUnknown50* model, float outTint[4])
{
    if (model->unk88 == 0) {
        for (s32 channel = 0; channel < 4; channel++) {
            outTint[channel] = 1.0f;
        }
        return;
    }
    outTint[0] = model->unk89 / 255.0f;
    outTint[1] = model->unk8A / 255.0f;
    outTint[2] = model->unk8B / 255.0f;
    outTint[3] = model->unk8C / 255.0f;
}

/* The host's body scale sizes the model about the feet, after the game's own placement. */
void ScaleAboutFeet(BtModelTransform* transform, f32 bodyScale)
{
    for (s32 column = 0; column < 4; column++) {
        for (s32 row = 0; row < 3; row++) {
            transform->matrix[column * 4 + row] *= bodyScale;
        }
    }
    transform->scale *= bodyScale;
}

/*
 * Walking a wall in the Claw Clamber Boots (unkC4), func_80092444 turns the model to the wall's own heading (unkC8)
 * and pitch, and the player's yaw turns it about its own up axis, along the wall.
 */
static bool IsStandingOnWall(PlayerState* player)
{
    return player->unk50->unkC4 != 0 && FindPosedBanjo(player) == NULL;
}

static void TurnOnWall(PlayerState* player, BtModelTransform* transform)
{
    f32 turn[16];
    transform->rotation[1] = player->unk50->unkC8;
    ComposeModelMatrix(transform);
    MakeRotation(1, player->unk50->unk28, turn);
    MultiplyMatrices(transform->matrix, turn, transform->matrix);
}

/* modelScale is the drawn model's own: the player's unk1C, or the backpack's when it draws apart. */
static void ComposePlayerPlacement(PlayerState* player, f32 modelScale, BtModelTransform* outTransform)
{
    f32 position[3];
    const BaUnknown50* model = player->unk50;
    memset(outTransform, 0, sizeof(*outTransform));
    func_8009216C(player, position, outTransform->rotation);
    if (FindPosedBanjo(player) != NULL) {
        outTransform->rotation[0] = 0.0f;
        outTransform->rotation[1] = yaw_get(player);
        outTransform->rotation[2] = 0.0f;
    }
    memcpy(outTransform->pivot, model->unk44, sizeof(outTransform->pivot));
    memcpy(outTransform->offset, model->unk2C, sizeof(outTransform->offset));
    outTransform->scale = modelScale;
    if (IsStandingOnWall(player)) {
        TurnOnWall(player, outTransform);
    } else {
        ComposeModelMatrix(outTransform);
    }
    ScaleAboutFeet(outTransform, GetPlayerBodyScale(player));
    GetPlayerLightColor(position, outTransform->lightColor);
    ReadPlayerTint(model, outTransform->tintColor);
}

static void GetPlayerModelTransform(PlayerState* player, BtModelTransform* outTransform)
{
    ComposePlayerPlacement(player, player->unk50->unk1C, outTransform);
}

#define MODEL_VECTOR_COUNT 0x17

typedef struct ModelVectorTarget {
    UNKfunc_800DBEB0_ARG0* vectors[2];
    const BtModelTransform* transform;
    f32 position[3];
} ModelVectorTarget;

void func_800DC028(UNKfunc_800DBEB0_ARG0* vectors, s32 vectorId, f32* position);
void func_800DBEB0(UNKfunc_800DBEB0_ARG0* vectors);

static void PlaceModelPoint(const BtModelTransform* transform, const f32 origin[3], const float local[3], f32 world[3])
{
    const f32* matrix = transform->matrix;
    for (s32 axis = 0; axis < 3; axis++) {
        world[axis] = origin[axis] + matrix[12 + axis] + matrix[axis] * local[0] + matrix[4 + axis] * local[1]
            + matrix[8 + axis] * local[2];
    }
}

static void StoreModelVector(void* context, s32 vectorId, const float position[3])
{
    const ModelVectorTarget* target = context;
    f32 world[3];
    if (vectorId < 0 || vectorId >= MODEL_VECTOR_COUNT) {
        return;
    }
    PlaceModelPoint(target->transform, target->position, position, world);
    for (s32 list = 0; list < 2; list++) {
        if (target->vectors[list] != NULL) {
            func_800DC028(target->vectors[list], vectorId, world);
        }
    }
}

/*
 * func_80092444 fills the model's vector list while drawing; attachments (wing whacks, the backpack's
 * swing, Kazooie's beak) read world points from it. The backpack shares the player's points.
 */
static void UpdateModelVectors(PlayerState* player)
{
    BtPose* pose = malloc(sizeof(BtPose));
    if (pose == NULL) {
        return;
    }
    if (GetPlayerPose(player, pose)) {
        BtModelTransform transform;
        ModelVectorTarget target = { { player->unk50->unk4, player->backpack != NULL ? player->backpack->unk4 : NULL }, &transform, { 0 } };
        GetPlayerModelTransform(player, &transform);
        player_getCoords(player, target.position);
        for (s32 list = 0; list < 2; list++) {
            if (target.vectors[list] != NULL) {
                func_800DBEB0(target.vectors[list]);
            }
        }
        func_800A06E8(player);
        VisitModelVectors(pose->modelId, pose, StoreModelVector, &target);
    }
    free(pose);
}

typedef struct ModelPointSearch {
    s32 pointId;
    bool isFound;
    float local[3];
} ModelPointSearch;

static void FindModelPoint(void* context, s32 vectorId, const float position[3])
{
    ModelPointSearch* search = context;
    if (vectorId == search->pointId && !search->isFound) {
        memcpy(search->local, position, sizeof(search->local));
        search->isFound = true;
    }
}

bool bt_banjo_get_model_point(const BtBanjo* banjo, int32_t pointId, float outPosition[3])
{
    memset(outPosition, 0, sizeof(float) * 3);
    if (IsInBkForm(banjo)) {
        return false;
    }
    BtPose* pose = AreRomAssetsLoaded() ? malloc(sizeof(BtPose)) : NULL;
    if (pose == NULL) {
        return false;
    }
    ModelPointSearch search = { pointId, false, { 0 } };
    if (GetPlayerPose(banjo->player, pose)) {
        func_800A06E8(banjo->player);
        VisitModelVectors(pose->modelId, pose, FindModelPoint, &search);
    }
    free(pose);
    if (!search.isFound) {
        return false;
    }
    BtModelTransform transform;
    f32 origin[3];
    GetPlayerModelTransform(banjo->player, &transform);
    player_getCoords(banjo->player, origin);
    PlaceModelPoint(&transform, origin, search.local, outPosition);
    return true;
}

static bool EnsurePoseOverride(BtBanjo* banjo)
{
    if (banjo->poseOverride == NULL) {
        banjo->poseOverride = malloc(sizeof(BoneTransformList));
    }
    return banjo->poseOverride != NULL;
}

bool bt_banjo_play_pose(BtBanjo* banjo, int32_t animationId, float progress, bool isLooping)
{
    if (IsInBkForm(banjo)) {
        return false;
    }
    const u8* animation = AreRomAssetsLoaded() ? asset_load(animationId) : NULL;
    if (animation == NULL || GetAssetType(animationId) != ASSET_TYPE_ANIMATION || !EnsurePoseOverride(banjo)) {
        return false;
    }
    float sampled = isLooping ? progress - floorf(progress) : fminf(fmaxf(progress, 0.0f), 1.0f);
    ResetBoneTransformList(banjo->poseOverride);
    SampleAnimation(animation, sampled, isLooping, banjo->poseOverride);
    banjo->hasPoseOverride = true;
    return true;
}

/* False, with list untouched, for a bone id the game's lists cannot hold. */
static bool WriteBoneTransforms(const BtBoneTransform* bones, uint32_t count, BoneTransformList* list)
{
    for (uint32_t index = 0; index < count; index++) {
        if (bones[index].boneId < 0 || bones[index].boneId >= BONE_TRANSFORM_COUNT) {
            return false;
        }
    }
    for (uint32_t index = 0; index < count; index++) {
        BoneTransform* transform = &list->bones[bones[index].boneId];
        memcpy(transform->rotation, bones[index].rotation, sizeof(transform->rotation));
        memcpy(transform->scale, bones[index].scale, sizeof(transform->scale));
        memcpy(transform->translation, bones[index].translation, sizeof(transform->translation));
    }
    return true;
}

bool bt_banjo_play_bone_pose(BtBanjo* banjo, const BtBoneTransform* bones, uint32_t count)
{
    if (IsInBkForm(banjo) || !AreRomAssetsLoaded() || !EnsurePoseOverride(banjo)) {
        return false;
    }
    ResetBoneTransformList(banjo->poseOverride);
    if (!WriteBoneTransforms(bones, count, banjo->poseOverride)) {
        return false;
    }
    banjo->hasPoseOverride = true;
    return true;
}

void bt_banjo_set_pose_kazooie_out(BtBanjo* banjo, bool isOut)
{
    banjo->isPoseKazooieSet = true;
    banjo->isPoseKazooieOut = isOut;
}

void bt_banjo_set_eyelids(BtBanjo* banjo, float left, float right)
{
    if (IsInBkForm(banjo)) {
        return;
    }
    func_800A0D74(banjo->player, left);
    func_800A0D84(banjo->player, right);
}

bool bt_banjo_get_model_transform(const BtBanjo* banjo, BtModelTransform* outTransform)
{
    if (IsInBkForm(banjo)) {
        GetBkFormModelTransform(banjo, outTransform);
        return true;
    }
    if (!AreRomAssetsLoaded()) {
        memset(outTransform, 0, sizeof(*outTransform));
        return false;
    }
    GetPlayerModelTransform(banjo->player, outTransform);
    return true;
}

bool bt_banjo_get_mesh(const BtBanjo* banjo, BtMesh* outMesh)
{
    if (IsInBkForm(banjo)) {
        return GetBkFormMesh(banjo, outMesh);
    }
    outMesh->triangleCount = 0;
    GetPlayerModelTransform(banjo->player, &outMesh->transform);
    BtPose* pose = malloc(sizeof(BtPose));
    if (pose == NULL) {
        return false;
    }
    bool isBuilt = false;
    if (GetPlayerPose(banjo->player, pose)) {
        func_800A06E8(banjo->player);
        isBuilt = BuildModelMesh(pose->modelId, pose, outMesh);
    }
    free(pose);
    return isBuilt;
}

/* babackpack_entrypoint_3: Breegull Bash's backpack plays its own animation, the rest wear the player's pose. */
static const BoneTransformList* GetBackpackBones(PlayerState* player)
{
    BaBackpack* backpack = player->backpack;
    if (backpack->state != BA_BACKPACK_STATE_7_FREE) {
        return GetCurrentPlayerBones(player);
    }
    func_8008B10C(backpack->anctrl, baanim_getTimer(player));
    func_8008B304(backpack->anctrl);
    func_800A0714(player, backpack->unk0);
    return GetBoneTransformList(func_8008B4D4(backpack->anctrl));
}

/* func_80092444 draws the backpack apart while func_8009272C has it shown (unk11), at the backpack's own scale. */
bool bt_banjo_get_backpack_mesh(const BtBanjo* banjo, BtMesh* outMesh)
{
    PlayerState* player = banjo->player;
    const BaBackpack* backpack = player->backpack;
    outMesh->triangleCount = 0;
    if (IsInBkForm(banjo) || !AreRomAssetsLoaded() || backpack == NULL || player->unk50->unk11 == 0 || backpack->unk0 == 0) {
        return false;
    }
    ComposePlayerPlacement(player, backpack->scale, &outMesh->transform);
    BtPose* pose = malloc(sizeof(BtPose));
    if (pose == NULL) {
        return false;
    }
    const u8* skeleton = func_800B27E0(asset_load(backpack->unk0));
    bool isPosed = BuildPose(skeleton, GetBackpackBones(player), backpack->unk0, pose);
    bool isBuilt = BuildModelMesh(backpack->unk0, isPosed ? pose : NULL, outMesh);
    free(pose);
    return isBuilt;
}

bool bt_banjo_get_backpack_animation(const BtBanjo* banjo, int32_t* outAnimationId, float* outProgress)
{
    PlayerState* player = banjo->player;
    const BaBackpack* backpack = player->backpack;
    if (IsInBkForm(banjo) || !AreRomAssetsLoaded() || backpack == NULL) {
        return false;
    }
    bool hasOwnAnimation = backpack->state == BA_BACKPACK_STATE_7_FREE;
    *outAnimationId = anctrl_getIndex(hasOwnAnimation ? backpack->anctrl : baanim_getAnimCtrlPtr(player));
    *outProgress = baanim_getTimer(player);
    return true;
}

_Static_assert(sizeof(((BtModelParts*)0)->shown) == offsetof(BaUnknown138, unk17) + 1 - offsetof(BaUnknown138, unkC),
               "BtModelParts.shown mirrors unkC..unk17");

/* Posed by the host, Kazooie shows as ShowOrHidePosedKazooie picks her. */
bool bt_banjo_get_model_parts(const BtBanjo* banjo, BtModelParts* outParts)
{
    if (IsInBkForm(banjo) || banjo->player->unk138 == NULL) {
        return false;
    }
    BaUnknown138 parts = *banjo->player->unk138;
    if (banjo->hasPoseOverride && banjo->isPoseKazooieSet) {
        parts.unk17 = 0;
        parts.unk10 = parts.unkD = parts.unkE = banjo->isPoseKazooieOut;
    }
    outParts->eyelids[0] = parts.unk0;
    outParts->eyelids[1] = parts.unk4;
    memcpy(outParts->shown, &parts.unkC, sizeof(outParts->shown));
    return true;
}

uint32_t bt_banjo_get_draw_calls(const BtBanjo* banjo, int32_t* outModelId, BtDrawCall* outCalls, uint32_t capacity)
{
    *outModelId = -1;
    if (IsInBkForm(banjo) || !AreRomAssetsLoaded()) {
        return 0;
    }
    *outModelId = GetDrawnPlayerModel(banjo->player);
    func_800A06E8(banjo->player);
    return BuildModelDrawCalls(*outModelId, outCalls, capacity);
}

static bool IsBanjoKazooieModel(s32 modelId)
{
    for (s32 variant = 0; variant < 2; variant++) {
        for (s32 dragon = 0; dragon < 2; dragon++) {
            if (banjoKazooieModels[variant][dragon] == modelId) {
                return true;
            }
        }
    }
    return false;
}

/*
 * No BtBanjo owns the scratch player, so func_800A0714 shows the idle look func_800A0C44 gives it; Mumbo holds his
 * staff as bs/mum.c's idle sets it, and Kazooie's body without her wings is the pair's idle peeking out (func_800A0CF4).
 */
static bool SelectIdleParts(const BtModelPortrait* portrait)
{
    PlayerState* scratch = calloc(1, sizeof(PlayerState));
    BaUnknown138 parts = { 0 };
    if (scratch == NULL) {
        return false;
    }
    bool isPair = IsBanjoKazooieModel(portrait->modelId);
    scratch->unk138 = &parts;
    func_800A0C44(scratch);
    func_800A0DAC(scratch, 1);
    func_800A0CF4(scratch, isPair && portrait->isKazooieOut);
    func_800A0CD0(scratch, !(isPair && portrait->isBackpackHidden));
    if (portrait->parts != NULL) {
        parts.unk0 = portrait->parts->eyelids[0];
        parts.unk4 = portrait->parts->eyelids[1];
        memcpy(&parts.unkC, portrait->parts->shown, sizeof(portrait->parts->shown));
    }
    func_800A0714(scratch, isPair ? BANJO_KAZOOIE_MODEL : portrait->modelId);
    if (portrait->modelId == GLOWBO_MODEL) {
        func_800DF744(GLOWBO_EYES_SELECTOR, 1);
    }
    free(scratch);
    return true;
}

static void ResetMeshTransform(BtModelTransform* transform)
{
    memset(transform, 0, sizeof(*transform));
    transform->scale = 1.0f;
    for (s32 axis = 0; axis < 4; axis++) {
        transform->matrix[axis * 5] = 1.0f;
        transform->tintColor[axis] = 1.0f;
    }
}

/* Every Banjo-Kazooie geo selector on its first branch: eyes open, the form's parts shown. */
static bool BuildPosedBkModelMesh(int32_t modelAssetId, int32_t animationId, float progress, BtMesh* outMesh)
{
    uint8_t selectors[BK_SELECTOR_COUNT];
    memset(selectors, 1, sizeof(selectors));
    BkBoneChannels* channels = malloc(sizeof(BkBoneChannels) * BT_MAX_BONES);
    BtPose* pose = malloc(sizeof(BtPose));
    bool isBuilt = channels != NULL && pose != NULL && SampleBkAnimation(animationId, progress, channels) &&
                   BuildBkPose(modelAssetId, channels, pose) && BuildBkMesh(modelAssetId, pose, selectors, outMesh);
    free(pose);
    free(channels);
    return isBuilt;
}

static bool BuildBonedModelMesh(const BtModelPortrait* portrait, const BoneTransformList* bones, BtMesh* outMesh)
{
    BtPose* pose = malloc(sizeof(BtPose));
    if (pose == NULL) {
        return false;
    }
    SetModelVertexPalette(portrait->paletteId);
    bool isBuilt = BuildPose(func_800B27E0(asset_load(portrait->modelId)), bones, portrait->modelId, pose) &&
                   SelectIdleParts(portrait) && BuildModelMesh(portrait->modelId, pose, outMesh);
    SetModelVertexPalette(0);
    free(pose);
    return isBuilt;
}

static bool BuildHostPosedModelMesh(const BtModelPortrait* portrait, BtMesh* outMesh)
{
    BoneTransformList* bones = malloc(sizeof(BoneTransformList));
    bool isListed = bones != NULL && IsModel(asset_load(portrait->modelId));
    if (isListed) {
        ResetBoneTransformList(bones);
        isListed = WriteBoneTransforms(portrait->bones, portrait->boneCount, bones);
    }
    bool isBuilt = isListed && BuildBonedModelMesh(portrait, bones, outMesh);
    free(bones);
    return isBuilt;
}

static bool BuildPosedModelMesh(const BtModelPortrait* portrait, float progress, BtMesh* outMesh)
{
    const u8* model = asset_load(portrait->modelId);
    const u8* animation = asset_load(portrait->animationId);
    if (!IsModel(model) || animation == NULL || GetAssetType(portrait->animationId) != ASSET_TYPE_ANIMATION) {
        return false;
    }
    BoneTransformList* bones = malloc(sizeof(BoneTransformList));
    if (bones == NULL) {
        return false;
    }
    ResetBoneTransformList(bones);
    SampleAnimation(animation, progress, true, bones);
    bool isBuilt = BuildBonedModelMesh(portrait, bones, outMesh);
    free(bones);
    return isBuilt;
}

/* func_808078F4: Kazooie's hands model (D_8080ADF4, single player) and its palette, or the dragon's. */
bool bt_banjo_get_blaster_hands_mesh(const BtBanjo* banjo, BtMesh* outMesh)
{
    BtBlasterHands hands;
    outMesh->triangleCount = 0;
    ResetMeshTransform(&outMesh->transform);
    if (!AreRomAssetsLoaded() || !bt_banjo_get_blaster_hands(banjo, &hands)) {
        return false;
    }
    bool isDragon = bs_getDragonKazooieState() != 0;
    const BtModelPortrait portrait = { .modelId = isDragon ? DRAGON_BLASTER_HANDS_MODEL : BLASTER_HANDS_MODEL,
                                       .paletteId = isDragon ? 0 : BLASTER_HANDS_PALETTE };
    AnimCtrl* kazooie = func_8008D04C(banjo->player);
    func_8008B304(kazooie);
    const BoneTransformList* bones = GetBoneTransformList(func_8008B4D4(kazooie));
    return bones != NULL && IsModel(asset_load(portrait.modelId)) && BuildBonedModelMesh(&portrait, bones, outMesh);
}

bool bt_get_posed_model_mesh(const BtModelPortrait* portrait, BtMesh* outMesh)
{
    float progress = portrait->progress - floorf(portrait->progress);
    outMesh->triangleCount = 0;
    ResetMeshTransform(&outMesh->transform);
    if (IsBkModelId(portrait->modelId)) {
        return BuildPosedBkModelMesh(portrait->modelId - BT_BK_MODEL_BASE, portrait->animationId, progress, outMesh);
    }
    if (!AreRomAssetsLoaded()) {
        return false;
    }
    return portrait->boneCount > 0 ? BuildHostPosedModelMesh(portrait, outMesh)
                                   : BuildPosedModelMesh(portrait, progress, outMesh);
}
