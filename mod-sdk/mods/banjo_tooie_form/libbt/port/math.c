#include "generated/entrypoints.h"

#include <math.h>

#include "port.h"
#include "../decomp/include/core1/1E2B200.h"
#include "../decomp/include/core2/1ECB9F0.h"

/*
 * Native versions of the hand-written trig in core1 (asm/core1/1E2B200.s) and core2
 * (asm/core2/1ECB9F0.s). The ROM uses lookup tables; libm gives the same curves to within
 * the tables' interpolation error. Angles are degrees unless the name says radians.
 */
#define PI_F 3.14159265358979323846f
#define DEGREES_PER_RADIAN (180.0f / PI_F)

static f32 cachedCosine;
static f32 cachedSine;

static f32 CacheSineCosine(f32 radians)
{
    cachedSine = sinf(radians);
    cachedCosine = cosf(radians);
    return cachedCosine;
}

/* Wraps into [0, period) the way the ROM does: truncate, subtract, then fix negatives. */
static f32 WrapAngle(f32 angle, f32 period)
{
    f32 wrapped = angle - (f32)(s32)(angle / period) * period;
    return wrapped < 0.0f ? wrapped + period : wrapped;
}

f32 ml_normalizeAngle_f(f32 angle)
{
    return WrapAngle(angle, 360.0f);
}

f32 ml_absNormalizeAngle_f(f32 angle)
{
    f32 wrapped = angle - (f32)(s32)(angle / 360.0f) * 360.0f;
    if (wrapped >= 180.0f) {
        return wrapped - 360.0f;
    }
    if (wrapped < -180.0f) {
        return wrapped + 360.0f;
    }
    return wrapped;
}

f32 ml_cosf(f32 degrees)
{
    return CacheSineCosine(degrees / DEGREES_PER_RADIAN);
}

f32 ml_cos2f(void)
{
    return cachedCosine;
}

f32 ml_sinf(void)
{
    return cachedSine;
}

f32 ml_sin2f(f32 degrees)
{
    CacheSineCosine(degrees / DEGREES_PER_RADIAN);
    return cachedSine;
}

f32 func_80013798(f32 radians)
{
    return CacheSineCosine(radians);
}

f32 func_800137D4(f32 radians)
{
    CacheSineCosine(radians);
    return cachedSine;
}

f32 func_800138BC(f32 radians)
{
    return cosf(radians);
}

f32 func_800138D0(f32 degrees)
{
    return cosf(degrees / DEGREES_PER_RADIAN);
}

f32 func_8001395C(f32 radians)
{
    return sinf(radians);
}

f32 func_80013970(f32 degrees)
{
    return sinf(degrees / DEGREES_PER_RADIAN);
}

f32 func_800139F8(f32 degrees)
{
    f32 cosine = CacheSineCosine(degrees / DEGREES_PER_RADIAN);
    if (cosine != 0.0f) {
        return cachedSine / cosine;
    }
    return cachedSine < 0.0f ? -INFINITY : INFINITY;
}

/* A sine measured as |a x b| / (|a| |b|) can round a hair past 1, which asinf turns into NaN, and the player's
   yaw with it (a clamber trail over a top edge did). */
static f32 ClampedAsin(f32 value)
{
    return asinf(fminf(fmaxf(value, -1.0f), 1.0f));
}

f32 func_80013AA0(f32 value)
{
    return ClampedAsin(value);
}

f32 func_80013AAC(f32 value)
{
    return ClampedAsin(value) * DEGREES_PER_RADIAN;
}

f32 func_80013A5C(f32 value)
{
    return PI_F / 2.0f - ClampedAsin(value);
}

f32 func_80013A7C(f32 value)
{
    return 90.0f - ClampedAsin(value) * DEGREES_PER_RADIAN;
}

/* Heading in [0, 360) of the vector (x, z): 0 along +z, 90 along +x. */
f32 func_80013B70(f32 x, f32 z, f32 length)
{
    if (x == 0.0f) {
        return z >= 0.0f ? 0.0f : 180.0f;
    }
    if (z == 0.0f) {
        return x > 0.0f ? 90.0f : 270.0f;
    }
    f32 heading = asinf(x / length) * DEGREES_PER_RADIAN;
    if (z < 0.0f) {
        heading = 180.0f - heading;
    }
    return heading < 0.0f ? heading + 360.0f : heading;
}

f32 func_80013B7C(f32 x, f32 z)
{
    return func_80013B70(x, z, sqrtf(x * x + z * z));
}

f32 func_80013C48(f32 x, f32 z)
{
    return func_80013B7C(x, z) * 0.1745329201f;
}

f32 mlAbsF(f32 value)
{
    return fabsf(value);
}

f32 func_800F2108(f32 value)
{
    if (value == 0.0f) {
        return 0.0f;
    }
    return signbit(value) ? -1.0f : 1.0f;
}

/* core2/1ECA640: |value| mapped from 0..1 onto low..high, keeping the sign (0 stays 0). */
f32 func_800F122C(f32 value, f32 low, f32 high)
{
    f32 sign = func_800F2108(value);
    return sign * ((high - low) * (value * sign) + low);
}

f32 func_800F212C(f32 first, f32 second)
{
    return fabsf(first) < fabsf(second) ? first : second;
}

f32 func_800F214C(f32 value, f32 threshold)
{
    return fabsf(value) < threshold ? 0.0f : value;
}

/* Zeroes each component of a vec3 whose magnitude is below the threshold. */
s32 func_800F2168(f32* vector, f32 threshold)
{
    for (int axis = 0; axis < 3; axis++) {
        if (fabsf(vector[axis]) < threshold) {
            vector[axis] = 0.0f;
        }
    }
    return 0;
}

s32 func_800F219C(f32 value)
{
    return isnan(value) ? 1 : 0;
}
