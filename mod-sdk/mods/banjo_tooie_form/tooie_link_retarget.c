#include "tooie_link_retarget.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_bone_math.h"
#include "tooie_face.h"
#include "tooie_link_skeleton.h"
#include "tooie_poses.h"
#include "tooie_retarget_hands.h"

#define CLIP_FRAMES_PER_SECOND 30.0f
// Game units over which a foot counts as less and less planted, and lying takes over from standing.
#define PLANTED_RISE 3.0f
#define LYING_DROP 4.0f
#define CHILD_CHEST_CLIP "clink_demo_Tbox_open"
#define HANGING_RISE_MIN 0.5f
#define HANGING_RISE_RANGE 2.0f

// An upright head keeps this much less of Link's nod: a whole one digs the long snout into the chest or the sky.
#define HEAD_NOD_DOWN_CUT 0.35f
#define HEAD_NOD_UP_CUT 0.5f
#define UPRIGHT_GAIN 1.5f

static float sIdleProgress;
static BtPose sBase;
static BtMesh sMeasured;

bool TooieLinkRetarget_IsSupported(const BtBanjo* banjo) {
    return TooieSkeletonMap_Find(banjo) != NULL;
}

static void Cross(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static void BuildBasis(const float along[3], const float ahead[3], float out[4]) {
    float side[3];
    float basis[3][3];

    Cross(along, ahead, side);
    for (int32_t row = 0; row < 3; row++) {
        basis[row][0] = along[row];
        basis[row][1] = ahead[row];
        basis[row][2] = side[row];
    }
    TooieBone_RotationToQuaternion(basis, out);
}

static void ReadLimbRotation(const MtxF* limb, float out[3][3]) {
    for (int32_t column = 0; column < 3; column++) {
        const float* axis = limb->mf[column];
        const float length = fmaxf(sqrtf(SQ(axis[0]) + SQ(axis[1]) + SQ(axis[2])), 0.00001f);

        for (int32_t row = 0; row < 3; row++) {
            out[row][column] = axis[row] / length;
        }
    }
}

// The bone's world turn: its bind axes laid on the limb's own, then turned as the limb is.
static void TurnLikeLimb(const MtxF* limb, const JointMap* joint, float out[4]) {
    static const float kAhead[3] = { 0.0f, 0.0f, 1.0f };
    const LimbAxes* axes = &kTooieLimbAxes[joint->build];
    float rotation[3][3];
    float limbTurn[4];
    float limbBasis[4];
    float boneBasis[4];
    float fromBone[4];
    float fit[4];

    ReadLimbRotation(limb, rotation);
    TooieBone_RotationToQuaternion(rotation, limbTurn);
    BuildBasis(axes->along, axes->ahead, limbBasis);
    BuildBasis(joint->along, kAhead, boneBasis);
    TooieBone_InvertQuaternion(boneBasis, fromBone);
    TooieBone_MultiplyQuaternions(limbBasis, fromBone, fit);
    TooieBone_MultiplyQuaternions(limbTurn, fit, out);
}

static void SetTurns(TooieSolve* solve) {
    memset(solve->isTurned, 0, sizeof(solve->isTurned));
    for (int32_t index = 0; index < JOINT_MAP_COUNT; index++) {
        const JointMap* joint = &solve->map->joints[index];
        const int32_t bone = (joint->boneId > 0) ? TooieSolve_FindBone(solve->base, joint->boneId) : TOOIE_BONE_NONE;

        if (bone == TOOIE_BONE_NONE) {
            continue;
        }
        solve->isTurned[bone] = true;
        TurnLikeLimb(&solve->limbs.limb[joint->limb], joint, solve->turns[bone]);
    }
}

// Child Link climbs over the rim of a big chest and his legs hang; Banjo reaches in from the floor.
static void KeepLegsStanding(TooieSolve* solve, Player* player) {
    static TooieLinkLimbs sRest;
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);
    const float feet = fminf(TooieLinkSkeleton_GetSoleHeight(&solve->limbs, PLAYER_LIMB_L_FOOT),
                             TooieLinkSkeleton_GetSoleHeight(&solve->limbs, PLAYER_LIMB_R_FOOT));

    solve->grounded = 0.0f;
    solve->floorDrop = player->actor.world.pos.y - player->actor.floorHeight;
    if (name == NULL || strcmp(name, CHILD_CHEST_CLIP) != 0 || !TooieLinkSkeleton_GetRest(player, &sRest)) {
        return;
    }
    solve->grounded = CLAMP((feet + solve->floorDrop - HANGING_RISE_MIN) / HANGING_RISE_RANGE, 0.0f, 1.0f);
    for (int32_t index = 0; index < JOINT_MAP_COUNT; index++) {
        const JointMap* joint = &solve->map->joints[index];
        const bool isBelowWaist = joint->limb >= PLAYER_LIMB_LOWER && joint->limb <= PLAYER_LIMB_L_FOOT;
        const int32_t bone = (joint->boneId > 0) ? TooieSolve_FindBone(solve->base, joint->boneId) : TOOIE_BONE_NONE;
        float standing[4];

        if (!isBelowWaist || bone == TOOIE_BONE_NONE) {
            continue;
        }
        TurnLikeLimb(&sRest.limb[joint->limb], joint, standing);
        TooieBone_BlendQuaternions(solve->turns[bone], standing, solve->grounded, solve->turns[bone]);
    }
}

// Measured from the chest's heading, so a head thrown back past the vertical still reads as looking up.
static void SoftenNod(TooieSolve* solve) {
    static const float kAhead[3] = { 0.0f, 0.0f, 1.0f };
    const int32_t head = TooieSolve_FindBone(solve->base, solve->map->headBoneId);
    const int32_t chest = solve->base->bones[head].parentIndex;
    float rotation[3][3];
    float chestRotation[3][3];
    float ahead[3];
    float heading[3];

    TooieBone_QuaternionToRotation(solve->turns[head], rotation);
    TooieBone_QuaternionToRotation(solve->turns[chest], chestRotation);
    TooieBone_Rotate(rotation, kAhead, ahead);
    TooieBone_Rotate(chestRotation, kAhead, heading);
    heading[0] += ahead[0];
    heading[2] += ahead[2];

    const float length = fmaxf(sqrtf(SQ(heading[0]) + SQ(heading[2])), 0.001f);
    const float level = (ahead[0] * heading[0] + ahead[2] * heading[2]) / length;
    const float nod = atan2f(ahead[1], level);
    const float upright = CLAMP(chestRotation[1][1] * UPRIGHT_GAIN, 0.0f, 1.0f);
    const float half = nod * ((nod < 0.0f) ? HEAD_NOD_DOWN_CUT : HEAD_NOD_UP_CUT) * upright * 0.5f;
    const float turnBack[4] = { heading[2] / length * sinf(half), 0.0f, -heading[0] / length * sinf(half), cosf(half) };

    TooieBone_MultiplyQuaternions(turnBack, solve->turns[head], solve->turns[head]);
}

static void MakePitchYaw(float pitchDegrees, float yawDegrees, float out[4]) {
    const float pitch = pitchDegrees * TOOIE_RADIANS_PER_DEGREE * 0.5f;
    const float yaw = yawDegrees * TOOIE_RADIANS_PER_DEGREE * 0.5f;
    const float aboutX[4] = { sinf(pitch), 0.0f, 0.0f, cosf(pitch) };
    const float aboutY[4] = { 0.0f, sinf(yaw), 0.0f, cosf(yaw) };

    TooieBone_MultiplyQuaternions(aboutY, aboutX, out);
}

// The jaw hangs from the head's own frame, whatever the idle's mouth does.
static void ApplyFace(TooieSolve* solve, const TooieFacePose* face) {
    const int32_t head = TooieSolve_FindBone(solve->base, solve->map->headBoneId);
    const int32_t jaw = TooieSolve_FindBone(solve->base, solve->map->jawBoneId);
    float turn[4];

    MakePitchYaw(face->glancePitch, face->glanceYaw, turn);
    TooieBone_MultiplyQuaternions(solve->turns[head], turn, solve->turns[head]);
    MakePitchYaw(face->jawPitch, 0.0f, turn);
    TooieBone_MultiplyQuaternions(solve->turns[head], turn, solve->turns[jaw]);
    solve->isTurned[jaw] = true;
}

static float GetSoleHeight(const TooieSolve* solve, const LegMap* leg) {
    const FootShape* shape = &solve->map->foot;
    const int32_t foot = TooieSolve_FindBone(solve->base, leg->footBoneId);
    float ankle[3];
    float down[3];
    float ahead[3];

    TooieSolve_GetJoint(solve, foot, ankle);
    TooieBone_Rotate(solve->frames[foot].rotation, TooieSkeletonMap_GetBindDirection(solve->map, leg->footBoneId),
                     down);
    TooieBone_Rotate(solve->frames[foot].rotation, (float[3]){ 0.0f, 0.0f, 1.0f }, ahead);
    return ankle[1] + down[1] * shape->depth + fminf(ahead[1] * shape->heel, ahead[1] * shape->toe);
}

static void ScaleProps(TooieSolve* solve, float scale) {
    for (int32_t index = 0; index < PROP_BONE_COUNT; index++) {
        const int32_t boneId = solve->map->propBoneIds[index];
        const int32_t bone = (boneId > 0) ? TooieSolve_FindBone(solve->base, boneId) : TOOIE_BONE_NONE;

        for (int32_t axis = 0; axis < 3 && bone != TOOIE_BONE_NONE; axis++) {
            solve->pose.bones[bone].scale[axis] = scale;
        }
    }
}

static void MoveRoot(TooieSolve* solve, float rise) {
    solve->rootJoint[1] += rise;
    TooieSolve_PlaceBones(solve);
}

static void RaiseFoot(TooieSolve* solve, const LegMap* leg, float rise) {
    const TooieLimbChain chain = { TooieSolve_FindBone(solve->base, leg->thighBoneId),
                                   TooieSolve_FindBone(solve->base, leg->shinBoneId),
                                   TooieSolve_FindBone(solve->base, leg->footBoneId) };
    float target[3];

    TooieSolve_GetJoint(solve, chain.end, target);
    target[1] += rise;
    TooieSolve_ReachTarget(solve, &chain, target, TOOIE_NO_STRETCH);
    TooieSolve_PlaceBones(solve);
}

// A height of Link's over his origin, or the floor while Banjo stays down there.
static float GetGroundedHeight(const TooieSolve* solve, float height) {
    return height + (-solve->floorDrop - height) * solve->grounded;
}

// The hips come down until the leg further from its floor touches it, then the other knee bends: legs this short
// cannot stretch to it. A foot Link lifts counts less the higher it is.
static void StandOnFloor(TooieSolve* solve) {
    const float units = solve->unitsPerGameUnit;
    float linkSole[LEG_COUNT];
    float gap[LEG_COUNT];

    for (int32_t index = 0; index < LEG_COUNT; index++) {
        const LegMap* leg = &solve->map->legs[index];

        linkSole[index] = GetGroundedHeight(solve, TooieLinkSkeleton_GetSoleHeight(&solve->limbs, leg->footLimb));
        gap[index] = linkSole[index] * units - GetSoleHeight(solve, leg);
    }

    const int32_t lower = (linkSole[0] <= linkSole[1]) ? 0 : 1;
    const int32_t higher = 1 - lower;
    const float planted = CLAMP(1.0f - (linkSole[higher] - linkSole[lower]) / PLANTED_RISE, 0.0f, 1.0f);
    const float hips = gap[lower] + planted * fminf(gap[higher] - gap[lower], 0.0f);

    MoveRoot(solve, hips);
    RaiseFoot(solve, &solve->map->legs[lower], gap[lower] - hips);
    RaiseFoot(solve, &solve->map->legs[higher], (gap[higher] - hips) * planted);
}

static bool EnsureMeasuredMesh(void) {
    if (sMeasured.triangles == NULL) {
        sMeasured.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
        sMeasured.capacity = (sMeasured.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    }
    return sMeasured.triangles != NULL;
}

static bool MeasureLowestPoint(const BtBanjo* banjo, float* outHeight) {
    if (!EnsureMeasuredMesh() || !bt_banjo_get_mesh(banjo, &sMeasured) || sMeasured.triangleCount == 0) {
        return false;
    }
    *outHeight = sMeasured.triangles[0].vertices[0].position[1];
    for (uint32_t index = 0; index < sMeasured.triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            *outHeight = fminf(*outHeight, sMeasured.triangles[index].vertices[corner].position[1]);
        }
    }
    return true;
}

// Lying, sitting and kneeling rest on the body: its lowest point goes where Link's is. Standing, nothing sinks. A wand
// may reach the floor, so it is folded away while the body is measured, and comes back only for free hands.
static bool RestBodyOnFloor(TooieSolve* solve, BtBanjo* banjo, bool areHandsFree) {
    const float feet = fminf(TooieLinkSkeleton_GetSoleHeight(&solve->limbs, PLAYER_LIMB_L_FOOT),
                             TooieLinkSkeleton_GetSoleHeight(&solve->limbs, PLAYER_LIMB_R_FOOT));
    const float body = TooieLinkSkeleton_GetBodyHeight(&solve->limbs);
    const float lying = CLAMP((feet - body) / LYING_DROP + 1.0f, 0.0f, 1.0f) * (1.0f - solve->grounded);
    float lowest;

    ScaleProps(solve, 0.0f);
    if (!bt_banjo_play_bone_pose(banjo, solve->pose.bones, solve->pose.count) || !MeasureLowestPoint(banjo, &lowest)) {
        return false;
    }

    const float rise = GetGroundedHeight(solve, fminf(feet, body)) * solve->unitsPerGameUnit - lowest;

    MoveRoot(solve, (rise > 0.0f) ? rise : rise * lying);
    ScaleProps(solve, areHandsFree ? 1.0f : 0.0f);
    return bt_banjo_play_bone_pose(banjo, solve->pose.bones, solve->pose.count);
}

static void PlaceHips(TooieSolve* solve, float standoff) {
    const MtxF* left = &solve->limbs.limb[PLAYER_LIMB_L_THIGH];
    const MtxF* right = &solve->limbs.limb[PLAYER_LIMB_R_THIGH];
    float hips[2][3];

    memcpy(solve->rootJoint, solve->base->bones[0].pivot, sizeof(solve->rootJoint));
    TooieSolve_PlaceBones(solve);
    for (int32_t index = 0; index < LEG_COUNT; index++) {
        TooieSolve_GetJoint(solve, TooieSolve_FindBone(solve->base, solve->map->legs[index].thighBoneId), hips[index]);
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        const float linkHips = (left->mf[3][axis] + right->mf[3][axis]) * 0.5f * solve->unitsPerGameUnit;

        solve->rootJoint[axis] += linkHips - (hips[0][axis] + hips[1][axis]) * 0.5f;
    }
    solve->rootJoint[2] += (fminf(solve->rootJoint[2], 0.0f) - solve->rootJoint[2]) * solve->grounded;
    solve->rootJoint[2] -= standoff * solve->unitsPerGameUnit;
    TooieSolve_PlaceBones(solve);
}

static bool ReadBasePose(BtBanjo* banjo, const TooieSkeletonMap* map) {
    const uint32_t frames = bt_get_animation_frame_count(map->idleAnimation);

    if (frames == 0) {
        return false;
    }
    sIdleProgress = fmodf(sIdleProgress + Tooie_GetDeltaSeconds() * CLIP_FRAMES_PER_SECOND / frames, 1.0f);
    return bt_banjo_play_pose(banjo, map->idleAnimation, sIdleProgress, true) && bt_banjo_get_pose(banjo, &sBase);
}

// Link's hands have nothing to do while he stands and talks; in every other clip a wand would poke through the mask.
static bool AreHandsFree(const Player* player) {
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);

    return !(player->stateFlags1 & (PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_GETTING_ITEM)) && name != NULL &&
           (strstr(name, "normal_wait") != NULL || strstr(name, "normal_talk") != NULL);
}

bool TooieLinkRetarget_Pose(PlayState* play, Player* player, BtBanjo* banjo) {
    static TooieSolve sSolve;
    BtModelTransform placement;

    sSolve.map = TooieSkeletonMap_Find(banjo);
    if (sSolve.map == NULL || !TooieLinkSkeleton_GetCurrent(play, player, &sSolve.limbs) ||
        !ReadBasePose(banjo, sSolve.map) || !bt_banjo_get_model_transform(banjo, &placement)) {
        return false;
    }
    sSolve.base = &sBase;
    sSolve.unitsPerGameUnit = 1.0f / (TOOIE_GAME_UNITS_PER_BT_UNIT * placement.scale);
    for (uint32_t index = 0; index < sBase.boneCount; index++) {
        TooieBone_ReadPoseFrame(&sBase.bones[index], &sSolve.baseFrames[index]);
        sSolve.stretch[index] = TOOIE_NO_STRETCH;
    }
    SetTurns(&sSolve);
    KeepLegsStanding(&sSolve, player);
    SoftenNod(&sSolve);

    const TooieFacePose face = TooieFace_FollowLink(player, banjo);

    ApplyFace(&sSolve, &face);

    PlaceHips(&sSolve, TooieHands_GetStandoff(player));
    StandOnFloor(&sSolve);
    TooieHands_Solve(&sSolve, player);
    bt_banjo_set_pose_kazooie_out(banjo, false);
    return RestBodyOnFloor(&sSolve, banjo, AreHandsFree(player));
}
