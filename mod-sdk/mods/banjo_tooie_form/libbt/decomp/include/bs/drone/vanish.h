#ifndef __BS_DRONE_VANISH__
#define __BS_DRONE_VANISH__

#include "../../../../port/include/ultra64.h"
#include "../../common.h"
#include "../../ba/playerstate.h"
#include "../../ba/assets.h"

typedef struct bs_drone_vanish_s {
    /* 0x00 */ struct unk_struct_800BA198 *smokeEmitter;
    /* 0x04 */ struct unk_struct_800BA198 *sparkleEmitter;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
    /* 0x10 */ f32 spawnTimer;
    /* 0x14 */ u8 pad14[0x4];
    /* 0x18 */ s8 substate;
} BsDroneVanish;

void func_80800000_bsdronevanish(PlayerState *self, s32 substate);
void func_808000CC_bsdronevanish(PlayerState *self);
void func_8080019C_bsdronevanish(struct unk_struct_800BA198 *emitter, enum asset_e sprite_id);
void func_808001E4_bsdronevanish(PlayerState *self);
void func_8080021C_bsdronevanish(PlayerState *self);
void func_808002A4_bsdronevanish(PlayerState *self);
void bsdronevanish_entrypoint_0(PlayerState *self);
void bsdronevanish_entrypoint_1(PlayerState *self);
void bsdronevanish_entrypoint_2(PlayerState *self);

#endif // __BS_DRONE_VANISH__
