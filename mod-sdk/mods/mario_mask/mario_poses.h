#ifndef MARIO_POSES_H
#define MARIO_POSES_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

struct SM64MarioGeometryBuffers;

typedef struct MarioPoseState {
    const void* linkAnimation;
    int16_t marioAnimation;
    int16_t shownFrame;
    float frame;
    Vec3f lastPosition;
    bool hasLastPosition;
} MarioPoseState;

// Poses the puppet Mario as the game poses Link this frame (animation, eyes, hands) and skins him into `geometry`.
// Mario must already stand where Link is.
void MarioPoses_Follow(MarioPoseState* state, Player* player, int32_t marioId,
                       struct SM64MarioGeometryBuffers* geometry);
// Idles, walks or runs by how far `player` moved: a peer's Link animation is not synced.
void MarioPoses_FollowMotion(MarioPoseState* state, Player* player, int32_t marioId,
                             struct SM64MarioGeometryBuffers* geometry);
void MarioPoses_Reset(MarioPoseState* state);

#endif
