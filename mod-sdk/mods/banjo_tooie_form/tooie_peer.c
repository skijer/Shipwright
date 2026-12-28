#include "tooie_peer.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_net.h"
#include "tooie_pose_table.h"
#include "tooie_render.h"
#include "tooie_rom.h"

#define PEER_MAX 32
// Without news for longer than this the clip stops instead of running away.
#define EXTRAPOLATE_FRAMES 10
#define CLIP_END 0.999f
#define PAIR_MODEL 0x62A
#define IDLE_SECONDS 2.0f
// The Breegull Blaster's pair is a white model the game dyes with a palette asset (BtModelPortrait.paletteId).
#define BLASTER_MODEL 0x983
#define BLASTER_PALETTE 0xC3E

typedef struct PeerBanjo {
    const Player* player;
    TooieNetLook look;
    uint32_t drawnFrame;
    uint32_t receivedFrame;
    float shownPlacement[12];
    float fromPlacement[12];
    // Bones slide from one look to the next: only a few arrive each second.
    TooieBonePose from;
    TooieBonePose to;
    TooieBonePose shown;
} PeerBanjo;

static PeerBanjo sPeers[PEER_MAX];
static BtMesh sMesh;

static bool EnsureMesh(void) {
    if (sMesh.triangles == NULL) {
        sMesh.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
        sMesh.capacity = (sMesh.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    }
    return sMesh.triangles != NULL;
}

// The peer's own slot, or the one drawn longest ago.
static PeerBanjo* ClaimPeer(const Player* player) {
    PeerBanjo* oldest = &sPeers[0];

    for (int32_t index = 0; index < PEER_MAX; index++) {
        if (sPeers[index].player == player) {
            return &sPeers[index];
        }
        if (sPeers[index].drawnFrame < oldest->drawnFrame) {
            oldest = &sPeers[index];
        }
    }
    memset(oldest, 0, sizeof(*oldest));
    oldest->player = player;
    return oldest;
}

static void TakeLook(PeerBanjo* peer, const TooieNetLook* look, uint32_t frame) {
    const bool isSameBody = peer->look.body.modelId == look->body.modelId;

    if (memcmp(&peer->look, look, sizeof(*look)) == 0) {
        return;
    }
    peer->look = *look;
    peer->receivedFrame = frame;
    TooieNet_ReadBones(look, &peer->to);
    peer->from = (isSameBody && peer->shown.count == peer->to.count) ? peer->shown : peer->to;
    memcpy(peer->fromPlacement, isSameBody ? peer->shownPlacement : look->body.placement, sizeof(peer->fromPlacement));
}

static void SplitPlacement(const float placement[12], float turn[4], float* scale) {
    float rotation[3][3];

    *scale = fmaxf(sqrtf(SQ(placement[0]) + SQ(placement[1]) + SQ(placement[2])), 0.0001f);
    for (int32_t column = 0; column < 3; column++) {
        for (int32_t row = 0; row < 3; row++) {
            rotation[row][column] = placement[column * 3 + row] / *scale;
        }
    }
    TooieBone_RotationToQuaternion(rotation, turn);
}

static void BlendPlacements(const float from[12], const float to[12], float share, float out[12]) {
    float fromTurn[4];
    float toTurn[4];
    float turn[4];
    float fromScale;
    float toScale;
    float rotation[3][3];

    SplitPlacement(from, fromTurn, &fromScale);
    SplitPlacement(to, toTurn, &toScale);
    TooieBone_BlendQuaternions(fromTurn, toTurn, share, turn);
    TooieBone_QuaternionToRotation(turn, rotation);
    for (int32_t column = 0; column < 3; column++) {
        for (int32_t row = 0; row < 3; row++) {
            out[column * 3 + row] = rotation[row][column] * (fromScale + (toScale - fromScale) * share);
        }
    }
    for (int32_t axis = 9; axis < 12; axis++) {
        out[axis] = from[axis] + (to[axis] - from[axis]) * share;
    }
}

static void BlendBones(PeerBanjo* peer, float share) {
    peer->shown = peer->to;
    for (uint32_t index = 0; index < peer->to.count; index++) {
        const BtBoneTransform* from = &peer->from.bones[index];
        BtBoneTransform* shown = &peer->shown.bones[index];

        TooieBone_BlendQuaternions(from->rotation, shown->rotation, share, shown->rotation);
        for (int32_t axis = 0; axis < 3; axis++) {
            shown->scale[axis] = from->scale[axis] + (shown->scale[axis] - from->scale[axis]) * share;
            shown->translation[axis] =
                from->translation[axis] + (shown->translation[axis] - from->translation[axis]) * share;
        }
    }
}

// The sender's placement turned to where the peer's Link faces now, which arrives more often.
static void PlaceMesh(const TooieNetLook* look, const float placement[12], int16_t yaw, BtModelTransform* transform) {
    const float angle = yaw / TOOIE_BINANG_PER_DEGREE * TOOIE_RADIANS_PER_DEGREE;
    const float cosine = cosf(angle);
    const float sine = sinf(angle);

    memset(transform, 0, sizeof(*transform));
    transform->scale = 1.0f;
    for (int32_t column = 0; column < 4; column++) {
        const float* axis = &placement[column * 3];

        transform->matrix[column * 4] = axis[0] * cosine + axis[2] * sine;
        transform->matrix[column * 4 + 1] = axis[1];
        transform->matrix[column * 4 + 2] = axis[2] * cosine - axis[0] * sine;
        transform->tintColor[column] = look->tint[column] / 255.0f;
        transform->lightColor[column] = look->light[column] / 255.0f;
    }
    transform->matrix[15] = 1.0f;
}

static float Extrapolate(const TooieNetLook* look, float progress, uint32_t frames) {
    const float reached = progress + look->progressPerFrame * MIN(frames, EXTRAPOLATE_FRAMES);

    return look->isLooping ? reached - floorf(reached) : CLAMP(reached, 0.0f, CLIP_END);
}

static void DrawLook(PlayState* play, PeerBanjo* peer, const Color_RGB8* color) {
    const TooieNetLook* look = &peer->look;
    const Actor* actor = &peer->player->actor;
    const uint32_t frames = play->state.frames - peer->receivedFrame;
    const float share = MIN((frames + 1) / (float)TOOIE_NET_SEND_FRAMES, 1.0f);
    BtModelPortrait portrait = { .modelId = look->body.modelId,
                                 .animationId = look->body.animationId,
                                 .progress = Extrapolate(look, look->body.progress, frames),
                                 .paletteId = (look->body.modelId == BLASTER_MODEL) ? BLASTER_PALETTE : 0,
                                 .parts = look->hasParts ? &look->parts : NULL,
                                 .bones = peer->shown.bones };

    BlendBones(peer, share);
    portrait.boneCount = peer->shown.count;
    BlendPlacements(peer->fromPlacement, look->body.placement, share, peer->shownPlacement);
    if (bt_get_posed_model_mesh(&portrait, &sMesh)) {
        PlaceMesh(look, peer->shownPlacement, actor->shape.rot.y, &sMesh.transform);
        TooieRender_DrawMesh(play, &sMesh, actor->world.pos, 0.0f, color);
    }
    if (look->backpack.modelId == 0) {
        return;
    }
    portrait = (BtModelPortrait){ .modelId = look->backpack.modelId,
                                  .animationId = look->backpack.animationId,
                                  .progress = Extrapolate(look, look->backpack.progress, frames) };
    if (bt_get_posed_model_mesh(&portrait, &sMesh)) {
        PlaceMesh(look, look->backpack.placement, actor->shape.rot.y, &sMesh.transform);
        TooieRender_DrawMesh(play, &sMesh, actor->world.pos, 0.0f, color);
    }
}

static void DrawIdle(PlayState* play, const Player* player, const Color_RGB8* color) {
    const BtModelPortrait idle = { .modelId = PAIR_MODEL,
                                   .animationId = TOOIE_ANIM_STAND_IDLE,
                                   .progress = play->gameplayFrames * Tooie_GetDeltaSeconds() / IDLE_SECONDS };

    if (bt_get_posed_model_mesh(&idle, &sMesh)) {
        TooieRender_MakeFacingTransform(player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE, &sMesh.transform);
        TooieRender_DrawMesh(play, &sMesh, player->actor.world.pos, 0.0f, color);
    }
}

void TooiePeer_Draw(PlayState* play, const Player* player) {
    static TooieNetLook sLook;
    Color_RGB8 peerColor;
    const Color_RGB8* color = TooieNet_GetPlayerColor(player, &peerColor) ? &peerColor : NULL;

    // Whoever watches may never have been Banjo, so nothing else has read the ROM.
    if (!TooieRom_LoadOnce() || !EnsureMesh()) {
        return;
    }
    if (!TooieNet_ReadPeer(player, &sLook)) {
        DrawIdle(play, player, color);
        return;
    }

    PeerBanjo* peer = ClaimPeer(player);

    TakeLook(peer, &sLook, play->state.frames);
    peer->drawnFrame = play->state.frames;
    DrawLook(play, peer, color);
}
