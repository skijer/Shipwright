#ifndef BK_RETARGET_H
#define BK_RETARGET_H

#include "bk_model.h"
#include "libbt.h"

// Poses a Banjo-Tooie skeleton as a posed Banjo-Kazooie model: every bone whose id and pivot (at the models' scale
// ratio) both share turns as the Banjo-Kazooie bone does in model space and lands on its joint; the rest follow their
// parents. Returns the bones written to out, one per skeleton bone (BT_MAX_BONES at most).
uint32_t BkRetarget_Solve(const BkModel* model, const BkMatrix* posedBones, const BtPose* skeleton,
                          BtBoneTransform* out);
typedef struct BkBonePair {
    int16_t modelBoneId;
    int16_t skeletonBoneId;
} BkBonePair;

// A clip moving bones of another build of the character: only the paired bones follow it, as turns from the
// reference pose, on top of a pose of the character's own.
typedef struct BkDeltaRetarget {
    const BkModel* model;
    const BkMatrix* posedBones;
    const BkMatrix* referenceBones;
    const BkBonePair* pairs;
    uint32_t pairCount;
} BkDeltaRetarget;

// basePose is the character's own pose (bt_banjo_get_pose), its matrices read as the pose to keep.
uint32_t BkRetarget_SolveDeltas(const BkDeltaRetarget* source, const BtPose* basePose, BtBoneTransform* out);
// Banjo-Tooie model units per Banjo-Kazooie one, to draw the model's own parts (instruments) with the skeleton.
float BkRetarget_GetUnitScale(const BkModel* model, const BtPose* skeleton);

#endif
