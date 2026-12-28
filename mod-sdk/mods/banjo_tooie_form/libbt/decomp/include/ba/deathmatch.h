#ifndef __BA_DEATHMATCH_H__
#define __BA_DEATHMATCH_H__

#include "../common.h"
#include "playerstate.h"
#include "input.h"
#include "timer.h"
#include "../core1/heap.h"
#include "../core2/1E77A20.h"
#include "../core2/1E7BFA0.h"
#include "../core2/1E7D460.h"
#include "../core2/1EA1DA0.h"
#include "../core2/1EC3810.h"
#include "../core2/1ECA640.h"
#include "../core2/1ED4E30.h"
#include "../core2/1EDA900.h"
#include "../gc/egg.h"
#include "../memory.h"

u8 _badeathmatch_entrypoint_0(PlayerState*);
void _badeathmatch_entrypoint_1(PlayerState*);
void _badeathmatch_entrypoint_2(PlayerState*); 
void _badeathmatch_entrypoint_3(PlayerState*);
s32 badeathmatch_entrypoint_4(s32 arg0);
s16 badeathmatch_entrypoint_5(PlayerState *self, s32 egg_type, s32 delta);
s32 _badeathmatch_entrypoint_6(PlayerState*);
void badeathmatch_entrypoint_7(PlayerState* self, s32 arg1);
void badeathmatch_entrypoint_8(PlayerState* self, f32 arg1);
s32 _badeathmatch_entrypoint_9(PlayerState*, s32);
void badeathmatch_entrypoint_10(PlayerState* self, s32 arg1, s32 arg2, s32 arg3);
void badeathmatch_entrypoint_11(PlayerState* self, s32 arg1, s32 arg2);

#endif // __BA_DEATHMATCH__
