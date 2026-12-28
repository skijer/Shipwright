#ifndef __BS_TNTSWIM__
#define __BS_TNTSWIM__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"

void _bstnt_entrypoint_2(PlayerState*);
void _bstnt_entrypoint_3(PlayerState*);
void _bstnt_entrypoint_4(PlayerState*);
s32 _bstnt_entrypoint_8(PlayerState*);

void func_80800000_bstntswim(PlayerState* self);
void func_808000B0_bstntswim(PlayerState* self);
void func_80800114_bstntswim(PlayerState* self);
void func_80800174_bstntswim(PlayerState* self);
void func_808001CC_bstntswim(PlayerState* self);
void func_80800200_bstntswim(PlayerState* self);
void func_808002D0_bstntswim(PlayerState* self);
void (*bstntswim_entrypoint_0(s32 arg0))(PlayerState *);
void func_8080042C_bstntswim(PlayerState* self);
void func_8080049C_bstntswim(PlayerState* self);
void func_808005FC_bstntswim(PlayerState* self);
void (*bstntswim_entrypoint_1(s32 arg0))(PlayerState *);
void func_80800630_bstntswim(PlayerState* self);
void func_808006E4_bstntswim(PlayerState* self);
void func_80800830_bstntswim(PlayerState* self);
void (*bstntswim_entrypoint_2(s32 arg0))(PlayerState *);
void func_80800864_bstntswim(PlayerState* self);
void func_8080088C_bstntswim(PlayerState* self);
void func_808008B4_bstntswim(PlayerState* self);
void (*bstntswim_entrypoint_3(s32 arg0))(PlayerState *);
void func_8080090C_bstntswim(PlayerState* self);
void func_80800934_bstntswim(PlayerState* self);
void func_8080095C_bstntswim(PlayerState* self);
void (*bstntswim_entrypoint_4(s32 arg0))(PlayerState *);

#endif // __BS_TNTSWIM__
