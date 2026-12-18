#include "rayman_rotation.h"

#include <math.h>

// Shepperd's method: the largest of w, x, y, z is taken from the trace first, so it stays accurate.
RaymanQuaternion RaymanRotation_ToQuaternion(const float rotation[3][3]) {
    const float trace = rotation[0][0] + rotation[1][1] + rotation[2][2];

    if (trace > 0.0f) {
        const float s = sqrtf(trace + 1.0f) * 2.0f;

        return (RaymanQuaternion){ 0.25f * s, (rotation[2][1] - rotation[1][2]) / s,
                                   (rotation[0][2] - rotation[2][0]) / s, (rotation[1][0] - rotation[0][1]) / s };
    }
    if (rotation[0][0] > rotation[1][1] && rotation[0][0] > rotation[2][2]) {
        const float s = sqrtf(1.0f + rotation[0][0] - rotation[1][1] - rotation[2][2]) * 2.0f;

        return (RaymanQuaternion){ (rotation[2][1] - rotation[1][2]) / s, 0.25f * s,
                                   (rotation[0][1] + rotation[1][0]) / s, (rotation[0][2] + rotation[2][0]) / s };
    }
    if (rotation[1][1] > rotation[2][2]) {
        const float s = sqrtf(1.0f + rotation[1][1] - rotation[0][0] - rotation[2][2]) * 2.0f;

        return (RaymanQuaternion){ (rotation[0][2] - rotation[2][0]) / s, (rotation[0][1] + rotation[1][0]) / s,
                                   0.25f * s, (rotation[1][2] + rotation[2][1]) / s };
    }

    const float s = sqrtf(1.0f + rotation[2][2] - rotation[0][0] - rotation[1][1]) * 2.0f;

    return (RaymanQuaternion){ (rotation[1][0] - rotation[0][1]) / s, (rotation[0][2] + rotation[2][0]) / s,
                               (rotation[1][2] + rotation[2][1]) / s, 0.25f * s };
}

void RaymanRotation_FromQuaternion(RaymanQuaternion q, float rotation[3][3]) {
    rotation[0][0] = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
    rotation[0][1] = 2.0f * (q.x * q.y - q.z * q.w);
    rotation[0][2] = 2.0f * (q.x * q.z + q.y * q.w);
    rotation[1][0] = 2.0f * (q.x * q.y + q.z * q.w);
    rotation[1][1] = 1.0f - 2.0f * (q.x * q.x + q.z * q.z);
    rotation[1][2] = 2.0f * (q.y * q.z - q.x * q.w);
    rotation[2][0] = 2.0f * (q.x * q.z - q.y * q.w);
    rotation[2][1] = 2.0f * (q.y * q.z + q.x * q.w);
    rotation[2][2] = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
}

RaymanQuaternion RaymanRotation_Blend(RaymanQuaternion from, RaymanQuaternion to, float share) {
    const float dot = from.w * to.w + from.x * to.x + from.y * to.y + from.z * to.z;
    const float sign = (dot < 0.0f) ? -1.0f : 1.0f;
    RaymanQuaternion blended = { from.w + (sign * to.w - from.w) * share, from.x + (sign * to.x - from.x) * share,
                                 from.y + (sign * to.y - from.y) * share, from.z + (sign * to.z - from.z) * share };
    const float length = fmaxf(sqrtf(SQ(blended.w) + SQ(blended.x) + SQ(blended.y) + SQ(blended.z)), 0.0001f);

    blended.w /= length;
    blended.x /= length;
    blended.y /= length;
    blended.z /= length;
    return blended;
}
