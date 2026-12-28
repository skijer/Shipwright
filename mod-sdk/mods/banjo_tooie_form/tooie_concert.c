#include "tooie_concert.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bk_render.h"
#include "bk_retarget.h"
#include "bk_rom.h"
#include "tooie_render.h"

#define CONCERT_BANJO_MODEL 0x355
#define CONCERT_BANJO_ANIMATION 0x7E
#define CONCERT_MUMBO_MODEL 0x3B1
#define CONCERT_MUMBO_ANIMATION 0x79
#define MUMBO_TRANSFORMATION 0xD
// Banjo-Kazooie's clips run at 30 frames a second, like the concert.
#define CLIP_FRAMES_PER_SECOND 30.0f
#define BLEND_FRAMES 6
#define TAKE_OUT_SPEED 2.0f
#define PUT_AWAY_SPEED 2.0f
#define PROP_BONE_MAX 2
#define NO_SELECTOR 0
#define SHOWN 1
#define MUMBO_FACE_SELECTOR 1
// Kazooie alone keeps her own standing pose (Banjo-Tooie's idle) and turns her neck, head and wings as the concert's
// Kazooie does from the moment she starts playing.
#define KAZOOIE_BASE_ANIMATION 0xA4
#define KAZOOIE_REFERENCE_FRAME 720.0f
#define CONCERT_KAZOOIE_HEAD_BONE 108
#define HEAD_HEIGHT_SHARE 0.7f
#define ROTATION_CHANNELS 3
#define CHANNEL_COUNT 9

typedef enum Performer {
    PERFORMER_NONE,
    PERFORMER_PAIR,
    PERFORMER_BANJO,
    PERFORMER_KAZOOIE,
    PERFORMER_MUMBO,
} Performer;

typedef enum Phase {
    PHASE_IDLE,
    PHASE_TAKE_OUT,
    PHASE_PLAY,
    PHASE_PUT_AWAY,
} Phase;

// Frames of the concert clip; a span whose last frame comes first plays backwards.
typedef struct ClipSpan {
    float first;
    float last;
} ClipSpan;

typedef struct Performance {
    uint16_t modelId;
    uint16_t animationId;
    ClipSpan takeOut;
    ClipSpan play;
    ClipSpan putAway;
    // The geo selector showing Mumbo's instrument.
    int16_t selector;
    // The instrument's own bones (ids); 0 ends the list.
    int16_t propBoneIds[PROP_BONE_MAX];
} Performance;

// Kazooie's beak in her mesh: its tip's corner, and from her head's centre to the tip in the reference pose.
typedef struct Beak {
    uint32_t tipTriangle;
    int32_t tipCorner;
    float referenceDirection[3];
} Beak;

typedef struct ConcertAssets {
    uint16_t modelId;
    uint16_t animationId;
    bool isLoaded;
    bool hasFailed;
    BkModel model;
    BkAnimation animation;
} ConcertAssets;

typedef struct Concert {
    Performer performer;
    const Performance* performance;
    ConcertAssets* assets;
    Phase phase;
    ClipSpan span;
    float frame;
    int32_t blendLeft;
    bool isPosed;
    BkBoneSet keptBones;
    BkBoneChannels channels[BK_BONE_MAX];
    BkBoneChannels blendFrom[BK_BONE_MAX];
    BkMatrix bones[BK_BONE_MAX];
    BkMesh mesh;
    BtModelTransform transform;
    float unitsPerVertex;
} Concert;

// The opening concert's clip 0x7E: Banjo takes the banjo out, strums, Kazooie joins on the kazoo, he puts it away.
static const Performance kPairPerformance = { CONCERT_BANJO_MODEL, CONCERT_BANJO_ANIMATION, { 440, 519 },
                                              { 699, 869 },        { 1410, 1478 },          NO_SELECTOR,
                                              { 80, 81 } };
static const Performance kBanjoPerformance = {
    CONCERT_BANJO_MODEL, CONCERT_BANJO_ANIMATION, { 440, 519 }, { 519, 684 }, { 1410, 1478 }, NO_SELECTOR, { 80, 0 }
};
static const Performance kKazooiePerformance = {
    CONCERT_BANJO_MODEL, CONCERT_BANJO_ANIMATION, { 699, 720 }, { 720, 869 }, { 869, 869 }, NO_SELECTOR, { 81, 0 }
};
// Mumbo's clip 0x79 plays the saxophone, the xylophone with mallets, then the violin with its bow; each song takes
// the next of them, the xylophone first.
static const Performance kMumboPerformances[] = {
    { CONCERT_MUMBO_MODEL, CONCERT_MUMBO_ANIMATION, { 180, 200 }, { 200, 370 }, { 200, 180 }, 7, { 63, 65 } },
    { CONCERT_MUMBO_MODEL, CONCERT_MUMBO_ANIMATION, { 393, 410 }, { 410, 590 }, { 410, 393 }, 5, { 66, 0 } },
    { CONCERT_MUMBO_MODEL, CONCERT_MUMBO_ANIMATION, { 40, 60 }, { 60, 180 }, { 185, 191 }, 6, { 0, 0 } },
};
static const TooieInstrument kMumboInstruments[] = { TOOIE_INSTRUMENT_XYLOPHONE, TOOIE_INSTRUMENT_VIOLIN,
                                                     TOOIE_INSTRUMENT_SAXOPHONE };
static const int16_t kMumboPropBoneIds[] = { 63, 65, 66 };
// Banjo-Tooie's pair keeps Kazooie's legs, which the concert's backpack hides.
static const int16_t kPairFoldedBoneIds[] = { 94, 97 };
// Only her neck and head follow the concert: its wing bones do not line up with Banjo-Tooie's and flailed.
static const BkBonePair kKazooieBonePairs[] = { { 107, 108 }, { 108, 42 } };
// Dragon Kazooie has no head bone 42, and the concert head's turn on her neck's last bone throws her head back:
// her neck alone follows.
static const BkBonePair kDragonBonePairs[] = { { 107, 108 } };
// The pair draws its instrument each time the ocarina comes out. The opening's clip has Banjo strumming throughout,
// so it holds no take of Kazooie playing while he rests: the kazoo comes only with the banjo.
static const TooieInstrument kPairInstruments[] = { TOOIE_INSTRUMENT_BANJO_AND_KAZOO, TOOIE_INSTRUMENT_BANJO };

static ConcertAssets sBanjoAssets = { CONCERT_BANJO_MODEL, CONCERT_BANJO_ANIMATION };
static ConcertAssets sMumboAssets = { CONCERT_MUMBO_MODEL, CONCERT_MUMBO_ANIMATION };
static Concert sConcert;
static uint32_t sMumboSongCount;
static TooieConcertCue sLastCue;
static TooieInstrument sPairInstrument = TOOIE_INSTRUMENT_BANJO_AND_KAZOO;
static float sMumboRestHeight;
// The form's own Mumbo, in Banjo-Tooie units: the concert's Mumbo is drawn as tall.
static float sMumboFormHeight;
static BtMesh sFormMesh;
static Beak sBeak;
// The mesh's vertices above this height belong to Kazooie's head (Banjo-Tooie units, reference pose).
static float sHeadHeight;
static BtPose sSkeleton;
static BtPose sKazooieBase;
static BkMatrix sKazooieReference[BK_BONE_MAX];
static BtBoneTransform sBoneTransforms[BT_MAX_BONES];

static bool EnsureAssets(ConcertAssets* assets) {
    if (assets->isLoaded || assets->hasFailed) {
        return assets->isLoaded;
    }
    assets->isLoaded =
        BkModel_Load(&assets->model, assets->modelId) && BkAnimation_Load(&assets->animation, assets->animationId);
    assets->hasFailed = !assets->isLoaded;
    return assets->isLoaded;
}

static int32_t FindModelBoneIndex(const BkModel* model, int32_t boneId) {
    for (uint16_t index = 0; index < model->boneCount; index++) {
        if (BkModel_GetBone(model, index).boneId == boneId) {
            return index;
        }
    }
    return -1;
}

static bool IsOwnProp(const Performance* performance, int16_t boneId) {
    for (int32_t index = 0; index < PROP_BONE_MAX; index++) {
        if (performance->propBoneIds[index] == boneId) {
            return true;
        }
    }
    return false;
}

static void AddBoneById(const BkModel* model, BkBoneSet* set, int32_t boneId) {
    const int32_t index = FindModelBoneIndex(model, boneId);

    if (index >= 0) {
        BkBoneSet_Add(set, index);
    }
}

// Mumbo shows his whole body with this song's instrument; the others show only their instruments.
static BkBoneSet ChooseKeptBones(Performer performer, const Performance* performance, const BkModel* model) {
    BkBoneSet kept = { 0 };

    if (performer != PERFORMER_MUMBO) {
        for (int32_t index = 0; index < PROP_BONE_MAX && performance->propBoneIds[index] != 0; index++) {
            AddBoneById(model, &kept, performance->propBoneIds[index]);
        }
        return kept;
    }
    for (uint16_t index = 0; index < model->boneCount; index++) {
        BkBoneSet_Add(&kept, index);
    }
    for (size_t index = 0; index < ARRAY_COUNT(kMumboPropBoneIds); index++) {
        const int32_t boneIndex = FindModelBoneIndex(model, kMumboPropBoneIds[index]);

        if (boneIndex >= 0 && !IsOwnProp(performance, kMumboPropBoneIds[index])) {
            kept.words[boneIndex / 32] &= ~(1u << (boneIndex % 32));
        }
    }
    return kept;
}

static Performer ChoosePerformer(const BtBanjo* banjo) {
    BtPlayerState state;

    switch (bt_banjo_get_character(banjo)) {
        case BT_CHARACTER_BANJO_KAZOOIE:
            return PERFORMER_PAIR;
        case BT_CHARACTER_BANJO:
            return PERFORMER_BANJO;
        case BT_CHARACTER_KAZOOIE:
            return PERFORMER_KAZOOIE;
        case BT_CHARACTER_TRANSFORMED:
            bt_banjo_get_state(banjo, &state);
            return (state.transformation == MUMBO_TRANSFORMATION) ? PERFORMER_MUMBO : PERFORMER_NONE;
        default:
            return PERFORMER_NONE;
    }
}

// The song Mumbo plays now: the first takes the xylophone, each next one the next instrument.
static uint32_t GetMumboSong(void) {
    return (MAX(sMumboSongCount, 1) - 1) % ARRAY_COUNT(kMumboPerformances);
}

// A song starts when Link takes the ocarina out, with or without the Banjo-Kazooie ROM: Mumbo takes his next
// instrument and the pair draws its own.
static void StartSong(const BtBanjo* banjo, TooieConcertCue cue) {
    const bool isNewSong = cue == TOOIE_CONCERT_START && sLastCue != TOOIE_CONCERT_START;

    sLastCue = cue;
    if (!isNewSong) {
        return;
    }
    switch (ChoosePerformer(banjo)) {
        case PERFORMER_MUMBO:
            sMumboSongCount++;
            break;
        case PERFORMER_PAIR:
            sPairInstrument = kPairInstruments[rand() % ARRAY_COUNT(kPairInstruments)];
            break;
        default:
            break;
    }
}

static const Performance* ChoosePerformance(Performer performer) {
    switch (performer) {
        case PERFORMER_PAIR:
            return (sPairInstrument == TOOIE_INSTRUMENT_BANJO) ? &kBanjoPerformance : &kPairPerformance;
        case PERFORMER_BANJO:
            return &kBanjoPerformance;
        case PERFORMER_KAZOOIE:
            return &kKazooiePerformance;
        case PERFORMER_MUMBO:
            return &kMumboPerformances[GetMumboSong()];
        default:
            return NULL;
    }
}

static void SampleClip(float frame, BkBoneChannels* out) {
    BkAnimation_Sample(&sConcert.assets->animation, frame, out);
}

static float LerpAngle(float from, float to, float amount) {
    const float turn = fmodf(to - from + 540.0f, 360.0f) - 180.0f;

    return from + turn * amount;
}

// Eases from the pose before a jump in the clip (a loop, the switch to putting away) into the new frames.
static void BlendFromJump(BkBoneChannels* channels) {
    const float amount = 1.0f - (float)sConcert.blendLeft / (BLEND_FRAMES + 1);

    for (int32_t bone = 0; bone < BK_BONE_MAX; bone++) {
        float* to = channels[bone].values;
        const float* from = sConcert.blendFrom[bone].values;

        for (int32_t channel = 0; channel < CHANNEL_COUNT; channel++) {
            to[channel] = (channel < ROTATION_CHANNELS) ? LerpAngle(from[channel], to[channel], amount)
                                                        : from[channel] + (to[channel] - from[channel]) * amount;
        }
    }
    sConcert.blendLeft--;
}

static void JumpTo(ClipSpan span) {
    memcpy(sConcert.blendFrom, sConcert.channels, sizeof(sConcert.channels));
    sConcert.blendLeft = BLEND_FRAMES;
    sConcert.span = span;
    sConcert.frame = span.first;
}

static float GetPhaseSpeed(Phase phase) {
    switch (phase) {
        case PHASE_TAKE_OUT:
            return TAKE_OUT_SPEED;
        case PHASE_PUT_AWAY:
            return PUT_AWAY_SPEED;
        default:
            return 1.0f;
    }
}

// True once the span's last frame is reached; the clock stays there.
static bool AdvanceClock(float frames) {
    const ClipSpan span = sConcert.span;
    const float direction = (span.last >= span.first) ? 1.0f : -1.0f;

    sConcert.frame += direction * frames;
    if ((sConcert.frame - span.last) * direction < 0.0f) {
        return false;
    }
    sConcert.frame = span.last;
    return true;
}

static void FollowCue(TooieConcertCue cue) {
    if (cue == TOOIE_CONCERT_END && sConcert.phase != PHASE_PUT_AWAY) {
        sConcert.phase = PHASE_PUT_AWAY;
        JumpTo(sConcert.performance->putAway);
    }
}

static void AdvancePerformance(void) {
    const float frames = Tooie_GetDeltaSeconds() * CLIP_FRAMES_PER_SECOND * GetPhaseSpeed(sConcert.phase);

    if (!AdvanceClock(frames)) {
        return;
    }
    switch (sConcert.phase) {
        case PHASE_TAKE_OUT:
        case PHASE_PLAY:
            sConcert.phase = PHASE_PLAY;
            JumpTo(sConcert.performance->play);
            break;
        case PHASE_PUT_AWAY:
            break;
        default:
            sConcert.phase = PHASE_IDLE;
            break;
    }
}

static void PoseConcertBones(void) {
    BkBoneChannels sampled[BK_BONE_MAX];

    SampleClip(sConcert.frame, sampled);
    if (sConcert.blendLeft > 0) {
        BlendFromJump(sampled);
    }
    memcpy(sConcert.channels, sampled, sizeof(sampled));
    BkModel_ComputeBoneMatrices(&sConcert.assets->model, sConcert.channels, sConcert.bones);
}

static void FoldBones(BtBoneTransform* transforms, uint32_t count, const int16_t* boneIds, size_t boneCount) {
    for (uint32_t index = 0; index < count; index++) {
        for (size_t fold = 0; fold < boneCount; fold++) {
            if (transforms[index].boneId == boneIds[fold]) {
                memset(transforms[index].scale, 0, sizeof(transforms[index].scale));
            }
        }
    }
}

static bool PoseBanjo(BtBanjo* banjo) {
    if (!bt_banjo_get_pose(banjo, &sSkeleton)) {
        return false;
    }

    const uint32_t count = BkRetarget_Solve(&sConcert.assets->model, sConcert.bones, &sSkeleton, sBoneTransforms);
    const bool isKazooieOut = sConcert.performance == &kPairPerformance;

    if (isKazooieOut) {
        FoldBones(sBoneTransforms, count, kPairFoldedBoneIds, ARRAY_COUNT(kPairFoldedBoneIds));
    }
    if (!bt_banjo_play_bone_pose(banjo, sBoneTransforms, count)) {
        return false;
    }
    bt_banjo_set_pose_kazooie_out(banjo, isKazooieOut);
    sConcert.unitsPerVertex = BkRetarget_GetUnitScale(&sConcert.assets->model, &sSkeleton) / BK_RENDER_PRECISION;
    return true;
}

static void ReadModelJoint(int32_t boneIndex, const BkMatrix* bones, float out[3]) {
    const BkBone bone = BkModel_GetBone(&sConcert.assets->model, (uint16_t)boneIndex);
    const BkMatrix* matrix = &bones[boneIndex];

    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = bone.pivot[0] * (*matrix)[0][axis] + bone.pivot[1] * (*matrix)[1][axis] +
                    bone.pivot[2] * (*matrix)[2][axis] + (*matrix)[3][axis];
    }
}

static bool ReadFormMesh(const BtBanjo* banjo) {
    if (sFormMesh.triangles == NULL) {
        sFormMesh.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
        sFormMesh.capacity = (sFormMesh.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    }
    return bt_banjo_get_mesh(banjo, &sFormMesh) && sFormMesh.triangleCount > 0;
}

static const float* GetMeshCorner(uint32_t triangle, int32_t corner) {
    return sFormMesh.triangles[triangle].vertices[corner].position;
}

// The centre of the head's vertices to the beak's tip.
static bool MeasureBeakDirection(float out[3]) {
    float centre[3] = { 0.0f, 0.0f, 0.0f };
    uint32_t count = 0;

    for (uint32_t triangle = 0; triangle < sFormMesh.triangleCount; triangle++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = GetMeshCorner(triangle, corner);

            if (position[1] > sHeadHeight) {
                centre[0] += position[0];
                centre[1] += position[1];
                centre[2] += position[2];
                count++;
            }
        }
    }
    if (count == 0 || sBeak.tipTriangle >= sFormMesh.triangleCount) {
        return false;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        out[axis] = GetMeshCorner(sBeak.tipTriangle, sBeak.tipCorner)[axis] - centre[axis] / count;
    }
    return true;
}

// The models face +Z: the beak's tip is the head's foremost vertex.
static bool FindBeak(void) {
    float lowest = INFINITY;
    float highest = -INFINITY;
    float foremost = -INFINITY;

    for (uint32_t triangle = 0; triangle < sFormMesh.triangleCount; triangle++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            lowest = fminf(lowest, GetMeshCorner(triangle, corner)[1]);
            highest = fmaxf(highest, GetMeshCorner(triangle, corner)[1]);
        }
    }
    sHeadHeight = lowest + (highest - lowest) * HEAD_HEIGHT_SHARE;
    for (uint32_t triangle = 0; triangle < sFormMesh.triangleCount; triangle++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = GetMeshCorner(triangle, corner);

            if (position[1] > sHeadHeight && position[2] > foremost) {
                foremost = position[2];
                sBeak.tipTriangle = triangle;
                sBeak.tipCorner = corner;
            }
        }
    }
    return MeasureBeakDirection(sBeak.referenceDirection);
}

static void Normalise(float vector[3]) {
    const float length = fmaxf(sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]), 1e-6f);

    for (int32_t axis = 0; axis < 3; axis++) {
        vector[axis] /= length;
    }
}

// The shortest rotation taking one unit vector onto another (Rodrigues).
static void RotateBetween(const float from[3], const float to[3], float out[3][3]) {
    const float axis[3] = { from[1] * to[2] - from[2] * to[1], from[2] * to[0] - from[0] * to[2],
                            from[0] * to[1] - from[1] * to[0] };
    const float cosine = from[0] * to[0] + from[1] * to[1] + from[2] * to[2];
    const float scale = 1.0f / fmaxf(1.0f + cosine, 1e-6f);
    const float cross[3][3] = { { 0.0f, -axis[2], axis[1] }, { axis[2], 0.0f, -axis[0] }, { -axis[1], axis[0], 0.0f } };

    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            float squared = 0.0f;

            for (int32_t k = 0; k < 3; k++) {
                squared += cross[row][k] * cross[k][column];
            }
            out[row][column] = (row == column ? 1.0f : 0.0f) + cross[row][column] + squared * scale;
        }
    }
}

// The kazoo's mouthpiece is its corner nearest the concert Kazooie's head.
static void FindMouthpiece(int32_t concertHead, float out[3]) {
    float head[3];
    float nearest = INFINITY;

    ReadModelJoint(concertHead, sKazooieReference, head);
    for (uint32_t index = 0; index < sConcert.mesh.triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = sConcert.mesh.triangles[index].corners[corner].position;
            const float distance = (position[0] - head[0]) * (position[0] - head[0]) +
                                   (position[1] - head[1]) * (position[1] - head[1]) +
                                   (position[2] - head[2]) * (position[2] - head[2]);

            if (distance < nearest) {
                nearest = distance;
                memcpy(out, position, sizeof(float) * 3);
            }
        }
    }
}

// Kazooie's beak holds the kazoo: as the concert's reference frame holds it, its mouthpiece on her beak's tip, turned
// as her beak turned since.
static void MoveKazooToBeak(float unitScale) {
    const int32_t concertHead = FindModelBoneIndex(&sConcert.assets->model, CONCERT_KAZOOIE_HEAD_BONE);
    float mouthpiece[3];
    float direction[3];
    float from[3];
    float turn[3][3];

    if (concertHead < 0 || !MeasureBeakDirection(direction)) {
        sConcert.mesh.triangleCount = 0;
        return;
    }
    FindMouthpiece(concertHead, mouthpiece);
    memcpy(from, sBeak.referenceDirection, sizeof(from));
    Normalise(from);
    Normalise(direction);
    RotateBetween(from, direction, turn);

    const float* tip = GetMeshCorner(sBeak.tipTriangle, sBeak.tipCorner);

    for (uint32_t index = 0; index < sConcert.mesh.triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            float* position = sConcert.mesh.triangles[index].corners[corner].position;
            const float offset[3] = { (position[0] - mouthpiece[0]) * unitScale,
                                      (position[1] - mouthpiece[1]) * unitScale,
                                      (position[2] - mouthpiece[2]) * unitScale };

            for (int32_t axis = 0; axis < 3; axis++) {
                position[axis] =
                    tip[axis] + turn[axis][0] * offset[0] + turn[axis][1] * offset[1] + turn[axis][2] * offset[2];
            }
        }
    }
}

static bool StartKazooie(BtBanjo* banjo) {
    BkBoneChannels reference[BK_BONE_MAX];

    if (!bt_banjo_play_pose(banjo, KAZOOIE_BASE_ANIMATION, 0.0f, false) || !bt_banjo_get_pose(banjo, &sKazooieBase) ||
        !ReadFormMesh(banjo) || !FindBeak()) {
        return false;
    }
    SampleClip(KAZOOIE_REFERENCE_FRAME, reference);
    BkModel_ComputeBoneMatrices(&sConcert.assets->model, reference, sKazooieReference);
    return true;
}

static bool PoseKazooie(BtBanjo* banjo) {
    const bool isDragon = bt_is_dragon_kazooie();
    const BkDeltaRetarget source = { &sConcert.assets->model, sConcert.bones, sKazooieReference,
                                     isDragon ? kDragonBonePairs : kKazooieBonePairs,
                                     isDragon ? ARRAY_COUNT(kDragonBonePairs) : ARRAY_COUNT(kKazooieBonePairs) };
    const uint32_t count = BkRetarget_SolveDeltas(&source, &sKazooieBase, sBoneTransforms);

    if (!bt_banjo_play_bone_pose(banjo, sBoneTransforms, count) || !ReadFormMesh(banjo)) {
        return false;
    }
    MoveKazooToBeak(BkRetarget_GetUnitScale(&sConcert.assets->model, &sKazooieBase));
    sConcert.unitsPerVertex = 1.0f / BK_RENDER_PRECISION;
    return true;
}

static float MeasureHeight(const BkMesh* mesh) {
    float lowest = INFINITY;
    float highest = -INFINITY;

    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            lowest = fminf(lowest, mesh->triangles[index].corners[corner].position[1]);
            highest = fmaxf(highest, mesh->triangles[index].corners[corner].position[1]);
        }
    }
    return (highest > lowest) ? highest - lowest : 0.0f;
}

static void BuildMesh(BkMatrix* bones) {
    int16_t selectors[BK_SELECTOR_COUNT] = { 0 };
    const int16_t selector = sConcert.performance->selector;
    const BkPosedModel posed = { &sConcert.assets->model, bones, selectors, &sConcert.keptBones };

    selectors[MUMBO_FACE_SELECTOR] = SHOWN;
    if (selector != NO_SELECTOR) {
        selectors[selector] = SHOWN;
    }
    BkMesh_Build(&sConcert.mesh, &posed);
}

// Mumbo's height in his rest pose without instruments, measured once, to size him as the form's Mumbo.
static float GetMumboRestHeight(void) {
    if (sMumboRestHeight > 0.0f) {
        return sMumboRestHeight;
    }

    BkBoneChannels rest[BK_BONE_MAX];
    BkBoneSet body =
        ChooseKeptBones(PERFORMER_MUMBO, &kMumboPerformances[ARRAY_COUNT(kMumboPerformances) - 1], &sMumboAssets.model);
    const int16_t faceOnly[BK_SELECTOR_COUNT] = { [MUMBO_FACE_SELECTOR] = SHOWN };
    const BkPosedModel posed = { &sMumboAssets.model, sConcert.bones, faceOnly, &body };

    for (int32_t bone = 0; bone < BK_BONE_MAX; bone++) {
        for (int32_t channel = 0; channel < CHANNEL_COUNT; channel++) {
            rest[bone].values[channel] = (channel >= 3 && channel < 6) ? 1.0f : 0.0f;
        }
    }
    BkModel_ComputeBoneMatrices(&sMumboAssets.model, rest, sConcert.bones);
    BkMesh_Build(&sConcert.mesh, &posed);
    sMumboRestHeight = MeasureHeight(&sConcert.mesh);
    return sMumboRestHeight;
}

static bool PoseMumbo(Player* player) {
    const float restHeight = GetMumboRestHeight();

    if (restHeight <= 0.0f) {
        return false;
    }
    PoseConcertBones();
    TooieRender_MakeFacingTransform(player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE, &sConcert.transform);
    sConcert.unitsPerVertex = sMumboFormHeight / (restHeight * BK_RENDER_PRECISION);
    BuildMesh(sConcert.bones);
    return true;
}

static float MeasureFormHeight(const BtBanjo* banjo) {
    float lowest = INFINITY;
    float highest = -INFINITY;

    if (!ReadFormMesh(banjo)) {
        return 0.0f;
    }
    for (uint32_t index = 0; index < sFormMesh.triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            lowest = fminf(lowest, sFormMesh.triangles[index].vertices[corner].position[1]);
            highest = fmaxf(highest, sFormMesh.triangles[index].vertices[corner].position[1]);
        }
    }
    return (highest > lowest) ? (highest - lowest) * sFormMesh.transform.scale : 0.0f;
}

static ConcertAssets* FindAssets(uint16_t modelId) {
    return (modelId == CONCERT_MUMBO_MODEL) ? &sMumboAssets : &sBanjoAssets;
}

static bool StartPerformance(Performer performer, BtBanjo* banjo) {
    const Performance* performance = ChoosePerformance(performer);
    ConcertAssets* assets = (performance != NULL) ? FindAssets(performance->modelId) : NULL;

    if (assets == NULL || !EnsureAssets(assets)) {
        return false;
    }
    sConcert.performer = performer;
    sConcert.performance = performance;
    sConcert.assets = assets;
    sConcert.phase = PHASE_TAKE_OUT;
    sConcert.span = performance->takeOut;
    sConcert.frame = performance->takeOut.first;
    sConcert.blendLeft = 0;
    sConcert.keptBones = ChooseKeptBones(performer, performance, &assets->model);
    switch (performer) {
        case PERFORMER_KAZOOIE:
            return StartKazooie(banjo);
        case PERFORMER_MUMBO:
            sMumboFormHeight = MeasureFormHeight(banjo);
            return sMumboFormHeight > 0.0f;
        default:
            return true;
    }
}

static bool PoseBody(Player* player, BtBanjo* banjo) {
    if (sConcert.performer == PERFORMER_MUMBO) {
        return PoseMumbo(player);
    }
    PoseConcertBones();
    bt_banjo_set_facing(banjo, player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE);
    BuildMesh(sConcert.performer == PERFORMER_KAZOOIE ? sKazooieReference : sConcert.bones);

    const bool isPosed = (sConcert.performer == PERFORMER_KAZOOIE) ? PoseKazooie(banjo) : PoseBanjo(banjo);

    return isPosed && bt_banjo_get_model_transform(banjo, &sConcert.transform);
}

bool TooieConcert_Follow(Player* player, BtBanjo* banjo, TooieConcertCue cue) {
    StartSong(banjo, cue);
    if (cue == TOOIE_CONCERT_NONE || !BkRom_LoadOnce()) {
        sConcert.phase = PHASE_IDLE;
        return false;
    }

    const Performer performer = ChoosePerformer(banjo);

    if (performer == PERFORMER_NONE) {
        sConcert.phase = PHASE_IDLE;
        return false;
    }
    if (sConcert.phase == PHASE_IDLE || performer != sConcert.performer ||
        ChoosePerformance(performer) != sConcert.performance) {
        if (cue == TOOIE_CONCERT_END || !StartPerformance(performer, banjo)) {
            sConcert.phase = PHASE_IDLE;
            return false;
        }
    } else {
        FollowCue(cue);
        AdvancePerformance();
    }
    sConcert.isPosed = PoseBody(player, banjo);
    if (!sConcert.isPosed) {
        sConcert.phase = PHASE_IDLE;
    }
    return sConcert.isPosed;
}

bool TooieConcert_Draw(PlayState* play, Player* player) {
    if (!sConcert.isPosed) {
        sConcert.phase = PHASE_IDLE;
        return false;
    }
    sConcert.isPosed = false;

    const Vec3f position = player->actor.world.pos;
    uint8_t tint[3];
    MtxF matrix;
    const BkRenderPlacement placement = { &matrix, tint };

    TooieRender_ComputeTint(play, position, &sConcert.transform, tint);
    TooieRender_MakeModelMatrix(position, &sConcert.transform, sConcert.unitsPerVertex, &matrix);
    BkRender_DrawMesh(play, &sConcert.mesh, &sConcert.assets->model, &placement);
    return sConcert.performer == PERFORMER_MUMBO;
}

void TooieConcert_Reset(void) {
    sConcert.phase = PHASE_IDLE;
    sConcert.isPosed = false;
    sLastCue = TOOIE_CONCERT_NONE;
}

TooieInstrument TooieConcert_GetInstrument(const BtBanjo* banjo) {
    switch (ChoosePerformer(banjo)) {
        case PERFORMER_PAIR:
            return sPairInstrument;
        case PERFORMER_BANJO:
            return TOOIE_INSTRUMENT_BANJO;
        case PERFORMER_KAZOOIE:
            return TOOIE_INSTRUMENT_KAZOO;
        case PERFORMER_MUMBO:
            return kMumboInstruments[GetMumboSong()];
        default:
            return TOOIE_INSTRUMENT_NONE;
    }
}

int32_t TooieConcert_GetShownInstrument(void) {
    const Performance* performance = sConcert.performance;

    if (sConcert.phase == PHASE_IDLE || performance == NULL) {
        return TOOIE_INSTRUMENT_NONE;
    }
    if (performance == &kPairPerformance) {
        return TOOIE_INSTRUMENT_BANJO_AND_KAZOO;
    }
    if (performance == &kBanjoPerformance) {
        return TOOIE_INSTRUMENT_BANJO;
    }
    if (performance == &kKazooiePerformance) {
        return TOOIE_INSTRUMENT_KAZOO;
    }
    return kMumboInstruments[performance - kMumboPerformances];
}
