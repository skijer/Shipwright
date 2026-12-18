#ifndef RAYMAN_ANIM_H
#define RAYMAN_ANIM_H

#include "rayman_host.h"

#define RAYMAN_MAX_CHANNELS 48
#define RAYMAN_NO_OBJECT (-1)

// Row-major affine transform in Rayman 2 space (Z up, metres): m[row][3] is the translation.
typedef struct RaymanMatrix {
    float m[3][4];
} RaymanMatrix;

typedef struct RaymanPose {
    uint32_t channelCount;
    RaymanMatrix world[RAYMAN_MAX_CHANNELS];
    // Index into the family's objects table drawn on the channel this frame, or RAYMAN_NO_OBJECT.
    int16_t objectIndex[RAYMAN_MAX_CHANNELS];
} RaymanPose;

uint16_t RaymanAnim_GetFrameCount(uint16_t shAnim);
float RaymanAnim_GetFramesPerSecond(uint16_t shAnim);
// Poses the animation at a fractional frame; the frame wraps around the animation's length.
bool RaymanAnim_EvaluatePose(uint16_t shAnim, float frame, RaymanPose* pose);

#endif
