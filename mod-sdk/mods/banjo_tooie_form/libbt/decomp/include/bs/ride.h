#ifndef __BS_RIDE__
#define __BS_RIDE__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"

typedef struct bs_ride_anim_entry_s {
    s16 event_id;
    s16 anim_id;
    f32 duration;
    u8 is_looping;
    u8 restart_after_threshold;
    u8 mode;
    u8 padB;
    f32 subrange_end;
    f32 threshold;
} BsRideAnimEntry;

void func_800A34E4(PlayerState*, s32);
f32 _chhandcart_entrypoint_1(s32);
void _chflysaucer_entrypoint_0(s32, f32);
void func_800F817C(s32, s32);

void func_80800000_bsride(PlayerState* self);
void func_8080008C_bsride(PlayerState* self);
void func_808000F0_bsride(PlayerState* self);
void func_8080011C_bsride(PlayerState* self);
void func_8080016C_bsride(PlayerState* self);
void func_8080018C_bsride(PlayerState* self);
void func_808001CC_bsride(PlayerState* self);
void (*bsride_entrypoint_0(s32 arg0))(PlayerState *);
void func_808002A0_bsride(PlayerState* self);
void func_808004AC_bsride(PlayerState* self);
void func_808004D8_bsride(PlayerState* self);
void func_80800524_bsride(PlayerState* self);
void (*bsride_entrypoint_1(s32 arg0))(PlayerState *);
void func_808005B8_bsride(PlayerState* self);
void func_808005D8_bsride(PlayerState* self);
void func_8080060C_bsride(PlayerState* self);
void func_8080066C_bsride(PlayerState* self);
void (*bsride_entrypoint_2(s32 arg0))(PlayerState *);
void func_808006D0_bsride(PlayerState* self, s32 arg1);
void func_80800798_bsride(PlayerState* self);
void func_8080084C_bsride(PlayerState* self);
void func_80800878_bsride(PlayerState* self);
void func_80800904_bsride(PlayerState* self);
void (*bsride_entrypoint_3(s32 arg0))(PlayerState *);

#endif // __BS_RIDE__
