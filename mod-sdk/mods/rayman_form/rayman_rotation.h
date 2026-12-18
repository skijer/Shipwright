// Rotations as unit quaternions, to blend two of them without the shrinking a blended matrix shows.
#ifndef RAYMAN_ROTATION_H
#define RAYMAN_ROTATION_H

#include "rayman_host.h"

typedef struct RaymanQuaternion {
    float w;
    float x;
    float y;
    float z;
} RaymanQuaternion;

// Assumes `rotation` is orthonormal (row-major, no scale).
RaymanQuaternion RaymanRotation_ToQuaternion(const float rotation[3][3]);
void RaymanRotation_FromQuaternion(RaymanQuaternion quaternion, float rotation[3][3]);
// The shorter way from `from` (share 0) to `to` (share 1).
RaymanQuaternion RaymanRotation_Blend(RaymanQuaternion from, RaymanQuaternion to, float share);

#endif
