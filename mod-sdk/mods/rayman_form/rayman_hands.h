// Where Rayman's two floating hands are in a pose, for whatever he holds or carries in them.
#ifndef RAYMAN_HANDS_H
#define RAYMAN_HANDS_H

#include "rayman_anim.h"

typedef struct RaymanHands {
    Vec3f right;
    Vec3f left;
} RaymanHands;

// In game units, for Rayman drawn at `position` facing `yaw`; false when the pose lacks a hand.
bool RaymanHands_Find(const RaymanPose* pose, Vec3f position, int16_t yaw, RaymanHands* hands);
Vec3f RaymanHands_GetMiddle(const RaymanHands* hands);

#endif
