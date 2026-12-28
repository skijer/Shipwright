#include "tooie_poses.h"

#include <math.h>
#include <string.h>

#include "tooie_concert.h"
#include "tooie_face.h"
#include "tooie_held_bottle.h"
#include "tooie_link_retarget.h"
#include "tooie_pose_blend.h"
#include "tooie_pose_table.h"
#include "tooie_render.h"
#include "tooie_transform.h"

#define RESOURCE_PATH_PREFIX "__OTR__"
#define LINK_ANIMATION_PREFIX "gPlayerAnim_"
#define CLIP_FRAMES_PER_SECOND 30.0f
#define FULL_WINDOW_PERCENT 100
#define MOVING_DISTANCE_MIN 0.1f
#define RUN_DISTANCE_MIN 4.0f
// Game units Link covers in one cycle of Banjo's walk and run, measured from libbt's own strides.
#define WALK_CYCLE_LENGTH 40.0f
#define RUN_CYCLE_LENGTH 70.0f
// The geo points of the pair's model at Banjo's right and left paws.
#define POINT_RIGHT_HAND 4
#define POINT_LEFT_HAND 5
#define POINT_RIGHT_FOOT 6
#define POINT_LEFT_FOOT 7
// Player_DrawGetItemImpl floats an item 14 units over Link's hands; this much lower it rests on Banjo's paws.
#define ITEM_FLOAT_CUT 6.0f
#define STILL_SPEED 1.0f
#define KAZOOIE_MODEL_SHARE_OF_HEIGHT 0.75f
// Banjo-Tooie units one paw stands above the other when Banjo holds something up in it alone.
#define ONE_PAW_RISE 25.0f
// Link's jointTable holds the root translation, then the root rotation.
#define LINK_ROOT_ROTATION 1
// bsjig's length, and chjigsawdance's Jiggy: its own clip keeps it in Banjo's paw, frame by frame with his. Both
// clips are the same bytes in Banjo-Kazooie and Banjo-Tooie.
#define JIG_SECONDS 4.3f
#define DANCING_JIGGY_MODEL 0x60F
#define DANCING_JIGGY_ANIMATION 0x30
#define DANCING_JIGGY_TRIANGLES 128

// Exported by the game; functions.h only declares Player_DrawGetItem, which reads Link's hands.
void Player_DrawGetItemImpl(PlayState* play, Player* player, Vec3f* refPos, s32 drawIdPlusOne);

typedef struct MotionClips {
    int32_t transformation;
    uint16_t idle;
    uint16_t walk;
    uint16_t run;
} MotionClips;

// What each Humba Wumba transformation plays standing, walking and running, read from libbt stepping each one.
static const MotionClips kTransformationClips[] = {
    { 0x2, 0x5E, 0x5F, 0x5F },    { 0x6, 0x1DE, 0x1DD, 0x1DD },  { 0x7, 0x356, 0x359, 0x359 },
    { 0x8, 0x63, 0x62, 0x62 },    { 0xC, 0x12E, 0x12E, 0x12E },  { 0xD, 0xB5, 0xB3, 0xB4 },
    { 0xE, 0x1EE, 0x1E5, 0x1E5 }, { 0xF, 0xE5, 0xE2, 0xE2 },     { 0x10, 0xEE, 0xEC, 0xEC },
    { 0x11, 0xA4, 0xA6, 0xA6 },   { 0x12, 0x1D2, 0x1CE, 0x1CF }, { 0x13, 0x1D2, 0x1CE, 0x1CF },
};
static const MotionClips kKazooieClips = { 0, 0xA4, 0xA7, 0xA6 };

void TooiePoses_Reset(TooiePoseState* state) {
    *state = (TooiePoseState){ 0 };
    TooiePoseBlend_Reset();
}

const char* TooiePoses_NameLinkAnimation(const void* animation) {
    const char* path = animation;

    if (path == NULL || strncmp(path, RESOURCE_PATH_PREFIX, sizeof(RESOURCE_PATH_PREFIX) - 1) != 0) {
        return NULL;
    }

    const char* name = strrchr(path, '/');

    name = (name != NULL) ? name + 1 : path;
    if (strncmp(name, LINK_ANIMATION_PREFIX, sizeof(LINK_ANIMATION_PREFIX) - 1) == 0) {
        name += sizeof(LINK_ANIMATION_PREFIX) - 1;
    }
    return name;
}

static float MeasureStride(TooiePoseState* state, Player* player) {
    const Vec3f* position = &player->actor.world.pos;
    float distance = 0.0f;

    if (state->hasLastPosition) {
        const float deltaX = position->x - state->lastPosition.x;
        const float deltaZ = position->z - state->lastPosition.z;

        distance = sqrtf(deltaX * deltaX + deltaZ * deltaZ);
    }
    state->lastPosition = *position;
    state->hasLastPosition = true;
    return distance;
}

static TooiePose MakePose(uint16_t animation, TooiePosePlayback playback) {
    const TooiePose pose = { NULL, animation, (uint8_t)playback, 0, FULL_WINDOW_PERCENT, 0, 0 };

    return pose;
}

static TooiePose ChooseStridePose(const MotionClips* clips, float stride) {
    if (stride >= RUN_DISTANCE_MIN) {
        return MakePose(clips->run, TOOIE_POSE_STRIDE);
    }
    if (stride >= MOVING_DISTANCE_MIN) {
        return MakePose(clips->walk, TOOIE_POSE_STRIDE);
    }
    return MakePose(clips->idle, TOOIE_POSE_LOOP);
}

// Link walks through loading zones with his idle's name still on him: the action blends the walk in by hand.
static bool IsStrideClip(const Player* player) {
    static const char* const kOtherMoves[] = { "heavy", "jump", "damage" };
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);

    if (name == NULL ||
        (strstr(name, "_run") == NULL && strstr(name, "_walk") == NULL && strstr(name, "normal_wait") == NULL)) {
        return false;
    }
    for (size_t index = 0; index < ARRAY_COUNT(kOtherMoves); index++) {
        if (strstr(name, kOtherMoves[index]) != NULL) {
            return false;
        }
    }
    return true;
}

// Walking, running, swimming, climbing and crawling stay Banjo's own moves when Link's clip has no
// table entry (Link's strides skate on legs this short); false for the rest, which he does as Link.
static bool ChooseOwnMotionPose(const Player* player, float stride, TooiePose* outPose) {
    const bool isMoving = stride >= MOVING_DISTANCE_MIN;

    if (player->stateFlags1 & PLAYER_STATE1_IN_WATER) {
        *outPose = MakePose(isMoving ? TOOIE_ANIM_SWIM_MOVE : TOOIE_ANIM_SWIM_IDLE, TOOIE_POSE_LOOP);
        return true;
    }
    if (player->stateFlags2 & PLAYER_STATE2_CRAWLING) {
        *outPose = isMoving ? MakePose(TOOIE_ANIM_WALK_CREEP, TOOIE_POSE_STRIDE)
                            : MakePose(TOOIE_ANIM_CROUCH_IDLE, TOOIE_POSE_LOOP);
        return true;
    }
    if (player->stateFlags1 & PLAYER_STATE1_CLIMBING_LADDER) {
        *outPose = MakePose(TOOIE_ANIM_CLIMB_IDLE, TOOIE_POSE_LOOP);
        return true;
    }
    if (isMoving && IsStrideClip(player) && !(player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR)) {
        *outPose = MakePose((stride >= RUN_DISTANCE_MIN) ? TOOIE_ANIM_RUN : TOOIE_ANIM_WALK, TOOIE_POSE_STRIDE);
        return true;
    }
    return false;
}

static const MotionClips* FindTransformationClips(int32_t transformation) {
    for (size_t index = 0; index < ARRAY_COUNT(kTransformationClips); index++) {
        if (kTransformationClips[index].transformation == transformation) {
            return &kTransformationClips[index];
        }
    }
    return NULL;
}

// The table's clips fit the pair's skeleton (Banjo alone shares it); Kazooie and the transformations only idle, walk
// and run on their own, and Mumbo does as Link where the pair would.
typedef struct PoseSituation {
    Player* player;
    const BtBanjo* banjo;
    float stride;
    // The table's entry for Link's clip this frame, or NULL.
    const TooiePose* tablePose;
} PoseSituation;

static bool ChooseTransformationPose(const PoseSituation* situation, TooiePose* outPose) {
    BtPlayerState state;
    TooiePose pairPose;

    bt_banjo_get_state(situation->banjo, &state);

    const MotionClips* clips = FindTransformationClips(state.transformation);
    const bool isLinkClip = situation->tablePose == NULL || situation->tablePose->concertCue != TOOIE_CONCERT_NONE;
    const bool doesAsLink = TooieLinkRetarget_IsSupported(situation->banjo) && isLinkClip &&
                            !ChooseOwnMotionPose(situation->player, situation->stride, &pairPose);

    if (clips == NULL || doesAsLink) {
        return false;
    }
    *outPose = ChooseStridePose(clips, situation->stride);
    return true;
}

static bool ChoosePose(const PoseSituation* situation, TooiePose* outPose) {
    const BtBanjo* banjo = situation->banjo;
    const float stride = situation->stride;
    const BtCharacter character = bt_banjo_get_character(banjo);

    if (character == BT_CHARACTER_KAZOOIE) {
        *outPose = ChooseStridePose(&kKazooieClips, stride);
        return true;
    }
    if (character == BT_CHARACTER_TRANSFORMED) {
        return ChooseTransformationPose(situation, outPose);
    }
    if (situation->tablePose != NULL) {
        *outPose = *situation->tablePose;
        return true;
    }
    return ChooseOwnMotionPose(situation->player, stride, outPose);
}

static float GetLinkProgress(Player* player, const TooiePose* pose) {
    const float firstFrame = pose->linkFirstFrame;
    const float lastFrame = (pose->linkLastFrame > 0) ? pose->linkLastFrame : player->skelAnime.endFrame;

    if (lastFrame <= firstFrame) {
        return 1.0f;
    }
    return fminf(fmaxf((player->skelAnime.curFrame - firstFrame) / (lastFrame - firstFrame), 0.0f), 1.0f);
}

static float GetOwnSpeedStep(const TooiePose* pose, uint32_t frameCount) {
    const float windowFrames = frameCount * (pose->lastPercent - pose->firstPercent) / 100.0f;

    if (windowFrames <= 0.0f) {
        return 1.0f;
    }
    return Tooie_GetDeltaSeconds() * CLIP_FRAMES_PER_SECOND / windowFrames;
}

static float AdvanceProgress(TooiePoseState* state, Player* player, const TooiePose* pose, uint32_t frameCount,
                             float stride) {
    switch (pose->playback) {
        case TOOIE_POSE_FOLLOW_LINK:
            return GetLinkProgress(player, pose);
        case TOOIE_POSE_STRIDE: {
            const float cycle = (pose->tooieAnimation == TOOIE_ANIM_RUN) ? RUN_CYCLE_LENGTH : WALK_CYCLE_LENGTH;

            state->progress = fmodf(state->progress + stride / cycle, 1.0f);
            return state->progress;
        }
        case TOOIE_POSE_LOOP:
            state->progress = fmodf(state->progress + GetOwnSpeedStep(pose, frameCount), 1.0f);
            return state->progress;
        default:
            return 0.0f;
    }
}

static bool IsWholeClipLooping(const TooiePose* pose) {
    const bool isCycle = pose->playback == TOOIE_POSE_LOOP || pose->playback == TOOIE_POSE_STRIDE;

    return isCycle && pose->firstPercent == 0 && pose->lastPercent == FULL_WINDOW_PERCENT;
}

// Link's clips turn him with their root (the get-item clips spin him to face the camera): Banjo turns with them.
static void TurnWithLinkRoot(Player* player, BtBanjo* banjo) {
    const s16 yaw = (s16)(player->actor.shape.rot.y + player->skelAnime.jointTable[LINK_ROOT_ROTATION].y);

    bt_banjo_set_facing(banjo, yaw / TOOIE_BINANG_PER_DEGREE);
}

static bool sIsJigging;
static float sJigProgress;

void TooiePoses_SetJigging(bool isJigging) {
    sIsJigging = isJigging;
    sJigProgress = 0.0f;
}

static const TooiePose* FindTablePose(Player* player) {
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);

    return (name != NULL) ? TooiePoseTable_Find(name, player->skelAnime.curFrame) : NULL;
}

static void PlayOwnClip(TooiePoseState* state, Player* player, BtBanjo* banjo, const TooiePose* pose, float stride) {
    if (player->skelAnime.animation != state->linkAnimation || pose->tooieAnimation != state->animation) {
        state->linkAnimation = player->skelAnime.animation;
        state->animation = pose->tooieAnimation;
        state->progress = 0.0f;
    }

    const uint32_t frameCount = bt_get_animation_frame_count(pose->tooieAnimation);
    const float progress = AdvanceProgress(state, player, pose, frameCount, stride);
    const float windowed = (pose->firstPercent + progress * (pose->lastPercent - pose->firstPercent)) / 100.0f;

    bt_banjo_play_pose(banjo, pose->tooieAnimation, windowed, IsWholeClipLooping(pose));
    bt_banjo_set_pose_kazooie_out(banjo, pose->tooieAnimation == TOOIE_ANIM_KAZOOIE_PECK);
    TooieFace_Blink(banjo);
    TooiePoseBlend_Show(banjo, pose->tooieAnimation);
}

void TooiePoses_Follow(TooiePoseState* state, PlayState* play, Player* player, BtBanjo* banjo) {
    const float stride = MeasureStride(state, player);
    const TooiePose* tablePose = FindTablePose(player);
    const TooieConcertCue cue = (tablePose != NULL) ? (TooieConcertCue)tablePose->concertCue : TOOIE_CONCERT_NONE;
    const PoseSituation situation = { player, banjo, stride, tablePose };
    TooiePose pose;

    TurnWithLinkRoot(player, banjo);
    if (sIsJigging) {
        sJigProgress = fminf(sJigProgress + Tooie_GetDeltaSeconds() / JIG_SECONDS, 1.0f);
        bt_banjo_play_pose(banjo, TOOIE_ANIM_JIG_JIGGY, sJigProgress, false);
        bt_banjo_set_pose_kazooie_out(banjo, true);
        TooieFace_Blink(banjo);
        return;
    }
    if (TooieConcert_Follow(player, banjo, cue)) {
        state->linkAnimation = NULL;
        TooieFace_Blink(banjo);
        TooiePoseBlend_Show(banjo, TOOIE_POSE_SOURCE_CONCERT);
        return;
    }
    if (ChoosePose(&situation, &pose)) {
        PlayOwnClip(state, player, banjo, &pose, stride);
        return;
    }
    // Link's limbs already hold what his root turns.
    bt_banjo_set_facing(banjo, player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE);
    if (TooieLinkRetarget_Pose(play, player, banjo)) {
        state->linkAnimation = NULL;
        state->animation = 0;
        TooiePoseBlend_Show(banjo, TOOIE_POSE_SOURCE_LINK);
    }
}

static bool IsStandingStill(const BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    return state.isGrounded && fabsf(state.velocity[0]) + fabsf(state.velocity[2]) < STILL_SPEED;
}

void TooiePoses_ReturnToPlay(PlayState* play, Player* player, BtBanjo* banjo) {
    // A scoop with the bottle has no clip of Link's: the textbox comes up while Banjo stays in his own play.
    if (TooieHeldBottle_IsShowingCatch(play) && IsStandingStill(banjo) && TooieLinkRetarget_Pose(play, player, banjo)) {
        TooiePoseBlend_Show(banjo, TOOIE_POSE_SOURCE_LINK);
        return;
    }
    TooieFace_Blink(banjo);
    TooiePoseBlend_Show(banjo, TOOIE_POSE_SOURCE_PLAY);
}

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

bool TooiePoses_ReadFeet(const BtBanjo* banjo, Vec3f* outLeft, Vec3f* outRight) {
    float left[3];
    float right[3];

    if (!TooieLinkRetarget_IsSupported(banjo) || !bt_banjo_get_model_point(banjo, POINT_LEFT_FOOT, left) ||
        !bt_banjo_get_model_point(banjo, POINT_RIGHT_FOOT, right)) {
        return false;
    }
    *outLeft = ToGameUnits(left);
    *outRight = ToGameUnits(right);
    return true;
}

// In the paw Banjo raises, or between both when they rise together; a model without paw points (Kazooie, a
// transformation) holds things at chest height.
Vec3f TooiePoses_GetHands(Player* player, const BtBanjo* banjo) {
    float right[3];
    float left[3];

    if (bt_banjo_get_model_point(banjo, POINT_RIGHT_HAND, right) &&
        bt_banjo_get_model_point(banjo, POINT_LEFT_HAND, left)) {
        const float rise = right[1] - left[1];

        if (rise > ONE_PAW_RISE) {
            return ToGameUnits(right);
        }
        if (rise < -ONE_PAW_RISE) {
            return ToGameUnits(left);
        }

        const float middle[3] = { (right[0] + left[0]) * 0.5f, (right[1] + left[1]) * 0.5f,
                                  (right[2] + left[2]) * 0.5f };

        return ToGameUnits(middle);
    }

    const Vec3f base = player->actor.world.pos;

    return (Vec3f){ base.x, base.y + TooieTransform_GetBodyHeight() * KAZOOIE_MODEL_SHARE_OF_HEIGHT, base.z };
}

static void DrawDancingJiggy(PlayState* play, Player* player, const BtBanjo* banjo) {
    static BtMeshTriangle sTriangles[DANCING_JIGGY_TRIANGLES];
    static BtMesh sMesh = { .capacity = DANCING_JIGGY_TRIANGLES, .triangles = sTriangles };
    const BtModelPortrait dance = { .modelId = DANCING_JIGGY_MODEL,
                                    .animationId = DANCING_JIGGY_ANIMATION,
                                    .progress = fminf(sJigProgress, 0.999f) };
    BtPlayerState state;

    if (!bt_get_posed_model_mesh(&dance, &sMesh)) {
        return;
    }
    bt_banjo_get_state(banjo, &state);
    // A zero scale asks the renderer for the plain facing transform.
    sMesh.transform.scale = 0.0f;
    TooieRender_DrawMesh(play, &sMesh, player->actor.world.pos, state.facingYaw, NULL);
}

void TooiePoses_PlaceHeldItems(PlayState* play, Player* player, const BtBanjo* banjo) {
    if (sIsJigging) {
        DrawDancingJiggy(play, player, banjo);
        return;
    }

    TooieHeldBottle_Draw(play, player, banjo);

    const bool isShowingItem = player->unk_862 > 0;
    const bool isCarrying =
        player->heldActor != NULL && player->unk_862 == 0 && (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR);

    if (!isShowingItem && !isCarrying) {
        return;
    }

    Vec3f hands = TooiePoses_GetHands(player, banjo);

    if (isCarrying) {
        player->heldActor->world.pos = hands;
        return;
    }
    if (player->exchangeItemId == EXCH_ITEM_NONE) {
        hands.y -= ITEM_FLOAT_CUT;
    }
    player->giObjectLoading = false;
    Player_DrawGetItemImpl(play, player, &hands, ABS(player->unk_862));
}
