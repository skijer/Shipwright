#include "tooie_retarget_hands.h"

#include <math.h>
#include <string.h>

#include "tooie_held_bottle.h"
#include "tooie_poses.h"

// How straight Link's arm must be, and how little it hangs, to count as holding on to something.
#define HOLD_STRETCH_MIN 0.6f
#define HOLD_STRETCH_FULL 0.8f
#define HOLD_SLOPE_FULL 0.45f
#define HOLD_SLOPE_NONE 0.75f
// Game units from Link's wrist to the middle of his palm.
#define LINK_PALM_REACH 2.5f
// Child Link stands this much closer to what he works than his arms' share of the adult's.
#define CHILD_STANDOFF 5.0f
#define SHARE_EASE 0.35f
// Arms may grow this much longer than their own to get where Link's hands get.
#define HOLD_STRETCH_LIMIT 1.6f
#define RAISE_STRETCH_LIMIT 2.1f
// Link's hand over his shoulder, in lengths of his arm, from which he counts as holding an item up.
#define RAISED_NONE 0.0f
#define RAISED_FULL 0.45f
// The room a lifted pot or rock takes, in game units.
#define LOAD_RADIUS 13.0f
#define LOAD_HEIGHT 26.0f
#define LOAD_FADE 8.0f
// Game units between adult Link's drinking hand and the middle of his head.
#define DRINK_NONE 19.0f
#define DRINK_FULL 12.0f
#define LINK_HEAD_MIDDLE 7.0f
#define CHILD_SIZE_SHARE 0.64f

typedef enum HandHold {
    // The hand holds on while Link's arm is stretched out ahead or up.
    HAND_HOLD_WHEN_STRETCHED,
    HAND_HOLD_ALWAYS,
} HandHold;

// Link's clips whose hands work something fixed in the world. The standoff (game units) keeps the snout out of it.
typedef struct ReachClip {
    const char* namePart;
    HandHold hold;
    float standoff;
} ReachClip;

static const ReachClip kReachClips[] = {
    { "demo_door", HAND_HOLD_WHEN_STRETCHED, 3.0f }, { "Tbox_open", HAND_HOLD_ALWAYS, 8.0f },
    { "normal_push", HAND_HOLD_ALWAYS, 8.0f },       { "normal_pull", HAND_HOLD_ALWAYS, 8.0f },
    { "box_kick", HAND_HOLD_WHEN_STRETCHED, 6.0f },
};

typedef struct HandShares {
    float standoff;
    float hold[ARM_COUNT];
    float raise;
    float drink;
} HandShares;

static HandShares sShares;

static void Ease(float* value, float target) {
    *value += (target - *value) * SHARE_EASE;
}

static bool IsLinkClip(const Player* player, const char* namePart) {
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);

    return name != NULL && strstr(name, namePart) != NULL;
}

static const ReachClip* FindReachClip(const Player* player) {
    for (int32_t index = 0; index < ARRAY_COUNT(kReachClips); index++) {
        if (IsLinkClip(player, kReachClips[index].namePart)) {
            return &kReachClips[index];
        }
    }
    return NULL;
}

float TooieHands_GetStandoff(const Player* player) {
    const ReachClip* clip = FindReachClip(player);
    const float childShare = LINK_IS_ADULT ? 0.0f : CHILD_STANDOFF;

    Ease(&sShares.standoff, (clip != NULL) ? clip->standoff + childShare : 0.0f);
    return sShares.standoff;
}

static float RampShare(float value, float none, float full) {
    return CLAMP((value - none) / (full - none), 0.0f, 1.0f);
}

static float GetHoldShare(const TooieLinkLimbs* limbs, const ArmLimbs* arm) {
    const float* shoulder = limbs->limb[arm->shoulderLimb].mf[3];
    const float* elbow = limbs->limb[arm->forearmLimb].mf[3];
    const float* hand = limbs->limb[arm->handLimb].mf[3];
    float upper[3];
    float lower[3];
    float reach[3];
    const float length = TooieSolve_Measure(shoulder, elbow, upper) + TooieSolve_Measure(elbow, hand, lower);
    const float stretch = TooieSolve_Measure(shoulder, hand, reach);

    return RampShare(stretch / length, HOLD_STRETCH_MIN, HOLD_STRETCH_FULL) *
           RampShare(-reach[1] / stretch, HOLD_SLOPE_NONE, HOLD_SLOPE_FULL);
}

static TooieLimbChain GetArmChain(const TooieSolve* solve, const ArmLimbs* arm) {
    return (TooieLimbChain){ TooieSolve_FindBone(solve->base, arm->upperBoneId),
                             TooieSolve_FindBone(solve->base, arm->lowerBoneId),
                             TooieSolve_FindBone(solve->base, arm->handBoneId) };
}

static void GetPawDirection(const TooieSolve* solve, const ArmLimbs* arm, float out[3]) {
    const int32_t hand = TooieSolve_FindBone(solve->base, arm->handBoneId);

    TooieBone_Rotate(solve->frames[hand].rotation, TooieSkeletonMap_GetBindDirection(solve->map, arm->handBoneId), out);
}

// Short arms and a big head: a hand Link holds by his face or over his head would sit inside Banjo's.
static void KeepPawsOutOfBody(TooieSolve* solve) {
    for (int32_t index = 0; index < ARM_COUNT; index++) {
        const TooieLimbChain chain = GetArmChain(solve, &kTooieArms[index]);
        const PawShape* paw = &solve->map->paw;
        float wrist[3];
        float direction[3];
        bool isMoved = false;

        TooieSolve_GetJoint(solve, chain.end, wrist);
        GetPawDirection(solve, &kTooieArms[index], direction);
        for (int32_t round = 0; round < BODY_ROUND_COUNT; round++) {
            const BodyRound* body = &solve->map->rounds[round];
            const int32_t bone = TooieSolve_FindBone(solve->base, body->boneId);
            float middle[3];
            float joint[3];
            float away[3];
            float squared = 0.0f;

            TooieSolve_GetJoint(solve, bone, joint);
            TooieBone_Rotate(solve->frames[bone].rotation, body->middle, middle);
            for (int32_t axis = 0; axis < 3; axis++) {
                away[axis] = wrist[axis] + direction[axis] * paw->reach - joint[axis] - middle[axis];
                squared += SQ(away[axis]);
            }

            const float distance = fmaxf(sqrtf(squared), 0.001f);
            const float depth = body->radius + paw->radius - distance;

            for (int32_t axis = 0; axis < 3 && depth > 0.0f; axis++) {
                wrist[axis] += away[axis] / distance * depth;
                isMoved = true;
            }
        }
        if (isMoved) {
            TooieSolve_ReachTarget(solve, &chain, wrist, TOOIE_NO_STRETCH);
        }
    }
    TooieSolve_PlaceBones(solve);
}

typedef struct PawGoal {
    float middle[3];
    // Where the paw points; NULL leaves it as Link's hand.
    const float* direction;
    float share;
    float stretchLimit;
} PawGoal;

static void MovePaw(TooieSolve* solve, const ArmLimbs* arm, const PawGoal* goal) {
    const TooieLimbChain chain = GetArmChain(solve, arm);
    const float reach = solve->map->paw.reach;
    float wrist[3];
    float direction[3];
    float turned[3];

    TooieSolve_GetJoint(solve, chain.end, wrist);
    GetPawDirection(solve, arm, direction);
    for (int32_t axis = 0; axis < 3; axis++) {
        turned[axis] = direction[axis];
        if (goal->direction != NULL) {
            turned[axis] += (goal->direction[axis] - direction[axis]) * goal->share;
        }
    }

    const float length = fmaxf(sqrtf(SQ(turned[0]) + SQ(turned[1]) + SQ(turned[2])), 0.001f);

    TooieSolve_TurnBone(solve, chain.end, direction, turned);
    for (int32_t axis = 0; axis < 3; axis++) {
        const float middle = wrist[axis] + direction[axis] * reach;

        wrist[axis] = middle + (goal->middle[axis] - middle) * goal->share - turned[axis] / length * reach;
    }
    TooieSolve_ReachTarget(solve, &chain, wrist, goal->stretchLimit);
}

static void GetLinkPoint(const TooieSolve* solve, const float point[3], float out[3]) {
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = point[axis] * solve->unitsPerGameUnit;
    }
}

// Banjo's paws go where Link's hands are, so they close on the same knob, lid or block.
static void HoldWithHands(TooieSolve* solve, const ReachClip* clip) {
    for (int32_t index = 0; index < ARM_COUNT; index++) {
        const ArmLimbs* arm = &kTooieArms[index];
        const float wanted = (clip == NULL)                     ? 0.0f
                             : (clip->hold == HAND_HOLD_ALWAYS) ? 1.0f
                                                                : GetHoldShare(&solve->limbs, arm);
        PawGoal goal = { .stretchLimit = HOLD_STRETCH_LIMIT };
        float direction[3];

        Ease(&sShares.hold[index], wanted);
        goal.share = sShares.hold[index];
        GetPawDirection(solve, arm, direction);
        GetLinkPoint(solve, solve->limbs.limb[arm->handLimb].mf[3], goal.middle);
        for (int32_t axis = 0; axis < 3; axis++) {
            goal.middle[axis] += direction[axis] * LINK_PALM_REACH * solve->unitsPerGameUnit;
        }
        MovePaw(solve, arm, &goal);
    }
    TooieSolve_PlaceBones(solve);
}

static float GetRaisedShare(const TooieLinkLimbs* limbs) {
    float highest = 0.0f;

    for (int32_t index = 0; index < ARM_COUNT; index++) {
        const ArmLimbs* arm = &kTooieArms[index];
        const float* shoulder = limbs->limb[arm->shoulderLimb].mf[3];
        const float* elbow = limbs->limb[arm->forearmLimb].mf[3];
        const float* hand = limbs->limb[arm->handLimb].mf[3];
        float delta[3];
        const float length = TooieSolve_Measure(shoulder, elbow, delta) + TooieSolve_Measure(elbow, hand, delta);

        highest = fmaxf(highest, (hand[1] - shoulder[1]) / length);
    }
    return RampShare(highest, RAISED_NONE, RAISED_FULL);
}

// A point given from the head's joint, on the character's left; `side` -1 mirrors it. It rides the frame of `bone`.
static void GetHeadPoint(const TooieSolve* solve, int32_t bone, const float point[3], float side, float out[3]) {
    const float mirrored[3] = { point[0] * side, point[1], point[2] };
    float joint[3];

    TooieSolve_GetJoint(solve, TooieSolve_FindBone(solve->base, solve->map->headBoneId), joint);
    TooieBone_Rotate(solve->frames[bone].rotation, mirrored, out);
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] += joint[axis];
    }
}

// Whatever Link got goes up over the head in both paws; the arms are as long as that takes.
static void HoldUpItem(TooieSolve* solve, const Player* player) {
    const int32_t head = TooieSolve_FindBone(solve->base, solve->map->headBoneId);
    const int32_t chest = solve->base->bones[head].parentIndex;
    const bool isGetting = player->unk_862 > 0 || IsLinkClip(player, "get");
    const float linkRaise = isGetting ? GetRaisedShare(&solve->limbs) : 0.0f;

    Ease(&sShares.raise, TooieHeldBottle_IsShowingCatch(gPlayState) ? 1.0f : linkRaise);
    for (int32_t index = 0; index < ARM_COUNT; index++) {
        const float side = (index == 0) ? 1.0f : -1.0f;
        const float inward[3] = { -side * 0.4f, 1.0f, 0.0f };
        PawGoal goal = { .share = sShares.raise, .stretchLimit = RAISE_STRETCH_LIMIT };
        float direction[3];

        TooieBone_Rotate(solve->frames[chest].rotation, inward, direction);
        goal.direction = direction;
        GetHeadPoint(solve, chest, solve->map->raisedPaw, side, goal.middle);
        MovePaw(solve, &kTooieArms[index], &goal);
    }
    TooieSolve_PlaceBones(solve);
}

// On its way up or down a pot passes the face: it goes far enough ahead for the snout.
static void KeepLoadOffSnout(TooieSolve* solve, const Player* player) {
    const bool isPassingFace = IsLinkClip(player, "carryB") || IsLinkClip(player, "normal_put");
    const int32_t head = TooieSolve_FindBone(solve->base, solve->map->headBoneId);
    const BodyRound* skull = &solve->map->rounds[0];
    const float units = solve->unitsPerGameUnit;
    const float fade = LOAD_FADE * units;
    float snout[3];
    float headJoint[3];
    float paws[ARM_COUNT][3];

    if (!isPassingFace || player->heldActor == NULL) {
        return;
    }
    GetHeadPoint(solve, head, solve->map->snoutTip, 1.0f, snout);
    TooieSolve_GetJoint(solve, head, headJoint);
    for (int32_t index = 0; index < ARM_COUNT; index++) {
        float direction[3];

        TooieSolve_GetJoint(solve, GetArmChain(solve, &kTooieArms[index]).end, paws[index]);
        GetPawDirection(solve, &kTooieArms[index], direction);
        for (int32_t axis = 0; axis < 3; axis++) {
            paws[index][axis] += direction[axis] * solve->map->paw.reach;
        }
    }

    const float bottom = (paws[0][1] + paws[1][1]) * 0.5f;
    const float ahead = (paws[0][2] + paws[1][2]) * 0.5f;
    const float skullTop = headJoint[1] + skull->middle[1] + skull->radius;
    const float overlap = RampShare(skullTop - bottom, 0.0f, fade) *
                          RampShare(bottom + LOAD_HEIGHT * units - fminf(snout[1], headJoint[1]), 0.0f, fade);
    const float push = fmaxf(snout[2] + LOAD_RADIUS * units - ahead, 0.0f) * overlap;

    for (int32_t index = 0; index < ARM_COUNT; index++) {
        PawGoal goal = { .share = 1.0f, .stretchLimit = RAISE_STRETCH_LIMIT };

        memcpy(goal.middle, paws[index], sizeof(goal.middle));
        goal.middle[2] += push;
        MovePaw(solve, &kTooieArms[index], &goal);
    }
    TooieSolve_PlaceBones(solve);
}

// Link's bottle is at his lips; Banjo's are further from his shoulder.
static void DrinkFromBottle(TooieSolve* solve, const Player* player) {
    const int32_t head = TooieSolve_FindBone(solve->base, solve->map->headBoneId);
    const MtxF* linkHead = &solve->limbs.limb[PLAYER_LIMB_HEAD];
    const float size = LINK_IS_ADULT ? 1.0f : CHILD_SIZE_SHARE;
    const float neckToMiddle[3] = { linkHead->mf[3][0], linkHead->mf[3][1] + LINK_HEAD_MIDDLE * size,
                                    linkHead->mf[3][2] };
    PawGoal goal = { .stretchLimit = HOLD_STRETCH_LIMIT };
    float delta[3];
    const float distance = TooieSolve_Measure(neckToMiddle, solve->limbs.limb[PLAYER_LIMB_L_HAND].mf[3], delta);

    Ease(&sShares.drink,
         IsLinkClip(player, "bottle_drink") ? RampShare(distance, DRINK_NONE * size, DRINK_FULL * size) : 0.0f);
    goal.share = sShares.drink;
    GetHeadPoint(solve, head, solve->map->drinkingPaw, 1.0f, goal.middle);
    MovePaw(solve, &kTooieArms[0], &goal);
    TooieSolve_PlaceBones(solve);
}

void TooieHands_Solve(TooieSolve* solve, const Player* player) {
    KeepPawsOutOfBody(solve);
    HoldWithHands(solve, FindReachClip(player));
    HoldUpItem(solve, player);
    KeepLoadOffSnout(solve, player);
    DrinkFromBottle(solve, player);
}
