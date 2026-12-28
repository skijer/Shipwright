#ifndef __BA_PACKCTRL_H__
#define __BA_PACKCTRL_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

typedef struct ba_packctrl_s {
    /* 0x00 */ f32 unk0;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
    /* 0x10 */ f32 offset[3];
    /* 0x1C */ u8 type;
} BaPackCtrl;

s32 bapackctrl_entrypoint_0(void);
void func_80800008_bapackctrl(PlayerState *self);
s32 bapackctrl_entrypoint_1(PlayerState *self);
void bapackctrl_entrypoint_2(PlayerState *self);
void bapackctrl_entrypoint_3(PlayerState *self);
void bapackctrl_entrypoint_4(PlayerState *self, s32 type);
void bapackctrl_entrypoint_5(PlayerState *self, s32 type);

s32 _bapackctrl_entrypoint_1(PlayerState* self);
void _bapackctrl_entrypoint_2(PlayerState*);
void _bapackctrl_entrypoint_3(PlayerState*);
void _bapackctrl_entrypoint_4(PlayerState *self, s32 type);
void _bapackctrl_entrypoint_5(PlayerState *self, s32);

#endif
