#ifndef __BA_FPCONTROL_H__
#define __BA_FPCONTROL_H__

#include "playerstate.h"

typedef struct ba_fpctrl_s {
    /* 0x00 */ s32 flags;
    /* 0x04 */ f32 rotation[3];
    /* 0x10 */ u8 mode;
    /* 0x11 */ u8 unk11;
    /* 0x12 */ u8 unk12;
    /* 0x13 */ u8 enabled;
    /* 0x14 */ u8 aimState;
    /* 0x15 */ u8 canAim;
    /* 0x16 */ u8 aimCount;
    /* 0x18 */ f32 fov;
} BaFpCtrl;

// First-person control state pointer lives in the untyped PlayerState slot at 0x90.
#define BAFPCTRL_STATE(self) ((BaFpCtrl*)(self)->unk90)

s32 bafpctrl_entrypoint_0(void);
// func_80800008_bafpctrl
// func_808000DC_bafpctrl
// func_80800114_bafpctrl
// func_8080022C_bafpctrl
// func_808002A4_bafpctrl
// func_808003BC_bafpctrl
// func_80800424_bafpctrl
// func_808005FC_bafpctrl
// func_8080064C_bafpctrl
// func_80800704_bafpctrl
// func_80800880_bafpctrl
// func_808008CC_bafpctrl
// func_80800904_bafpctrl
// func_80800970_bafpctrl
s32 _bafpctrl_entrypoint_1(PlayerState*);
s32 _bafpctrl_entrypoint_2(PlayerState*);
f32 _bafpctrl_entrypoint_3(PlayerState*);
s32 _bafpctrl_entrypoint_4(PlayerState *self);
s32 _bafpctrl_entrypoint_5(PlayerState *self);
// bafpctrl_entrypoint_6
void _bafpctrl_entrypoint_7(PlayerState*);
void _bafpctrl_entrypoint_8(PlayerState*);
void _bafpctrl_entrypoint_9(PlayerState *self, s32);
void _bafpctrl_entrypoint_10(PlayerState *self, s32);
void _bafpctrl_entrypoint_11(PlayerState *self, s32, s32);
void _bafpctrl_entrypoint_12(PlayerState *self, f32 rotation[3]);
// bafpctrl_entrypoint_13
void _bafpctrl_entrypoint_14(PlayerState *self, s32);
// func_80800E30_bafpctrl
void _bafpctrl_entrypoint_15(PlayerState*); 
void _bafpctrl_entrypoint_16(PlayerState*, s32);
void _bafpctrl_entrypoint_17(PlayerState *self);
void _bafpctrl_entrypoint_18(PlayerState*, s32);
void _bafpctrl_entrypoint_19(PlayerState*);

#endif // __BA_FPCONTROL_H__
