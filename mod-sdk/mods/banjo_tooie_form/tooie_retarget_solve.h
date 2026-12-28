// One frame of the retarget at work: the turns solved so far, and the bones placed from them.
#ifndef TOOIE_RETARGET_SOLVE_H
#define TOOIE_RETARGET_SOLVE_H

#include "tooie_bone_math.h"
#include "tooie_link_skeleton.h"
#include "tooie_skeleton_map.h"

#define TOOIE_BONE_NONE (-1)
#define TOOIE_NO_STRETCH 1.0f

typedef struct TooieSolve {
    const TooieSkeletonMap* map;
    const BtPose* base;
    TooieLinkLimbs limbs;
    float unitsPerGameUnit;
    float rootJoint[3];
    // 0 to 1: Link hangs over a chest too tall for him and Banjo, taller, stays on his feet.
    float grounded;
    // Game units from Link's own origin down to that floor.
    float floorDrop;
    bool isTurned[BT_MAX_BONES];
    float turns[BT_MAX_BONES][4];
    // How much longer than its own a bone is drawn; only arms stretch, along their x.
    float stretch[BT_MAX_BONES];
    TooieBoneFrame baseFrames[BT_MAX_BONES];
    TooieBoneFrame frames[BT_MAX_BONES];
    TooieBonePose pose;
} TooieSolve;

typedef struct TooieLimbChain {
    int32_t upper;
    int32_t lower;
    int32_t end;
} TooieLimbChain;

int32_t TooieSolve_FindBone(const BtPose* pose, int32_t boneId);
// Rebuilds every bone from the turns, the root and the stretches.
void TooieSolve_PlaceBones(TooieSolve* solve);
void TooieSolve_GetJoint(const TooieSolve* solve, int32_t bone, float out[3]);
void TooieSolve_TurnBone(TooieSolve* solve, int32_t bone, const float from[3], const float to[3]);
float TooieSolve_Measure(const float from[3], const float to[3], float outDelta[3]);
// Bends the limb in the plane it already bends in so its end lands on target, growing up to maxStretch when it is too
// short, or points straight at it from too far. The end keeps its own world turn. Place the bones afterwards.
void TooieSolve_ReachTarget(TooieSolve* solve, const TooieLimbChain* chain, const float target[3], float maxStretch);

#endif
