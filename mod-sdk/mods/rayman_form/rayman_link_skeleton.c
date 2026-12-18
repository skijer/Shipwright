#include "rayman_link_skeleton.h"

#include <math.h>

#include "soh/ResourceManagerHelpers.h"
#include "objects/gameplay_keep/gameplay_keep.h"

// Player_DrawImpl reads the face from the joint after the limbs'.
#define FACE_JOINT PLAYER_LIMB_MAX
#define JOINT_COUNT (PLAYER_LIMB_MAX + 1)
#define CHILD_ROOT_SHARE 0.64f
#define ROOT_PITCH_LIFT 200.0f
// Player_OverrideLimbDrawGameplayCommon tilts the upper body by this before upperLimbYawSecondary.
#define UPPER_SECONDARY_TILT 0x44C
#define BINANG_TO_RADIANS (RAYMAN_PI / 32768.0f)
// func_8008F87C probes the floor under a point this far down the shin, from this far above it.
#define SOLE_PROBE_DEPTH (-300.0f)
#define SOLE_PROBE_RISE 15.0f

// The draw-time adjustments Player_OverrideLimbDrawGameplayCommon makes to the animated joints.
typedef struct PoseAdjustments {
    uint8_t movementFlags;
    float rootDrop;
    int16_t rootPitch;
    Vec3s headRotation;
    Vec3s upperRotation;
    int16_t upperSecondaryYaw;
} PoseAdjustments;

// func_8008F87C's leg per age (adult, child): where the shin hangs from the thigh and the ankle along the shin, in
// limb units, and the triangle it solves, in world units.
typedef struct LegShape {
    Vec3f shinOffset;
    float ankleOffset;
    float thighLengthSquared;
    float thighMinusShinSquared;
    float soleClearance;
} LegShape;

typedef struct LegLimbs {
    int32_t thigh;
    int32_t shin;
    int32_t foot;
} LegLimbs;

// The knee of a hip-to-ankle reach: the thigh's angle off that line, the knee's distance from it and how far along it.
typedef struct KneeBend {
    float thighAngle;
    float kneeOffLine;
    float alongThigh;
} KneeBend;

// Link's floor, for the legs Player_Draw plants on it; Rayman is drawn around Link's position facing his yaw.
typedef struct FloorProbe {
    PlayState* play;
    Player* player;
} FloorProbe;

typedef struct SkeletonWalk {
    void** skeleton;
    Vec3s* joints;
    const PoseAdjustments* adjustments;
    const FloorProbe* floor;
    MtxF* limbs;
} SkeletonWalk;

static const LegShape kLegShapes[] = {
    { { 1304.0f, 0.0f, 0.0f }, 1265.0f, SQ(13.04f), 10.019104f, 5.0f },
    { { 695.0f, 0.0f, 0.0f }, 826.0f, SQ(6.95f), -19.925102f, 3.0f },
};
static const LegLimbs kLeftLeg = { PLAYER_LIMB_L_THIGH, PLAYER_LIMB_L_SHIN, PLAYER_LIMB_L_FOOT };
static const LegLimbs kRightLeg = { PLAYER_LIMB_R_THIGH, PLAYER_LIMB_R_SHIN, PLAYER_LIMB_R_FOOT };

static Vec3s sRestJoints[JOINT_COUNT];
static bool sHasRestJoints;

static void ShrinkChildRoot(uint8_t movementFlags, Vec3f* position) {
    if (!(movementFlags & 4) || (movementFlags & 1)) {
        position->x *= CHILD_ROOT_SHARE;
        position->z *= CHILD_ROOT_SHARE;
    }
    if (!(movementFlags & 4) || (movementFlags & 2)) {
        position->y *= CHILD_ROOT_SHARE;
    }
}

static void AdjustRoot(const PoseAdjustments* adjustments, Vec3f* position, Vec3s* rotation) {
    if (!LINK_IS_ADULT) {
        ShrinkChildRoot(adjustments->movementFlags, position);
    }
    position->y -= adjustments->rootDrop;
    if (adjustments->rootPitch == 0) {
        return;
    }
    Matrix_Translate(position->x, (Math_CosS(adjustments->rootPitch) - 1.0f) * ROOT_PITCH_LIFT + position->y,
                     position->z, MTXMODE_APPLY);
    Matrix_RotateX(adjustments->rootPitch * BINANG_TO_RADIANS, MTXMODE_APPLY);
    Matrix_RotateZYX(rotation->x, rotation->y, rotation->z, MTXMODE_APPLY);
    *position = (Vec3f){ 0.0f, 0.0f, 0.0f };
    *rotation = (Vec3s){ 0, 0, 0 };
}

static void TurnUpperBody(const PoseAdjustments* adjustments) {
    if (adjustments->upperSecondaryYaw != 0) {
        Matrix_RotateZ(UPPER_SECONDARY_TILT * BINANG_TO_RADIANS, MTXMODE_APPLY);
        Matrix_RotateY(adjustments->upperSecondaryYaw * BINANG_TO_RADIANS, MTXMODE_APPLY);
    }
    Matrix_RotateY(adjustments->upperRotation.y * BINANG_TO_RADIANS, MTXMODE_APPLY);
    Matrix_RotateX(adjustments->upperRotation.x * BINANG_TO_RADIANS, MTXMODE_APPLY);
    Matrix_RotateZ(adjustments->upperRotation.z * BINANG_TO_RADIANS, MTXMODE_APPLY);
}

static bool ShouldPlantFeet(Player* player) {
    return player->actor.scale.y >= 0.0f && !(player->stateFlags1 & PLAYER_STATE1_DEAD) &&
           Player_ActionToMagicSpell(player, player->itemAction) < 0;
}

static KneeBend BendKnee(const LegShape* leg, float reach) {
    const float alongThigh = (SQ(reach) + leg->thighMinusShinSquared) / (2.0f * reach);
    const float kneeOffLine =
        (leg->thighLengthSquared < SQ(alongThigh)) ? 0.0f : sqrtf(leg->thighLengthSquared - SQ(alongThigh));

    return (KneeBend){ Math_FAtan2F(kneeOffLine, alongThigh), kneeOffLine, alongThigh };
}

// The walk is in Rayman's drawing frame; the floor is found under the same point in the world.
static float FindFloorHeight(const FloorProbe* floor, Vec3f probe) {
    const Actor* actor = &floor->player->actor;
    const float yaw = actor->shape.rot.y * BINANG_TO_RADIANS;
    Vec3f world = { actor->world.pos.x + cosf(yaw) * probe.x + sinf(yaw) * probe.z, actor->world.pos.y + probe.y,
                    actor->world.pos.z - sinf(yaw) * probe.x + cosf(yaw) * probe.z };
    CollisionPoly* poly;
    s32 bgId;

    return BgCheck_EntityRaycastFloor4(&floor->play->colCtx, &poly, &bgId, &floor->player->actor, &world) -
           actor->world.pos.y;
}

// func_8008F87C: Player_Draw bends a leg whose ankle sinks below the floor so the foot rests on it, turning the
// thigh, shin and foot joints it walks next.
static void PlantLeg(const SkeletonWalk* walk, const LegLimbs* legLimbs, Vec3f* position, Vec3s* rotation) {
    const LegShape* leg = &kLegShapes[gSaveContext.linkAge];
    Vec3s* shin = &walk->joints[legLimbs->shin];
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Vec3f probeOffset = { 0.0f, SOLE_PROBE_DEPTH, 0.0f };
    Vec3f hip;
    Vec3f ankle;
    Vec3f probe;

    Matrix_Push();
    Matrix_TranslateRotateZYX(position, rotation);
    Matrix_MultVec3f(&zero, &hip);
    Matrix_TranslateRotateZYX((Vec3f*)&leg->shinOffset, shin);
    Matrix_Translate(leg->ankleOffset, 0.0f, 0.0f, MTXMODE_APPLY);
    Matrix_MultVec3f(&zero, &ankle);
    Matrix_MultVec3f(&probeOffset, &probe);
    Matrix_Pop();
    probe.y += SOLE_PROBE_RISE;

    const float floorHeight =
        FindFloorHeight(walk->floor, probe) + leg->soleClearance - walk->adjustments->rootDrop;

    if (ankle.y >= floorHeight) {
        return;
    }

    const float sideX = ankle.x - hip.x;
    const float sideZ = ankle.z - hip.z;
    const KneeBend animated = BendKnee(leg, sqrtf(SQ(sideX) + SQ(ankle.y - hip.y) + SQ(sideZ)));
    const float plantedReach = sqrtf(SQ(sideX) + SQ(floorHeight - hip.y) + SQ(sideZ));
    const KneeBend planted = BendKnee(leg, plantedReach);
    const float shinReach = plantedReach - planted.alongThigh;
    int16_t kneeTurn = (M_PI - (Math_FAtan2F(shinReach, planted.kneeOffLine) + ((M_PI / 2) - planted.thighAngle))) *
                       (0x8000 / M_PI);

    kneeTurn = kneeTurn - shin->z;
    if ((int16_t)(ABS(shin->x) + ABS(shin->y)) < 0) {
        kneeTurn += 0x8000;
    }

    const int16_t thighTurn = (planted.thighAngle - animated.thighAngle) * (0x8000 / M_PI);

    rotation->z -= thighTurn;
    walk->joints[legLimbs->thigh].z = walk->joints[legLimbs->thigh].z - thighTurn;
    shin->z = shin->z + kneeTurn;
    walk->joints[legLimbs->foot].z = walk->joints[legLimbs->foot].z + thighTurn - kneeTurn;
}

static void AdjustLimb(const SkeletonWalk* walk, int32_t limbIndex, Vec3f* position, Vec3s* rotation) {
    const PoseAdjustments* adjustments = walk->adjustments;

    switch (limbIndex) {
        case PLAYER_LIMB_ROOT:
            AdjustRoot(adjustments, position, rotation);
            break;
        case PLAYER_LIMB_HEAD:
            rotation->x += adjustments->headRotation.z;
            rotation->y -= adjustments->headRotation.y;
            rotation->z += adjustments->headRotation.x;
            break;
        case PLAYER_LIMB_UPPER:
            TurnUpperBody(adjustments);
            break;
        case PLAYER_LIMB_L_THIGH:
        case PLAYER_LIMB_R_THIGH:
            if (walk->floor != NULL) {
                PlantLeg(walk, (limbIndex == PLAYER_LIMB_L_THIGH) ? &kLeftLeg : &kRightLeg, position, rotation);
            }
            break;
        default:
            break;
    }
}

// SkelAnime_DrawFlexLod's walk with the matrices kept instead of drawn; skeleton[i] is limb i + 1.
static void WalkLimb(const SkeletonWalk* walk, uint8_t skeletonIndex) {
    const LodLimb* limb = (const LodLimb*)SEGMENTED_TO_VIRTUAL(walk->skeleton[skeletonIndex]);
    const int32_t limbIndex = skeletonIndex + 1;
    Vec3s rotation = walk->joints[limbIndex];
    Vec3f position = (limbIndex == PLAYER_LIMB_ROOT)
                         ? (Vec3f){ walk->joints[0].x, walk->joints[0].y, walk->joints[0].z }
                         : (Vec3f){ limb->jointPos.x, limb->jointPos.y, limb->jointPos.z };

    Matrix_Push();
    AdjustLimb(walk, limbIndex, &position, &rotation);
    Matrix_TranslateRotateZYX(&position, &rotation);
    Matrix_Get(&walk->limbs[limbIndex]);
    if (limb->child != LIMB_DONE) {
        WalkLimb(walk, limb->child);
    }
    Matrix_Pop();
    if (limb->sibling != LIMB_DONE) {
        WalkLimb(walk, limb->sibling);
    }
}

// Game space is Y up facing +Z, Rayman 2 space Z up facing -Y: a game (x, y, z) is Rayman 2's (x, -z, y).
static Vec3f ToRaymanAxes(float x, float y, float z) {
    return (Vec3f){ x, -z, y };
}

static float GetLength(Vec3f vector) {
    return sqrtf(SQ(vector.x) + SQ(vector.y) + SQ(vector.z));
}

static void ToRaymanMatrix(const MtxF* game, RaymanMatrix* out) {
    const Vec3f origin = ToRaymanAxes(game->mf[3][0], game->mf[3][1], game->mf[3][2]);

    for (int32_t column = 0; column < 3; column++) {
        const Vec3f axis = ToRaymanAxes(game->mf[column][0], game->mf[column][1], game->mf[column][2]);
        const float length = fmaxf(GetLength(axis), 0.0001f);
        // Column 1 of game space is Rayman 2's column 2, and game column 2 is Rayman 2's -column 1.
        const int32_t raymanColumn = (column == 0) ? 0 : (column == 1) ? 2 : 1;
        const float sign = (column == 2) ? -1.0f : 1.0f;

        out->m[0][raymanColumn] = sign * axis.x / length;
        out->m[1][raymanColumn] = sign * axis.y / length;
        out->m[2][raymanColumn] = sign * axis.z / length;
    }
    out->m[0][3] = origin.x / RAYMAN_GAME_UNITS_PER_METRE;
    out->m[1][3] = origin.y / RAYMAN_GAME_UNITS_PER_METRE;
    out->m[2][3] = origin.z / RAYMAN_GAME_UNITS_PER_METRE;
}

static bool ComputeLimbs(Player* player, const Vec3s* animatedJoints, const PoseAdjustments* adjustments,
                         const FloorProbe* floor, RaymanLinkLimbs* limbs) {
    void** skeleton = player->skelAnime.skeleton;
    MtxF gameLimbs[PLAYER_LIMB_MAX];
    Vec3s joints[JOINT_COUNT];
    const SkeletonWalk walk = { skeleton, joints, adjustments, floor, gameLimbs };

    if (skeleton == NULL || animatedJoints == NULL) {
        return false;
    }
    memcpy(joints, animatedJoints, sizeof(joints));
    Matrix_Push();
    Matrix_Translate(0.0f, player->actor.shape.yOffset * player->actor.scale.y, 0.0f, MTXMODE_NEW);
    Matrix_Scale(player->actor.scale.x, player->actor.scale.y, player->actor.scale.z, MTXMODE_APPLY);
    Matrix_Get(&gameLimbs[PLAYER_LIMB_NONE]);
    WalkLimb(&walk, 0);
    Matrix_Pop();
    for (int32_t limb = 0; limb < PLAYER_LIMB_MAX; limb++) {
        ToRaymanMatrix(&gameLimbs[limb], &limbs->limb[limb]);
    }
    return true;
}

bool RaymanLinkSkeleton_GetCurrent(PlayState* play, Player* player, RaymanLinkLimbs* limbs) {
    const PoseAdjustments adjustments = {
        .movementFlags = player->skelAnime.movementFlags,
        .rootDrop = player->unk_6C4,
        .rootPitch = player->unk_6C2,
        .headRotation = player->headLimbRot,
        .upperRotation = player->upperLimbRot,
        .upperSecondaryYaw = player->upperLimbYawSecondary,
    };
    const FloorProbe floor = { play, player };

    return ComputeLimbs(player, player->skelAnime.jointTable, &adjustments, ShouldPlantFeet(player) ? &floor : NULL,
                        limbs);
}

static bool LoadRestJoints(void) {
    if (sHasRestJoints) {
        return true;
    }

    const LinkAnimationHeader* idle =
        (const LinkAnimationHeader*)ResourceMgr_LoadAnimByName(gPlayerAnim_link_normal_wait);

    if (idle == NULL || idle->segment == NULL) {
        return false;
    }
    memcpy(sRestJoints, idle->segment, sizeof(Vec3s) * PLAYER_LIMB_MAX + sizeof(int16_t));
    sHasRestJoints = true;
    return true;
}

bool RaymanLinkSkeleton_GetRest(Player* player, RaymanLinkLimbs* limbs) {
    const PoseAdjustments still = { 0 };

    return LoadRestJoints() && ComputeLimbs(player, sRestJoints, &still, NULL, limbs);
}

uint16_t RaymanLinkSkeleton_GetFace(const Player* player) {
    if (player->skelAnime.jointTable == NULL) {
        return 0;
    }
    return (uint16_t)player->skelAnime.jointTable[FACE_JOINT].x;
}
