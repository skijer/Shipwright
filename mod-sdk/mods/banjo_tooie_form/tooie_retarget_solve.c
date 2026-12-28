#include "tooie_retarget_solve.h"

#include <math.h>
#include <string.h>

#define FULLY_BENT_SHARE 0.35f
#define STRAIGHT_SHARE 0.995f

int32_t TooieSolve_FindBone(const BtPose* pose, int32_t boneId) {
    for (uint32_t index = 0; index < pose->boneCount; index++) {
        if (pose->bones[index].boneId == boneId) {
            return (int32_t)index;
        }
    }
    return TOOIE_BONE_NONE;
}

// A bone nothing of Link's drives stays in its parent's frame where the character's idle has it.
static void PlaceLooseBone(const TooieSolve* solve, uint32_t index, float outTurn[4], float outJoint[3]) {
    const BtBone* bone = &solve->base->bones[index];
    const TooieBoneFrame* baseParent = &solve->baseFrames[bone->parentIndex];
    const TooieBoneFrame* parent = &solve->frames[bone->parentIndex];
    float inverse[4];
    float fromParent[4];
    float baseJoint[3];
    float inParent[3];

    TooieBone_InvertQuaternion(baseParent->quaternion, inverse);
    TooieBone_MultiplyQuaternions(inverse, solve->baseFrames[index].quaternion, fromParent);
    TooieBone_MultiplyQuaternions(parent->quaternion, fromParent, outTurn);
    TooieBone_ReadPoseJoint(bone, baseJoint);
    for (int32_t axis = 0; axis < 3; axis++) {
        baseJoint[axis] -= baseParent->origin[axis];
    }
    TooieBone_RotateBack(baseParent->rotation, baseJoint, inParent);
    TooieBone_PlaceJoint(parent, inParent, outJoint);
}

// A stretched bone carries its children further out, and hands them its scale to undo.
static void PlaceTurnedBone(const TooieSolve* solve, uint32_t index, float outJoint[3]) {
    const BtBone* bone = &solve->base->bones[index];
    const BtBone* parentBone = &solve->base->bones[bone->parentIndex];
    const TooieBoneFrame* parent = &solve->frames[bone->parentIndex];
    const float fromParent[3] = { (bone->pivot[0] - parentBone->pivot[0]) * solve->stretch[bone->parentIndex],
                                  bone->pivot[1] - parentBone->pivot[1], bone->pivot[2] - parentBone->pivot[2] };
    const float inParent[3] = { parentBone->pivot[0] + fromParent[0], parentBone->pivot[1] + fromParent[1],
                                parentBone->pivot[2] + fromParent[2] };

    TooieBone_PlaceJoint(parent, inParent, outJoint);
}

static void WriteStretch(TooieSolve* solve, uint32_t index) {
    const float inherited = solve->stretch[solve->base->bones[index].parentIndex];
    BtBoneTransform* written = &solve->pose.bones[index];

    if (inherited != TOOIE_NO_STRETCH) {
        // The game scales the pivots' distance itself.
        memset(written->translation, 0, sizeof(written->translation));
    }
    written->scale[0] = solve->stretch[index] / inherited;
}

// Assumes the skeleton lists parents before their children, as the game's do.
void TooieSolve_PlaceBones(TooieSolve* solve) {
    for (uint32_t index = 0; index < solve->base->boneCount; index++) {
        const BtBone* bone = &solve->base->bones[index];
        const bool isRoot = bone->parentIndex < 0;
        const TooieBoneFrame* parent = isRoot ? &kTooieRootFrame : &solve->frames[bone->parentIndex];
        float turn[4];
        float joint[3];

        if (isRoot) {
            memcpy(joint, solve->rootJoint, sizeof(joint));
            memcpy(turn, solve->turns[index], sizeof(turn));
        } else if (solve->isTurned[index]) {
            PlaceTurnedBone(solve, index, joint);
            memcpy(turn, solve->turns[index], sizeof(turn));
        } else {
            PlaceLooseBone(solve, index, turn, joint);
        }
        TooieBone_WriteLocal(parent, bone, turn, joint, solve->base->skeletonScale, &solve->pose.bones[index],
                             &solve->frames[index]);
        if (!isRoot) {
            WriteStretch(solve, index);
        }
    }
    solve->pose.count = solve->base->boneCount;
}

void TooieSolve_GetJoint(const TooieSolve* solve, int32_t bone, float out[3]) {
    TooieBone_PlaceJoint(&solve->frames[bone], solve->base->bones[bone].pivot, out);
}

void TooieSolve_TurnBone(TooieSolve* solve, int32_t bone, const float from[3], const float to[3]) {
    float arc[4];

    TooieBone_MakeArc(from, to, arc);
    TooieBone_MultiplyQuaternions(arc, solve->turns[bone], solve->turns[bone]);
}

float TooieSolve_Measure(const float from[3], const float to[3], float outDelta[3]) {
    float squared = 0.0f;

    for (int32_t axis = 0; axis < 3; axis++) {
        outDelta[axis] = to[axis] - from[axis];
        squared += SQ(outDelta[axis]);
    }
    return sqrtf(squared);
}

void TooieSolve_ReachTarget(TooieSolve* solve, const TooieLimbChain* chain, const float target[3], float maxStretch) {
    float root[3];
    float hinge[3];
    float end[3];
    float upper[3];
    float lower[3];
    float reach[3];
    float bend[3];
    float newUpper[3];
    float newLower[3];

    TooieSolve_GetJoint(solve, chain->upper, root);
    TooieSolve_GetJoint(solve, chain->lower, hinge);
    TooieSolve_GetJoint(solve, chain->end, end);

    const float ownUpper = TooieSolve_Measure(root, hinge, upper) / solve->stretch[chain->upper];
    const float ownLower = TooieSolve_Measure(hinge, end, lower) / solve->stretch[chain->lower];
    const float asked = fmaxf(TooieSolve_Measure(root, target, reach), 0.001f);
    const float stretch = CLAMP(asked / ((ownUpper + ownLower) * STRAIGHT_SHARE), TOOIE_NO_STRETCH, maxStretch);
    const float upperLength = ownUpper * stretch;
    const float lowerLength = ownLower * stretch;
    const float length =
        CLAMP(asked, (upperLength + lowerLength) * FULLY_BENT_SHARE, (upperLength + lowerLength) * STRAIGHT_SHARE);
    const float along = (SQ(length) + SQ(upperLength) - SQ(lowerLength)) / (2.0f * length);
    const float off = sqrtf(fmaxf(SQ(upperLength) - SQ(along), 0.0f));
    float dot = 0.0f;
    float bendLength = 0.0f;

    for (int32_t axis = 0; axis < 3; axis++) {
        reach[axis] /= asked;
        dot += upper[axis] * reach[axis];
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        bend[axis] = upper[axis] - reach[axis] * dot;
        bendLength += SQ(bend[axis]);
    }
    bendLength = fmaxf(sqrtf(bendLength), 0.001f);
    for (int32_t axis = 0; axis < 3; axis++) {
        newUpper[axis] = reach[axis] * along + bend[axis] / bendLength * off;
        newLower[axis] = reach[axis] * length - newUpper[axis];
    }
    solve->stretch[chain->upper] = stretch;
    solve->stretch[chain->lower] = stretch;
    TooieSolve_TurnBone(solve, chain->upper, upper, newUpper);
    TooieSolve_TurnBone(solve, chain->lower, lower, newLower);
}
