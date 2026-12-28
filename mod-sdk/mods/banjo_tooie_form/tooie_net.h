// What a peer's Banjo shows, sent a few times a second over the network room: the model, his clip and frame (or his
// bones while he does as Link), the parts shown and where the model stands from the player.
#ifndef TOOIE_NET_H
#define TOOIE_NET_H

#include "tooie_host.h"
#include "tooie_bone_math.h"

#define TOOIE_NET_SEND_FRAMES 3
// The host carries at most 1024 bytes a message.
#define TOOIE_NET_BONE_BYTES 840

typedef struct TooieNetClip {
    int32_t modelId;
    int32_t animationId;
    float progress;
    // BtModelTransform.matrix without its last row, with the player's yaw taken out.
    float placement[12];
} TooieNetClip;

typedef struct TooieNetLook {
    TooieNetClip body;
    // modelId 0 while the backpack is part of the body.
    TooieNetClip backpack;
    float progressPerFrame;
    float translationUnit;
    BtModelParts parts;
    uint8_t tint[4];
    uint8_t light[4];
    uint8_t hasParts;
    uint8_t isLooping;
    uint16_t boneBytes;
    uint8_t bones[TOOIE_NET_BONE_BYTES];
} TooieNetLook;

typedef struct TooieShownBody {
    const BtBanjo* banjo;
    const BtMesh* mesh;
    // NULL while the backpack is part of the body.
    const BtMesh* backpack;
    bool isHostPosed;
} TooieShownBody;

void TooieNet_Register(const SOHModApi* api);
// Call every frame the local Banjo is drawn.
void TooieNet_Publish(const Player* player, const TooieShownBody* body);
void TooieNet_Withdraw(void);
bool TooieNet_ReadPeer(const Player* player, TooieNetLook* outLook);
void TooieNet_ReadBones(const TooieNetLook* look, TooieBonePose* outPose);
// The player's colour in the network room; false outside of one.
bool TooieNet_GetPlayerColor(const Player* player, Color_RGB8* outColor);

#endif
