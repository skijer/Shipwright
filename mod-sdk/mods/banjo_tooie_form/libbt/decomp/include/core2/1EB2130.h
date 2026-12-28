#ifndef __CORE2_1EB2130_H__
#define __CORE2_1EB2130_H__

#include "../common.h"
#include "../freelist.h"

typedef struct {
    u8 surfaceType;
    u8 unk1;
    s16 unk2;
    f32 traction;
} SurfaceTraction;

f32 func_800D8840(s32 surface);

#endif
