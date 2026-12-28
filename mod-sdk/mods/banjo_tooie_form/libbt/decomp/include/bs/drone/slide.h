#ifndef __BS_DRONE_SLIDE__
#define __BS_DRONE_SLIDE__

#include "../../../../port/include/ultra64.h"
#include "../../common.h"
#include "../../ba/playerstate.h"
#include "../../ba/assets.h"

void func_80800000_bsdroneslide(PlayerState *self, enum asset_e anim_id, f32 duration);
void func_80800080_bsdroneslide(PlayerState *self, s32 direction);
s32 func_80800110_bsdroneslide(PlayerState *self, f32 *slope, f32 *yaw);
void func_808001F4_bsdroneslide(PlayerState *self, f32 slope_yaw);
void bsdroneslide_entrypoint_0(PlayerState *self);
void bsdroneslide_entrypoint_1(PlayerState *self);
void bsdroneslide_entrypoint_2(PlayerState *self);

#endif // __BS_DRONE_SLIDE__
