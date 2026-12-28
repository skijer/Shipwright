#ifndef __BS_STONEHEAD__
#define __BS_STONEHEAD__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"
#include "state.h"

s32 _baattach_entrypoint_1(PlayerState*);
void _baattach_entrypoint_6(PlayerState*, s32, s32, s32);
void _badust_entrypoint_12(PlayerState*, s32);
void func_80095A74(PlayerState*, s32);

void func_80800000_bsstonehead(PlayerState* self);
void func_80800060_bsstonehead(PlayerState* self);
void func_808000CC_bsstonehead(PlayerState* self);
void func_80800194_bsstonehead(PlayerState* self, s32 arg1);
s32 func_808003B8_bsstonehead(PlayerState* self);
BanjoStateId func_808003F4_bsstonehead(PlayerState* self, BanjoStateId next_state);
void bsstonehead_entrypoint_0(PlayerState* self);
void bsstonehead_entrypoint_1(PlayerState* self);
void bsstonehead_entrypoint_2(PlayerState* self);
void (*bsstonehead_entrypoint_3(s32 arg0))(PlayerState *);
void func_808005F0_bsstonehead(PlayerState* self, s32 arg1);
void bsstonehead_entrypoint_4(PlayerState* self);
void bsstonehead_entrypoint_5(PlayerState* self);
void bsstonehead_entrypoint_6(PlayerState* self);
void (*bsstonehead_entrypoint_7(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_8(PlayerState* self);
void bsstonehead_entrypoint_9(PlayerState* self);
void bsstonehead_entrypoint_10(PlayerState* self);
void (*bsstonehead_entrypoint_11(s32 arg0))(PlayerState *);
void func_808008CC_bsstonehead(PlayerState* self, s32 arg1);
void bsstonehead_entrypoint_12(PlayerState* self);
void bsstonehead_entrypoint_13(PlayerState* self);
void bsstonehead_entrypoint_14(PlayerState* self);
void (*bsstonehead_entrypoint_15(s32 arg0))(PlayerState *);
void func_80800B38_bsstonehead(PlayerState* self, u32 arg1);
void bsstonehead_entrypoint_16(PlayerState* self);
void bsstonehead_entrypoint_17(PlayerState* self);
void bsstonehead_entrypoint_18(PlayerState* self);
void (*bsstonehead_entrypoint_19(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_20(PlayerState* self);
void bsstonehead_entrypoint_21(PlayerState* self);
void bsstonehead_entrypoint_22(PlayerState* self);
void (*bsstonehead_entrypoint_23(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_24(PlayerState* self);
void bsstonehead_entrypoint_25(PlayerState* self);
void bsstonehead_entrypoint_26(PlayerState* self);
void (*bsstonehead_entrypoint_27(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_28(PlayerState* self);
void bsstonehead_entrypoint_29(PlayerState* self);
void bsstonehead_entrypoint_30(PlayerState* self);
void (*bsstonehead_entrypoint_31(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_32(PlayerState* self);
void bsstonehead_entrypoint_33(PlayerState* self);
void bsstonehead_entrypoint_34(PlayerState* self);
void (*bsstonehead_entrypoint_35(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_36(PlayerState* self);
void bsstonehead_entrypoint_37(PlayerState* self);
void bsstonehead_entrypoint_38(PlayerState* self);
void (*bsstonehead_entrypoint_39(s32 arg0))(PlayerState *);
void bsstonehead_entrypoint_40(PlayerState* self);
void bsstonehead_entrypoint_41(PlayerState* self);
void bsstonehead_entrypoint_42(PlayerState* self);
void (*bsstonehead_entrypoint_43(s32 arg0))(PlayerState *);

#endif // __BS_STONEHEAD__
