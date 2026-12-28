#ifndef __BA_MUM_H__
#define __BA_MUM_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

typedef struct ba_mum_s {
    /* 0x00 */ u8 pad0[0x4];
    /* 0x04 */ f32 glowIntensity;
} BaMum;

s32 bamum_entrypoint_0(void);
void func_80800008_bamum(PlayerState *self);
void func_80800018_bamum(PlayerState *self);
void bamum_entrypoint_1(PlayerState *self);
void bamum_entrypoint_2(PlayerState *self);
void bamum_entrypoint_3(PlayerState *self);
void bamum_entrypoint_4(PlayerState *self, s32 is_casting);
void bamum_entrypoint_5(PlayerState *self, f32 glow_intensity);

void _bamum_entrypoint_1(PlayerState*);
void _bamum_entrypoint_2(PlayerState*);
void _bamum_entrypoint_3(PlayerState*);
extern s32 _bamum_entrypoint_4(PlayerState *self, s32 idx);
extern void _bamum_entrypoint_5(PlayerState *self, f32);

#endif // __BA_MUM_H__
