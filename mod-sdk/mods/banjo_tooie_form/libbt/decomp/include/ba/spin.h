#ifndef __BA_SPIN_H__
#define __BA_SPIN_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"
#include "assets.h"

typedef struct ba_spin_s {
    /* 0x00 */ s8 turns;
    /* 0x01 */ s8 mode;
    /* 0x04 */ f32 startYaw;
} BaSpin;

s32 baspin_entrypoint_0(void);
void baspin_entrypoint_1(PlayerState *self);
void baspin_entrypoint_2(PlayerState *self, enum asset_e anim_id, f32 duration, s8 turns, s32 mode);
s32 baspin_entrypoint_3(PlayerState *self);

void _baspin_entrypoint_1(PlayerState* self);
void _baspin_entrypoint_2(PlayerState *self, s32, f32, s32, s32);
s32 _baspin_entrypoint_3(PlayerState *self);

#endif // __BA_SPIN_H__
