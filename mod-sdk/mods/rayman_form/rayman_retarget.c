#include "rayman_retarget.h"

#include <math.h>

#include "rayman_face.h"
#include "rayman_link_skeleton.h"
#include "rayman_moves.h"
#include "rayman_parts.h"
#include "rayman_rotation.h"

// Rayman's head is mostly nose: Link's whole nod tips it face-up or face-down, so it takes this share of the nod.
#define HEAD_NOD_SHARE 0.35f
#define MIN_ANCHOR_HEIGHT 0.05f
#define LIMB_PART_COUNT (RAYMAN_PART_GROUP_COUNT - RAYMAN_PART_RIGHT_HAND)
// Link's hand flips between open and closed in one frame; the glove moves into the new fit over these game frames and
// takes the new shape halfway, where both shapes' boxes share a middle. Entering or leaving first person resizes it
// over as many.
#define HAND_SWAP_FRAMES 5.0f

typedef enum PartShape {
    PART_SHAPE_CLOSED,
    PART_SHAPE_OPEN,
    PART_SHAPE_COUNT,
} PartShape;

// A glove or shoe at Rayman's own size where Link's mesh was: his mesh's middle (in his limb's frame) lands on
// partPoint (in the part's channel frame). Fitted by rayman2-spike/tools/lh_fit.py (out/hands/lh_fit.txt).
typedef struct PartFit {
    Vec3f linkMiddle;
    Vec3f partPoint;
} PartFit;

typedef struct Anchor {
    float turn[3][3];
    Vec3f position;
    int32_t restChannel;
} Anchor;

typedef struct LinkBody {
    RaymanLinkLimbs current;
    RaymanLinkLimbs rest;
} LinkBody;

// Each glove's way from its closed fit (0) to its open one (1), and from its own size (0) to its first-person one (1).
typedef struct HandSwap {
    float openness;
    float firstPersonShare;
    uint32_t lastFrame;
    bool hasFrame;
} HandSwap;

// What each glove and shoe wears this frame, grown by scale around its partPoint.
typedef struct LimbFits {
    PartFit fit[LIMB_PART_COUNT];
    PartShape shape[LIMB_PART_COUNT];
    float scale[LIMB_PART_COUNT];
} LimbFits;

static const uint8_t kAnchorLimbs[RAYMAN_PART_GROUP_COUNT] = {
    PLAYER_LIMB_UPPER, PLAYER_LIMB_HEAD, PLAYER_LIMB_R_HAND, PLAYER_LIMB_L_HAND, PLAYER_LIMB_R_FOOT, PLAYER_LIMB_L_FOOT,
};

// Each part channel's axes in Link's limb frame, axis by axis (rayman2-spike/tools/lh_parts.py ALIGN): Link's fingers
// and Rayman's run along +Z, the left glove and shoe are mirrored objects, and Link's foot points its +Z at the sole.
static const Vec3f kPartAxes[LIMB_PART_COUNT] = {
    { 1.0f, 1.0f, 1.0f },
    { -1.0f, -1.0f, 1.0f },
    { -1.0f, 1.0f, -1.0f },
    { 1.0f, -1.0f, -1.0f },
};

// [child, adult][hand or shoe][Link's hand shape]; a shoe fits the same whatever his hands do.
static const PartFit kFits[2][LIMB_PART_COUNT][PART_SHAPE_COUNT] = {
    {
        { { { -0.002f, -0.006f, 0.099f }, { 0.004f, 0.039f, 0.131f } },
          { { 0.013f, 0.007f, 0.107f }, { 0.045f, 0.04f, 0.162f } } },
        { { { -0.002f, 0.006f, 0.099f }, { -0.004f, 0.039f, 0.131f } },
          { { 0.013f, -0.007f, 0.107f }, { -0.045f, 0.04f, 0.162f } } },
        { { { 0.122f, 0.006f, 0.024f }, { -0.1f, -0.012f, 0.132f } },
          { { 0.122f, 0.006f, 0.024f }, { -0.1f, -0.012f, 0.132f } } },
        { { { 0.122f, 0.006f, 0.024f }, { 0.1f, -0.012f, 0.132f } },
          { { 0.122f, 0.006f, 0.024f }, { 0.1f, -0.012f, 0.132f } } },
    },
    {
        { { { -0.003f, -0.009f, 0.135f }, { 0.016f, 0.047f, 0.145f } },
          { { 0.009f, 0.011f, 0.169f }, { 0.033f, 0.046f, 0.162f } } },
        { { { -0.003f, 0.009f, 0.135f }, { -0.016f, 0.047f, 0.145f } },
          { { 0.009f, -0.011f, 0.169f }, { -0.033f, 0.046f, 0.162f } } },
        { { { 0.197f, 0.003f, 0.052f }, { -0.112f, 0.012f, 0.132f } },
          { { 0.197f, 0.003f, 0.052f }, { -0.112f, 0.012f, 0.132f } } },
        { { { 0.197f, 0.003f, 0.052f }, { 0.112f, 0.012f, 0.132f } },
          { { 0.197f, 0.003f, 0.052f }, { 0.112f, 0.012f, 0.132f } } },
    },
};

// [right, left][shape]: each glove shape's bounding-box middle in its channel frame, measured on the objects' meshes
// (lh_parts.RaymanParts.mesh); the left glove is the right mirrored in x.
static const Vec3f kGloveMiddles[2][PART_SHAPE_COUNT] = {
    { { 0.0279f, 0.0313f, 0.1764f }, { 0.0628f, -0.0163f, 0.2789f } },
    { { -0.0279f, 0.0313f, 0.1764f }, { -0.0628f, -0.0163f, 0.2789f } },
};

// [child, adult][right, left]: in first person Link's hands sit right before the eye, where gloves at Rayman's size
// fill the view and hide the item.
static const float kFirstPersonGloveScales[2][2] = { { 0.6f, 0.35f }, { 0.8f, 0.6f } };

static RaymanPose sRest;
static bool sHasRest;
static HandSwap sHandSwaps[2];
static LimbFits sShownFits;
static bool sHasShownFits;

static Vec3f GetOrigin(const RaymanMatrix* matrix) {
    return (Vec3f){ matrix->m[0][3], matrix->m[1][3], matrix->m[2][3] };
}

static Vec3f Add(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x + b.x, a.y + b.y, a.z + b.z };
}

static Vec3f Subtract(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static Vec3f MultiplyAxes(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x * b.x, a.y * b.y, a.z * b.z };
}

static Vec3f Scale(Vec3f vector, float factor) {
    return (Vec3f){ vector.x * factor, vector.y * factor, vector.z * factor };
}

static Vec3f Turn(const float turn[3][3], Vec3f vector) {
    return (Vec3f){ turn[0][0] * vector.x + turn[0][1] * vector.y + turn[0][2] * vector.z,
                    turn[1][0] * vector.x + turn[1][1] * vector.y + turn[1][2] * vector.z,
                    turn[2][0] * vector.x + turn[2][1] * vector.y + turn[2][2] * vector.z };
}

static void GetRotation(const RaymanMatrix* matrix, float rotation[3][3]) {
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            rotation[row][column] = matrix->m[row][column];
        }
    }
}

// How far Link's limb has turned from rest: now x rest transposed.
static void GetTurnFromRest(const RaymanMatrix* now, const RaymanMatrix* rest, float turn[3][3]) {
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            turn[row][column] = now->m[row][0] * rest->m[column][0] + now->m[row][1] * rest->m[column][1] +
                                now->m[row][2] * rest->m[column][2];
        }
    }
}

static void Multiply(const float a[3][3], const float b[3][3], bool isATransposed, float out[3][3]) {
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            out[row][column] = 0.0f;
            for (int32_t inner = 0; inner < 3; inner++) {
                out[row][column] += (isATransposed ? a[inner][row] : a[row][inner]) * b[inner][column];
            }
        }
    }
}

// Keeps the torso's turn and a share of the head's own turn on top of it.
static void SoftenNod(const float torsoTurn[3][3], float headTurn[3][3]) {
    const RaymanQuaternion still = { 1.0f, 0.0f, 0.0f, 0.0f };
    float nod[3][3];

    Multiply(torsoTurn, headTurn, true, nod);
    RaymanRotation_FromQuaternion(RaymanRotation_Blend(still, RaymanRotation_ToQuaternion(nod), HEAD_NOD_SHARE), nod);
    Multiply(torsoTurn, nod, false, headTurn);
}

static bool LoadRest(void) {
    if (!sHasRest) {
        sHasRest = RaymanAnim_EvaluatePose(RAYMAN_ANIM_IDLE, 0.0f, &sRest);
    }
    return sHasRest;
}

static int32_t FindRestChannel(RaymanPartGroup group) {
    for (uint32_t channel = 0; channel < sRest.channelCount; channel++) {
        const int16_t object = sRest.objectIndex[channel];

        if (RaymanParts_GetGroup(object) == group && RaymanParts_IsAnchor(object)) {
            return (int32_t)channel;
        }
    }
    return -1;
}

static bool IsLimbPart(RaymanPartGroup group) {
    return group >= RAYMAN_PART_RIGHT_HAND;
}

static bool IsHandOpen(const Player* player, RaymanPartGroup group) {
    switch (group) {
        case RAYMAN_PART_RIGHT_HAND:
            return player->rightHandType == PLAYER_MODELTYPE_RH_OPEN;
        case RAYMAN_PART_LEFT_HAND:
            return player->leftHandType == PLAYER_MODELTYPE_LH_OPEN;
        default:
            return false;
    }
}

static PartShape GetShape(bool isOpen) {
    return isOpen ? PART_SHAPE_OPEN : PART_SHAPE_CLOSED;
}

static const PartFit* GetFit(RaymanPartGroup group, PartShape shape) {
    return &kFits[LINK_IS_ADULT ? 1 : 0][group - RAYMAN_PART_RIGHT_HAND][shape];
}

static bool IsHand(RaymanPartGroup group) {
    return group == RAYMAN_PART_RIGHT_HAND || group == RAYMAN_PART_LEFT_HAND;
}

// Player_Draw's first-person limbs (Player_OverrideLimbDrawGameplayFirstPerson) show only Link's arms and hands.
static bool IsFirstPerson(const Player* player) {
    return player->unk_6AD == 2;
}

static float StepShare(float share, bool isOn) {
    const float step = 1.0f / HAND_SWAP_FRAMES;

    return isOn ? fminf(share + step, 1.0f) : fmaxf(share - step, 0.0f);
}

// Steps once per game frame, so a frozen frame holds still; a glove not retargeted last frame starts settled.
static void StepHandSwap(PlayState* play, HandSwap* swap, bool isOpen, bool isFirstPerson) {
    const uint32_t frame = play->gameplayFrames;

    if (!swap->hasFrame || frame - swap->lastFrame > 1) {
        swap->openness = isOpen ? 1.0f : 0.0f;
        swap->firstPersonShare = isFirstPerson ? 1.0f : 0.0f;
    } else if (frame != swap->lastFrame) {
        swap->openness = StepShare(swap->openness, isOpen);
        swap->firstPersonShare = StepShare(swap->firstPersonShare, isFirstPerson);
    }
    swap->lastFrame = frame;
    swap->hasFrame = true;
}

static Vec3f Mix(Vec3f from, Vec3f to, float share) {
    return (Vec3f){ from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share,
                    from.z + (to.z - from.z) * share };
}

// Over the swap the glove's point on Link's hand slides from one fit's to the other's, while the shown shape eases
// from its own fit towards its box middle, reached at the switch.
static PartFit BlendHandFit(RaymanPartGroup group, float openness, PartShape shown) {
    const PartFit* closed = GetFit(group, PART_SHAPE_CLOSED);
    const PartFit* open = GetFit(group, PART_SHAPE_OPEN);
    const PartFit* own = (shown == PART_SHAPE_OPEN) ? open : closed;
    const float switchShare = 1.0f - fabsf(openness - 0.5f) * 2.0f;

    return (PartFit){ Mix(closed->linkMiddle, open->linkMiddle, openness),
                      Mix(own->partPoint, kGloveMiddles[group - RAYMAN_PART_RIGHT_HAND][shown], switchShare) };
}

static void ChooseHandFit(PlayState* play, const Player* player, RaymanPartGroup group, LimbFits* fits) {
    const int32_t part = group - RAYMAN_PART_RIGHT_HAND;
    HandSwap* swap = &sHandSwaps[part];
    const float firstPersonScale = kFirstPersonGloveScales[LINK_IS_ADULT ? 1 : 0][part];

    StepHandSwap(play, swap, IsHandOpen(player, group), IsFirstPerson(player));
    fits->shape[part] = GetShape(swap->openness >= 0.5f);
    fits->fit[part] = BlendHandFit(group, swap->openness, fits->shape[part]);
    fits->scale[part] = 1.0f + (firstPersonScale - 1.0f) * swap->firstPersonShare;
}

static void ChooseLimbFits(PlayState* play, const Player* player, LimbFits* fits) {
    for (int32_t group = RAYMAN_PART_RIGHT_HAND; group < RAYMAN_PART_GROUP_COUNT; group++) {
        const int32_t part = group - RAYMAN_PART_RIGHT_HAND;

        if (IsHand((RaymanPartGroup)group)) {
            ChooseHandFit(play, player, (RaymanPartGroup)group, fits);
            continue;
        }
        fits->fit[part] = *GetFit((RaymanPartGroup)group, PART_SHAPE_CLOSED);
        fits->shape[part] = PART_SHAPE_CLOSED;
        fits->scale[part] = 1.0f;
    }
}

static Vec3f ScaleHeight(Vec3f position, float factor) {
    return (Vec3f){ position.x, position.y, position.z * factor };
}

// Torso and head keep Rayman's own height: Link's limb height is scaled so his rest lands on Rayman's rest.
static Vec3f PlaceBodyAnchor(const LinkBody* link, int32_t limb, const Anchor* anchor) {
    const Vec3f now = GetOrigin(&link->current.limb[limb]);
    const Vec3f rest = GetOrigin(&link->rest.limb[limb]);
    const Vec3f raymanRest = GetOrigin(&sRest.world[anchor->restChannel]);
    const float factor = raymanRest.z / fmaxf(rest.z, MIN_ANCHOR_HEIGHT);

    return Add(ScaleHeight(now, factor), Turn(anchor->turn, Subtract(raymanRest, ScaleHeight(rest, factor))));
}

// The glove or shoe 1:1 on Link's own hand or foot: turned with it, over its middle.
static void PlacePartOnLink(const RaymanMatrix* limb, RaymanPartGroup group, const LimbFits* fits, Anchor* anchor) {
    const int32_t part = group - RAYMAN_PART_RIGHT_HAND;
    const PartFit* fit = &fits->fit[part];
    const Vec3f axes = Scale(kPartAxes[part], fits->scale[part]);
    const RaymanMatrix* partRest = &sRest.world[anchor->restChannel];
    float limbTurn[3][3];

    GetRotation(limb, limbTurn);
    for (int32_t row = 0; row < 3; row++) {
        const Vec3f partRow = MultiplyAxes((Vec3f){ limbTurn[row][0], limbTurn[row][1], limbTurn[row][2] }, axes);

        for (int32_t column = 0; column < 3; column++) {
            anchor->turn[row][column] = partRow.x * partRest->m[column][0] + partRow.y * partRest->m[column][1] +
                                        partRow.z * partRest->m[column][2];
        }
    }
    anchor->position =
        Add(GetOrigin(limb), Turn(limbTurn, Subtract(fit->linkMiddle, MultiplyAxes(axes, fit->partPoint))));
}

static bool FindRestChannels(Anchor* anchors) {
    for (int32_t group = 0; group < RAYMAN_PART_GROUP_COUNT; group++) {
        anchors[group].restChannel = FindRestChannel((RaymanPartGroup)group);
        if (anchors[group].restChannel < 0) {
            return false;
        }
    }
    return true;
}

static bool BuildAnchors(const LinkBody* link, const LimbFits* fits, Anchor* anchors) {
    if (!FindRestChannels(anchors)) {
        return false;
    }

    for (int32_t group = 0; group < RAYMAN_PART_GROUP_COUNT; group++) {
        Anchor* anchor = &anchors[group];
        const int32_t limb = kAnchorLimbs[group];

        if (IsLimbPart((RaymanPartGroup)group)) {
            PlacePartOnLink(&link->current.limb[limb], (RaymanPartGroup)group, fits, anchor);
            continue;
        }
        GetTurnFromRest(&link->current.limb[limb], &link->rest.limb[limb], anchor->turn);
        if (group == RAYMAN_PART_HEAD) {
            SoftenNod(anchors[RAYMAN_PART_TORSO].turn, anchor->turn);
        }
        anchor->position = PlaceBodyAnchor(link, limb, anchor);
    }
    return true;
}

static void PlaceChannel(const Anchor* anchor, uint32_t channel, RaymanMatrix* out) {
    const RaymanMatrix* rest = &sRest.world[channel];
    const Vec3f offset = Subtract(GetOrigin(rest), GetOrigin(&sRest.world[anchor->restChannel]));
    const Vec3f position = Add(anchor->position, Turn(anchor->turn, offset));

    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 3; column++) {
            out->m[row][column] = anchor->turn[row][0] * rest->m[0][column] +
                                  anchor->turn[row][1] * rest->m[1][column] + anchor->turn[row][2] * rest->m[2][column];
        }
    }
    out->m[0][3] = position.x;
    out->m[1][3] = position.y;
    out->m[2][3] = position.z;
}

// On Link's hand the glove takes his hand's shape: a fist around what it holds, or Rayman's relaxed hand for his open
// one.
static int16_t ChooseHand(const LimbFits* fits, RaymanPartGroup group) {
    const bool isOpen = fits->shape[group - RAYMAN_PART_RIGHT_HAND] == PART_SHAPE_OPEN;

    if (group == RAYMAN_PART_RIGHT_HAND) {
        return isOpen ? RAYMAN_HAND_RELAXED_RIGHT : RAYMAN_HAND_FIST_RIGHT;
    }
    return isOpen ? RAYMAN_HAND_RELAXED_LEFT : RAYMAN_HAND_FIST_LEFT;
}

static int16_t ChooseObject(const LimbFits* fits, int16_t restObject, RaymanFace face) {
    const RaymanPartGroup group = RaymanParts_GetGroup(restObject);

    switch (group) {
        case RAYMAN_PART_HEAD:
            return RaymanParts_IsFace(restObject) ? (int16_t)face : restObject;
        case RAYMAN_PART_RIGHT_HAND:
        case RAYMAN_PART_LEFT_HAND:
            return ChooseHand(fits, group);
        default:
            return restObject;
    }
}

Vec3f RaymanRetarget_GetLinkLimbInPart(int16_t object) {
    const RaymanPartGroup group = RaymanParts_GetGroup(object);

    if (!IsLimbPart(group)) {
        return (Vec3f){ 0.0f, 0.0f, 0.0f };
    }

    const int32_t part = group - RAYMAN_PART_RIGHT_HAND;
    const PartShape shape =
        GetShape(object == RAYMAN_HAND_RELAXED_RIGHT || object == RAYMAN_HAND_RELAXED_LEFT);
    const bool isShown = sHasShownFits && sShownFits.shape[part] == shape;
    const PartFit* fit = isShown ? &sShownFits.fit[part] : GetFit(group, shape);
    const float scale = isShown ? sShownFits.scale[part] : 1.0f;

    // Each axis is +1 or -1, so it is its own inverse.
    return Subtract(fit->partPoint, Scale(MultiplyAxes(fit->linkMiddle, kPartAxes[part]), 1.0f / scale));
}

static bool BuildPose(PlayState* play, Player* player, const LimbFits* fits, RaymanPose* pose) {
    static LinkBody sLink;
    Anchor anchors[RAYMAN_PART_GROUP_COUNT];

    if (!LoadRest() || !RaymanLinkSkeleton_GetCurrent(play, player, &sLink.current) ||
        !RaymanLinkSkeleton_GetRest(player, &sLink.rest)) {
        return false;
    }
    if (!BuildAnchors(&sLink, fits, anchors)) {
        return false;
    }

    const RaymanFace face =
        (player == GET_PLAYER(play)) ? RaymanFace_Update(play, player) : RaymanFace_ReadPeer(play, player);

    pose->channelCount = sRest.channelCount;
    for (uint32_t channel = 0; channel < sRest.channelCount; channel++) {
        const int16_t restObject = sRest.objectIndex[channel];

        PlaceChannel(&anchors[RaymanParts_GetGroup(restObject)], channel, &pose->world[channel]);
        pose->objectIndex[channel] = ChooseObject(fits, restObject, face);
    }
    return true;
}

bool RaymanRetarget_BuildPose(PlayState* play, Player* player, RaymanPose* pose) {
    ChooseLimbFits(play, player, &sShownFits);
    sHasShownFits = true;
    return BuildPose(play, player, &sShownFits, pose);
}

bool RaymanRetarget_BuildPeerPose(PlayState* play, Player* player, RaymanPose* pose) {
    LimbFits fits;

    for (int32_t group = RAYMAN_PART_RIGHT_HAND; group < RAYMAN_PART_GROUP_COUNT; group++) {
        const int32_t part = group - RAYMAN_PART_RIGHT_HAND;

        fits.shape[part] = GetShape(IsHandOpen(player, (RaymanPartGroup)group));
        fits.fit[part] = *GetFit((RaymanPartGroup)group, fits.shape[part]);
        fits.scale[part] = 1.0f;
    }
    return BuildPose(play, player, &fits, pose);
}
