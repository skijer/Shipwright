// Eases Rayman from the pose he last showed into a new source of poses (his own Rayman 2 animation, or his parts on
// Link's limbs) over a few frames, so the game taking Link over or giving him back does not pop.
#ifndef RAYMAN_POSE_BLEND_H
#define RAYMAN_POSE_BLEND_H

#include "rayman_anim.h"

typedef struct RaymanShownPose {
    RaymanPose pose;
    int16_t yaw;
} RaymanShownPose;

// Call once a frame; a change of isRetargeted starts a new blend from what was shown last.
void RaymanPoseBlend_Show(const RaymanShownPose* target, bool isRetargeted, RaymanShownPose* shown);
// The next pose shows at once (a respawn, a new scene).
void RaymanPoseBlend_Reset(void);

#endif
