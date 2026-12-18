// A skinned J3D model unpacked from a wolf blob: parsing, posing, skinning and Fast3D drawing.
#ifndef WOLF_SKINNED_MODEL_H
#define WOLF_SKINNED_MODEL_H

#include <stdbool.h>

#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "soh/ModApi/ModApi.h"

#include "extract/wolf_blob_layout.h"
#include "texture_packs.h"

#define MAX_BONES 64
#define MAX_INFLUENCES 4

typedef struct {
    f32 x;
    f32 y;
    f32 z;
    s8 normalX;
    s8 normalY;
    s8 normalZ;
    u8 alpha;
    f32 u;
    f32 v;
} WolfVertex;

typedef struct {
    u8 bone[MAX_INFLUENCES];
    u8 weight[MAX_INFLUENCES];
} WolfWeight;

typedef struct {
    f32 tx;
    f32 ty;
    f32 tz;
    f32 rx;
    f32 ry;
    f32 rz;
    f32 sx;
    f32 sy;
    f32 sz;
} WolfBoneFrame;

typedef struct {
    const char* name;
    u16 frameCount;
    const WolfBoneFrame* frames;
} WolfClip;

typedef struct {
    const char* key;
    u16 width;
    u16 height;
    u8 wrapS;
    u8 wrapT;
    const u8* pixels;
    u16 drawWidth;
    u16 drawHeight;
    u8 shiftS;
    u8 shiftT;
} WolfTexture;

typedef struct {
    Color_RGB8 low;
    Color_RGB8 high;
    Color_RGB8 glow;
} WolfEnvLerpColors;

// WOLF_TEV_ENV_LERP, Midna's hair: lerp(low, high, 4 * texel * sphere map) + glow * glow texel, unlit.
typedef struct {
    bool isUsed;
    s32 envTexture;
    s32 glowTexture;
    f32 envScale;
    WolfEnvLerpColors colors;
} WolfEnvLerp;

typedef struct {
    u32 firstVertex;
    u32 vertexCount;
    s32 texture;
    u8 color[4];
    u32 flags;
    const char* name;
    Gfx* triangles;
    bool isVisible;
    s32 shownTexture;
    f32 uvOffset[2];
    // Set once a texture animation or eye movement touches it: its UVs are then rewritten every draw.
    bool hasMovingUv;
    WolfEnvLerp envLerp;
} WolfMaterial;

typedef struct {
    u16 material;
    u8 kind;
    const u8* values;
} WolfTextureTrack;

typedef struct {
    const char* name;
    u16 frameCount;
    u16 trackCount;
    const u8* tracks;
} WolfTextureAnimation;

typedef struct {
    u16 clip;
    u8 volume;
    f32 frame;
    f32 pitch;
    const char* name;
} WolfClipSound;

typedef struct {
    f32 translation[3];
    f32 rotation[4];
    f32 scale[3];
} WolfJointPose;

typedef struct {
    u8* blob;
    u32 blobSize;
    u32 boneCount;
    u32 vertexCount;
    WolfVertex* vertices;
    const WolfWeight* weights;
    const MtxF* inverseBinds;
    s16 boneParent[MAX_BONES];
    u8 boneOrder[MAX_BONES];
    bool boneCompensatesScale[MAX_BONES];
    WolfTexture* textures;
    u32 textureCount;
    WolfTextureReplacement* replacements;
    WolfMaterial* materials;
    u32 materialCount;
    WolfClip* clips;
    u32 clipCount;
    WolfTextureAnimation* textureAnimations;
    u32 textureAnimationCount;
    WolfClipSound* clipSounds;
    u32 clipSoundCount;
    Vtx* vertexBuffer[2];
    u8 vertexBufferIndex;
    WolfJointPose bonePose[MAX_BONES];
    MtxF boneWorld[MAX_BONES];
    MtxF skinMatrix[MAX_BONES];
    bool hasPose;
} SkinnedModel;

typedef void (*SkinnedModelJointSampler)(void* context, u32 bone, WolfJointPose* out);

// Kept for the whole session: display lists and the audio thread point into the blob.
bool SkinnedModel_Load(SkinnedModel* model, const char* resourcePath, const SOHModApi* api);
s32 SkinnedModel_FindClip(const SkinnedModel* model, const char* name);
u32 SkinnedModel_ReadU32(const u8* p);
u32 SkinnedModel_GetBlobField(const SkinnedModel* model, WolfBlobField field);
bool SkinnedModel_IsInBlob(const SkinnedModel* model, u32 offset, u32 size);
void SkinnedModel_BuildFrameMatrix(const WolfBoneFrame* frame, MtxF* out);
void SkinnedModel_BlendJointPose(const WolfJointPose* a, const WolfJointPose* b, f32 t, WolfJointPose* out);
f32 SkinnedModel_LoopLength(const WolfClip* clip);
void SkinnedModel_SampleJoint(const SkinnedModel* model, const WolfClip* clip, f32 frame, u32 bone, WolfJointPose* out);
void SkinnedModel_Pose(SkinnedModel* model, SkinnedModelJointSampler sampleJoint, void* context);
void SkinnedModel_RotateRoot(SkinnedModel* model, s16 yaw);
// Assumes the model is posed; draws it under the matrix already set as the current modelview.
void SkinnedModel_Draw(SkinnedModel* model, PlayState* play, Mtx* matrix);
s32 SkinnedModel_FindMaterial(const SkinnedModel* model, const char* name);
void SkinnedModel_ShowMaterial(SkinnedModel* model, s32 material, bool isVisible);
void SkinnedModel_SetUvOffset(SkinnedModel* model, s32 material, f32 u, f32 v);
// TP's draw sets these TEV registers (GX C1, K1, K2) every frame; materials without that TEV ignore them.
void SkinnedModel_SetEnvLerpColors(SkinnedModel* model, s32 material, const WolfEnvLerpColors* colors);
s32 SkinnedModel_FindTextureAnimation(const SkinnedModel* model, const char* name);
// Sets the textures and UV offsets the animation gives its materials at this frame (clamped to its length).
void SkinnedModel_ApplyTextureAnimation(SkinnedModel* model, s32 animation, f32 frame);
// The clip's embedded sounds, in file order; returns their count.
u32 SkinnedModel_GetClipSounds(const SkinnedModel* model, const WolfClip* clip, const WolfClipSound** first);
void SkinnedModel_GetPoseMatrix(const WolfJointPose* pose, MtxF* out);
// Turns the joint after its animation: rotation = animated rotation * R(rotation), a J3D Z*Y*X frame.
void SkinnedModel_RotatePoseLocal(WolfJointPose* pose, const WolfBoneFrame* rotation);
// Turns the joint about axes of model space; assumes its parent is already posed in model->boneWorld.
void SkinnedModel_RotatePoseInModel(const SkinnedModel* model, u32 bone, WolfJointPose* pose, const MtxF* rotation);

#endif
