#ifndef LIBBT_BK_H
#define LIBBT_BK_H

/* Banjo-Kazooie's side of libbt: its ROM's assets and sounds, and the transformations its engine runs. */
#include "../port/port.h"

#define BK_CHANNEL_COUNT 9
#define BK_SELECTOR_COUNT 64

/* Rotation in degrees (x, y, z), scale and translation of one bone, as BK's animation files key them. */
typedef struct BkBoneChannels {
    float values[BK_CHANNEL_COUNT];
} BkBoneChannels;

bool IsBkRomLoaded(void);
/* Decompressed and big-endian, kept until bt_unload_bk_rom; NULL for ids that are not assets. */
const uint8_t* GetBkAsset(int32_t assetId, size_t* outSize);
/* The whole ROM, big-endian: the sound bank reads its .ctl and .tbl from it. */
const uint8_t* GetBkRom(size_t* outSize);

/* Every bone's channels at progress 0..1 of the clip; bones it does not move keep the rest pose. */
bool SampleBkAnimation(int32_t animationAssetId, float progress, BkBoneChannels channels[BT_MAX_BONES]);

bool IsBkModelId(int32_t modelId);
/* channels NULL: the rest pose. */
bool BuildBkPose(int32_t modelAssetId, const BkBoneChannels* channels, BtPose* outPose);
/* selectors: BK's geo selector values (0 hides a selector's branches); pose NULL draws the rest pose. */
bool BuildBkMesh(int32_t modelAssetId, const BtPose* pose, const uint8_t selectors[BK_SELECTOR_COUNT], BtMesh* outMesh);
uint32_t GetBkModelTextureCount(int32_t modelAssetId);
bool GetBkModelTexture(int32_t modelAssetId, uint32_t textureIndex, BtTexture* outTexture);
void FreeBkModels(void);

bool IsBkSoundId(int32_t soundId);
bool GetBkSound(int32_t soundId, BtSound* outSound);
void FreeBkSounds(void);

bool IsBkTransformation(int32_t transformation);
bool IsInBkForm(const BtBanjo* banjo);
/* The player turns into it at once where it stands; false without the BK ROM or while another player is one. */
bool EnterBkForm(BtBanjo* banjo, int32_t transformation);
/* The pair takes over where the BK transformation stands. */
void LeaveBkForm(BtBanjo* banjo);
/* bt_banjo_transform's sequence, played by the pair before the BK transformation takes over. */
bool StartBkTransformation(BtBanjo* banjo, int32_t transformation);
bool IsBkTransformationPending(const BtBanjo* banjo);
/* After the player's own step: a pending transformation whose sequence ended takes over. */
void FinishBkTransformation(BtBanjo* banjo);
void StepBkForm(BtBanjo* banjo, const BtInput* input, float deltaSeconds);
void GetBkFormState(const BtBanjo* banjo, BtPlayerState* outState);
bool GetBkFormPose(const BtBanjo* banjo, BtPose* outPose);
bool GetBkFormMesh(const BtBanjo* banjo, BtMesh* outMesh);
void GetBkFormModelTransform(const BtBanjo* banjo, BtModelTransform* outTransform);
uint32_t GetBkFormHitSpheres(const BtBanjo* banjo, BtHitSphere* outSpheres, uint32_t capacity);
void SetBkFormPosition(BtBanjo* banjo, const float position[3]);
void SetBkFormFacing(BtBanjo* banjo, float facingYaw);
void HurtBkForm(BtBanjo* banjo, const float sourcePosition[3]);
/* Wading or swimming at the surface (not diving), in a form the cold of BT_SURFACE_ICY_WATER reaches. */
bool IsBkFormChilledByWater(const BtBanjo* banjo);
/* Banjo-Kazooie's Turbo Trainers box: only the crocodile among the forms wears them (marker.c's MARKER_38). */
bool TouchBkFormTurboTrainers(BtBanjo* banjo, float durationSeconds);
bool IsBkFormInTurboTrainers(const BtBanjo* banjo);

#endif
