// How Banjo's and Mumbo's skeletons line up with Link's: which bone copies which limb, and their feet, paws and flesh.
#ifndef TOOIE_SKELETON_MAP_H
#define TOOIE_SKELETON_MAP_H

#include "tooie_host.h"

#define JOINT_MAP_COUNT 16
#define LEG_COUNT 2
#define ARM_COUNT 2
#define BODY_ROUND_COUNT 2
#define PROP_BONE_COUNT 2

// How a limb of Link's is built: which of its axes runs along it (or up his trunk) and which faces ahead of him.
typedef enum LimbBuild {
    LIMB_BUILD_HIPS,
    LIMB_BUILD_CHEST,
    LIMB_BUILD_HEAD,
    LIMB_BUILD_SEGMENT,
    LIMB_BUILD_HAND_OR_FOOT,
    LIMB_BUILD_COUNT,
} LimbBuild;

typedef struct LimbAxes {
    float along[3];
    float ahead[3];
} LimbAxes;

// `along` is where the bone points in the model's bind pose; ahead of the character is +z there for every bone.
typedef struct JointMap {
    int16_t boneId;
    uint8_t limb;
    uint8_t build;
    float along[3];
} JointMap;

typedef struct LegMap {
    int16_t thighBoneId;
    int16_t shinBoneId;
    int16_t footBoneId;
    uint8_t footLimb;
} LegMap;

// The sole in the bind pose, from the ankle, in model units.
typedef struct FootShape {
    float depth;
    float heel;
    float toe;
} FootShape;

// A round of flesh the paws stay out of: its middle from the bone's joint in the bind pose.
typedef struct BodyRound {
    int16_t boneId;
    float middle[3];
    float radius;
} BodyRound;

// The paw's middle beyond the wrist, along the bone, and how thick it is.
typedef struct PawShape {
    float reach;
    float radius;
} PawShape;

typedef struct TooieSkeletonMap {
    uint16_t idleAnimation;
    JointMap joints[JOINT_MAP_COUNT];
    LegMap legs[LEG_COUNT];
    FootShape foot;
    PawShape paw;
    BodyRound rounds[BODY_ROUND_COUNT];
    // From the head's joint in the bind pose, on the left side: the snout's end, the middle of a paw holding an item up
    // and of one with a bottle at the lips.
    float snoutTip[3];
    float raisedPaw[3];
    float drinkingPaw[3];
    int16_t headBoneId;
    int16_t jawBoneId;
    // What the right hand carries (Mumbo's wand), 0 for nothing.
    int16_t propBoneIds[PROP_BONE_COUNT];
} TooieSkeletonMap;

typedef struct ArmLimbs {
    int16_t upperBoneId;
    int16_t lowerBoneId;
    int16_t handBoneId;
    uint8_t shoulderLimb;
    uint8_t forearmLimb;
    uint8_t handLimb;
} ArmLimbs;

extern const LimbAxes kTooieLimbAxes[LIMB_BUILD_COUNT];
extern const ArmLimbs kTooieArms[ARM_COUNT];

// The skeleton `banjo` wears now, or NULL when Link's limbs have no match on it (Kazooie alone, most transformations).
const TooieSkeletonMap* TooieSkeletonMap_Find(const BtBanjo* banjo);
// Where the bone points in the model's bind pose; assumes the map turns that bone.
const float* TooieSkeletonMap_GetBindDirection(const TooieSkeletonMap* map, int32_t boneId);

#endif
