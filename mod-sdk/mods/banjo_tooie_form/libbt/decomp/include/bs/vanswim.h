#ifndef __BS_VANSWIM__
#define __BS_VANSWIM__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"

void _bsvan_entrypoint_0(PlayerState*);
void _bsvan_entrypoint_1(PlayerState*);
void _bsvan_entrypoint_3(PlayerState*);

void func_80800000_bsvanswim(PlayerState* self);
void func_808000B0_bsvanswim(PlayerState* self);
void func_80800114_bsvanswim(PlayerState* self);
void func_80800174_bsvanswim(PlayerState* self);
void func_808001CC_bsvanswim(PlayerState* self);
void func_80800200_bsvanswim(PlayerState* self);
void func_808002D0_bsvanswim(PlayerState* self);
void (*bsvanswim_entrypoint_0(s32 arg0))(PlayerState *);
void func_8080042C_bsvanswim(PlayerState* self);
void func_8080049C_bsvanswim(PlayerState* self);
void func_808005E8_bsvanswim(PlayerState* self);
void (*bsvanswim_entrypoint_1(s32 arg0))(PlayerState *);
void func_8080061C_bsvanswim(PlayerState* self);
void func_808006D0_bsvanswim(PlayerState* self);
void func_80800808_bsvanswim(PlayerState* self);
void (*bsvanswim_entrypoint_2(s32 arg0))(PlayerState *);
void func_8080083C_bsvanswim(PlayerState* self);
void func_80800864_bsvanswim(PlayerState* self);
void func_8080088C_bsvanswim(PlayerState* self);
void (*bsvanswim_entrypoint_3(s32 arg0))(PlayerState *);
void func_808008E4_bsvanswim(PlayerState* self);
void func_8080090C_bsvanswim(PlayerState* self);
void func_80800934_bsvanswim(PlayerState* self);
void (*bsvanswim_entrypoint_4(s32 arg0))(PlayerState *);

#endif // __BS_VANSWIM__
