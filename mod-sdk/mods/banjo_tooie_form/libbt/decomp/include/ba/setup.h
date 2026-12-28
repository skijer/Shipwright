#ifndef __BA_SETUP__
#define __BA_SETUP__


#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"
#include "../transformations.h"

s32 basetup_entrypoint_0(void);
void basetup_entrypoint_3(PlayerState *self);
void basetup_entrypoint_4(PlayerState *self);
void func_80800008_basetup(PlayerState *self);
void func_80800080_basetup(PlayerState *self);
void func_80800140_basetup(f32 position[3]);
void func_80800194_basetup(PlayerState *self, f32 spawn_position[3], f32 marker_position[3]);
void basetup_entrypoint_1(s32 arg0, s32 player_index);
void func_808002D4_basetup(PlayerState *self);
void func_80800394_basetup(PlayerState *self);
s32 func_80800534_basetup(PlayerState *self);
Prop *func_808006F0_basetup(void);
Prop *func_8080071C_basetup(s32 entrance);
enum transform_e func_80800778_basetup(PlayerState *self);
void basetup_entrypoint_2(PlayerState *self);
void _basetup_entrypoint_3(PlayerState*);

void _basetup_entrypoint_4(PlayerState*);

#endif // __BA_SETUP__
