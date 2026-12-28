#ifndef __BA_SNOWLL__
#define __BA_SNOWLL__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"

typedef struct ba_snowball_s {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    u8 unk14;
    u8 pad15[0x3];
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    u8 unk28;
    u8 pad29[0x3];
    u8 unk2C;
    u8 unk2D;
    u8 pad2E[0x2];
} BaSnowball;

typedef struct ba_snowball_particle_s {
    f32 x;
    f32 z;
    f32 angle;
} BaSnowballParticle;

void _basnowball_entrypoint_1(PlayerState*);
void _basnowball_entrypoint_10(PlayerState*);
void _basnowball_entrypoint_11(s32);
void _basnowball_entrypoint_12(PlayerState*);
void _basnowball_entrypoint_2(PlayerState*);
f32 _basnowball_entrypoint_3(PlayerState*);
void _basnowball_entrypoint_7(PlayerState*);
void _basnowball_entrypoint_8(PlayerState*, s32);
void _basnowball_entrypoint_9(PlayerState*, f32);
void _bawobble_entrypoint_1(PlayerState*);
void _bawobble_entrypoint_2(PlayerState*);
void _bawobble_entrypoint_3(PlayerState*);
void _bawobble_entrypoint_4(PlayerState*, f32, f32);
void _bawobble_entrypoint_5(PlayerState*, f32, f32);
void _bawobble_entrypoint_6(PlayerState*);
void _bawobble_entrypoint_7(PlayerState*);
void _bawobble_entrypoint_8(PlayerState*);
s32 func_8008DE50(PlayerState*);
void func_800F796C(s32, s32);

s32 basnowball_entrypoint_0(void);
void func_80800008_basnowball(PlayerState* self, s32 next_state);
f32 func_80800084_basnowball(s32 health);
void func_80800098_basnowball(PlayerState* self, s32 health, f32* height, f32* radius);
void func_808000C0_basnowball(PlayerState* self);
void func_80800110_basnowball(PlayerState* self);
void func_80800150_basnowball(PlayerState* self, s32 roll_mode);
void func_808001B8_basnowball(PlayerState* self, s32 size_state);
void basnowball_entrypoint_1(PlayerState* self);
void basnowball_entrypoint_2(PlayerState* self);
f32 basnowball_entrypoint_3(PlayerState* self);
f32 basnowball_entrypoint_4(PlayerState* self);
f32 basnowball_entrypoint_5(PlayerState* self);
s32 basnowball_entrypoint_6(PlayerState* self);
void basnowball_entrypoint_7(PlayerState* self);
void basnowball_entrypoint_8(PlayerState* self, s32 is_fast);
void basnowball_entrypoint_9(PlayerState* self, f32 speed);
void basnowball_entrypoint_10(PlayerState* self);
void func_808007CC_basnowball(PlayerState* self);
void func_8080099C_basnowball(PlayerState* self);
void basnowball_entrypoint_11(s32 arg0);
void basnowball_entrypoint_12(PlayerState* self);

#endif // __BA_SNOWLL__
