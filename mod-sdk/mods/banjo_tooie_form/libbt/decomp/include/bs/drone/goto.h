#ifndef __BS_DRONE_GOTO__
#define __BS_DRONE_GOTO__

#include "../../../../port/include/ultra64.h"
#include "../../common.h"
#include "../../ba/playerstate.h"

void func_80800000_bsdronegoto(PlayerState *self, s32 substate);
s32 func_8080009C_bsdronegoto(PlayerState *self);
void func_808000C0_bsdronegoto(PlayerState *self);
void func_808000E0_bsdronegoto(PlayerState *self);
void func_80800148_bsdronegoto(PlayerState *self);
void func_80800150_bsdronegoto(PlayerState *self);
void func_8080026C_bsdronegoto(PlayerState *self);
void func_8080032C_bsdronegoto(PlayerState *self);
void bsdronegoto_entrypoint_0(PlayerState *self);
void bsdronegoto_entrypoint_1(PlayerState *self);
void bsdronegoto_entrypoint_2(PlayerState *self);
void bsdronegoto_entrypoint_3(PlayerState *self);

#endif // __BS_DRONE_GOTO__
