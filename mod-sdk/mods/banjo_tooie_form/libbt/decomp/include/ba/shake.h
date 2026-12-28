#ifndef __BA_SHAKE__
#define __BA_SHAKE__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"

typedef struct {
    /* 0x00 */ f32 camera;
    /* 0x04 */ f32 motorA;
    /* 0x08 */ f32 motorB;
} BaShakeStrength;

typedef struct {
    /* 0x00 */ f32 camera;
    /* 0x04 */ f32 motor;
} BaShakeDuration;

void bashake_entrypoint_0(PlayerState *self, s32 strength_id, s32 duration_id);
void bashake_entrypoint_1(PlayerState *self, s32 strength_id, s32 duration_id);

void _bashake_entrypoint_0(PlayerState*, s32, s32);
void _bashake_entrypoint_1(PlayerState*, s32, s32);

#endif // __BA_SHAKE__
