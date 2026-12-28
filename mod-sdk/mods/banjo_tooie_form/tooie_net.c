#include "tooie_net.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define NET_CHANNEL "banjo_tooie_form.look"
#define NET_VERSION 1
#define MAX_MESSAGE_BYTES 1024
#define LOOK_HEADER_BYTES offsetof(TooieNetLook, bones)
#define TURN_UNIT 127.0f
#define SCALE_UNIT 64.0f
#define TRANSLATION_STEPS_PER_UNIT 64.0f
// A clip whose progress falls by this much in a frame started over.
#define LOOP_DROP 0.5f

_Static_assert(sizeof(TooieNetLook) <= MAX_MESSAGE_BYTES, "a look fits in one message");

typedef enum BoneField {
    BONE_FIELD_TRANSLATION = 1,
    BONE_FIELD_SCALE = 2,
} BoneField;

// How the clip has been playing, measured from frame to frame.
typedef struct ClipPace {
    int32_t animationId;
    float progress;
    float progressPerFrame;
    bool hasLooped;
    bool isMeasured;
} ClipPace;

static const SOHModApi* sApi;
static bool sIsRegistered;
static bool sIsPublished;
static uint32_t sFramesSinceSend;
static ClipPace sPace;

// Peer states are kept by the host; nothing needs to happen when one arrives.
static void IgnoreMessage(const SOHNetMessage* message) {
}

void TooieNet_Register(const SOHModApi* api) {
    sApi = api;
    sIsRegistered = SOH_MOD_API_HAS(api, GetNetPeerState) && SOH_MOD_API_HAS(api, GetNetPeerIdForActor) &&
                    api->RegisterNetChannel(NET_CHANNEL, NET_VERSION, IgnoreMessage);
}

static void FollowPace(const BtPlayerState* state) {
    if (state->animationId != sPace.animationId) {
        sPace = (ClipPace){ state->animationId, state->animationProgress, 0.0f, false, false };
        return;
    }

    float step = state->animationProgress - sPace.progress;

    if (step < -LOOP_DROP) {
        step += 1.0f;
        sPace.hasLooped = true;
    }
    sPace.progressPerFrame = step;
    sPace.progress = state->animationProgress;
    sPace.isMeasured = true;
}

static uint8_t PackShare(float share) {
    return (uint8_t)(CLAMP(share, 0.0f, 1.0f) * 255.0f);
}

static void PackPlacement(const BtModelTransform* transform, float yaw, float out[12]) {
    const float cosine = cosf(yaw);
    const float sine = sinf(yaw);

    for (int32_t column = 0; column < 4; column++) {
        const float* axis = &transform->matrix[column * 4];

        out[column * 3] = axis[0] * cosine - axis[2] * sine;
        out[column * 3 + 1] = axis[1];
        out[column * 3 + 2] = axis[0] * sine + axis[2] * cosine;
    }
}

static uint8_t GetBoneFields(const BtBoneTransform* bone, float translationUnit) {
    const float reach = fmaxf(fabsf(bone->translation[0]), fmaxf(fabsf(bone->translation[1]),
                                                                fabsf(bone->translation[2])));

    return (uint8_t)(((reach > translationUnit) ? BONE_FIELD_TRANSLATION : 0) |
                     ((fabsf(bone->scale[0] - 1.0f) > 1.0f / SCALE_UNIT) ? BONE_FIELD_SCALE : 0));
}

static uint32_t PackBone(const BtBoneTransform* bone, float translationUnit, uint8_t* out) {
    const uint8_t fields = GetBoneFields(bone, translationUnit);
    uint32_t size = 0;

    out[size++] = (uint8_t)bone->boneId;
    out[size++] = fields;
    for (int32_t index = 0; index < 4; index++) {
        out[size++] = (uint8_t)(int8_t)lroundf(CLAMP(bone->rotation[index], -1.0f, 1.0f) * TURN_UNIT);
    }
    if (fields & BONE_FIELD_TRANSLATION) {
        for (int32_t axis = 0; axis < 3; axis++) {
            const float steps = CLAMP(bone->translation[axis] / translationUnit, -32767.0f, 32767.0f);
            const int16_t packed = (int16_t)lroundf(steps);

            memcpy(&out[size], &packed, sizeof(packed));
            size += sizeof(packed);
        }
    }
    if (fields & BONE_FIELD_SCALE) {
        out[size++] = (uint8_t)CLAMP(bone->scale[0] * SCALE_UNIT, 0.0f, 255.0f);
    }
    return size;
}

static void PackBones(const BtBanjo* banjo, TooieNetLook* look) {
    static BtPose sWorn;
    static TooieBonePose sPose;
    uint8_t packed[16];

    if (!bt_banjo_get_pose(banjo, &sWorn) || sWorn.skeletonScale <= 0.0f) {
        return;
    }
    TooieBone_ReadPose(&sWorn, &sPose);
    look->translationUnit = 1.0f / (TRANSLATION_STEPS_PER_UNIT * sWorn.skeletonScale);
    for (uint32_t index = 0; index < sPose.count; index++) {
        const uint32_t size = PackBone(&sPose.bones[index], look->translationUnit, packed);

        if (look->boneBytes + size > TOOIE_NET_BONE_BYTES) {
            return;
        }
        memcpy(&look->bones[look->boneBytes], packed, size);
        look->boneBytes += (uint16_t)size;
    }
}

static void PackLook(const Player* player, const TooieShownBody* body, TooieNetLook* look) {
    const float yaw = player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE * TOOIE_RADIANS_PER_DEGREE;
    const BtModelTransform* transform = &body->mesh->transform;

    look->body.modelId = body->mesh->modelId;
    look->body.animationId = sPace.animationId;
    look->body.progress = sPace.progress;
    PackPlacement(transform, yaw, look->body.placement);
    look->progressPerFrame = sPace.progressPerFrame;
    look->isLooping = sPace.hasLooped;
    look->hasParts = bt_banjo_get_model_parts(body->banjo, &look->parts);
    for (int32_t channel = 0; channel < 4; channel++) {
        look->tint[channel] = PackShare(transform->tintColor[channel]);
        look->light[channel] = PackShare(transform->lightColor[channel]);
    }
    if (body->backpack != NULL &&
        bt_banjo_get_backpack_animation(body->banjo, &look->backpack.animationId, &look->backpack.progress)) {
        look->backpack.modelId = body->backpack->modelId;
        PackPlacement(&body->backpack->transform, yaw, look->backpack.placement);
    }
    if (body->isHostPosed) {
        PackBones(body->banjo, look);
    }
}

void TooieNet_Publish(const Player* player, const TooieShownBody* body) {
    static TooieNetLook sLook;
    BtPlayerState state;

    if (!sIsRegistered || !sApi->IsNetConnected()) {
        return;
    }
    bt_banjo_get_state(body->banjo, &state);
    FollowPace(&state);
    if (++sFramesSinceSend < TOOIE_NET_SEND_FRAMES || !(sPace.isMeasured || body->isHostPosed)) {
        return;
    }
    memset(&sLook, 0, sizeof(sLook));
    PackLook(player, body, &sLook);
    if (sApi->SetNetPeerState(NET_CHANNEL, &sLook, (uint32_t)(LOOK_HEADER_BYTES + sLook.boneBytes))) {
        sIsPublished = true;
        sFramesSinceSend = 0;
    }
}

void TooieNet_Withdraw(void) {
    if (!sIsPublished) {
        return;
    }
    sApi->ClearNetPeerState(NET_CHANNEL);
    sIsPublished = false;
}

bool TooieNet_ReadPeer(const Player* player, TooieNetLook* outLook) {
    if (!sIsRegistered) {
        return false;
    }

    const uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);

    memset(outLook, 0, sizeof(*outLook));
    if (peerId == 0) {
        return false;
    }

    const uint32_t size = sApi->GetNetPeerState(peerId, NET_CHANNEL, outLook, sizeof(*outLook));

    return size >= LOOK_HEADER_BYTES && size <= sizeof(*outLook) && size == LOOK_HEADER_BYTES + outLook->boneBytes;
}

static uint32_t GetPackedBoneSize(uint8_t fields) {
    return 6 + ((fields & BONE_FIELD_TRANSLATION) ? 6 : 0) + ((fields & BONE_FIELD_SCALE) ? 1 : 0);
}

static void UnpackBone(const uint8_t* packed, float translationUnit, BtBoneTransform* bone) {
    const uint8_t fields = packed[1];
    const uint8_t* cursor = &packed[6];
    float turn[4];

    *bone = (BtBoneTransform){ .boneId = packed[0], .scale = { 1.0f, 1.0f, 1.0f } };
    for (int32_t index = 0; index < 4; index++) {
        turn[index] = (int8_t)packed[2 + index] / TURN_UNIT;
    }
    TooieBone_BlendQuaternions(turn, turn, 0.0f, bone->rotation);
    if (fields & BONE_FIELD_TRANSLATION) {
        int16_t steps[3];

        memcpy(steps, cursor, sizeof(steps));
        cursor += sizeof(steps);
        for (int32_t axis = 0; axis < 3; axis++) {
            bone->translation[axis] = steps[axis] * translationUnit;
        }
    }
    if (fields & BONE_FIELD_SCALE) {
        for (int32_t axis = 0; axis < 3; axis++) {
            bone->scale[axis] = *cursor / SCALE_UNIT;
        }
    }
}

static bool HasTurn(const uint8_t* packed) {
    return (packed[2] | packed[3] | packed[4] | packed[5]) != 0;
}

// The bytes come from another player's game: a bone cut short or without a turn ends the list.
void TooieNet_ReadBones(const TooieNetLook* look, TooieBonePose* outPose) {
    uint32_t offset = 0;

    outPose->count = 0;
    while (offset + 2 <= look->boneBytes && outPose->count < BT_MAX_BONES) {
        const uint8_t* packed = &look->bones[offset];
        const uint32_t size = GetPackedBoneSize(packed[1]);

        if (offset + size > look->boneBytes || !HasTurn(packed)) {
            return;
        }
        UnpackBone(packed, look->translationUnit, &outPose->bones[outPose->count++]);
        offset += size;
    }
}

bool TooieNet_GetPlayerColor(const Player* player, Color_RGB8* outColor) {
    return SOH_MOD_API_HAS(sApi, GetNetPlayerColor) && sApi->GetNetPlayerColor(&player->actor, outColor);
}
