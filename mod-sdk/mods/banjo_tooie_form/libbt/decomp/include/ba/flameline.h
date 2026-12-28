#ifndef __BA_FLAMELINE__
#define __BA_FLAMELINE__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"

typedef struct ba_flameline_s {
    /* 0x00 */ f32 origin[3];
    /* 0x0C */ f32 direction[3];
    /* 0x18 */ f32 length;
    /* 0x1C */ struct unk_struct_800BA198 *particleEmitter;
    /* 0x20 */ u8 sfxHandle;
    /* 0x24 */ s32 light;
} BaFlameLine;

s32 baflameline_entrypoint_0(void);
void baflameline_entrypoint_1(PlayerState *self);
void func_80800184_baflameline(PlayerState *self, f32 position[3]);
void baflameline_entrypoint_2(PlayerState *self);
void baflameline_entrypoint_3(PlayerState *self);
void baflameline_entrypoint_4(PlayerState *self, f32 origin[3]);
void baflameline_entrypoint_5(PlayerState *self, f32 direction[3]);
void baflameline_entrypoint_6(PlayerState *self, f32 length);
void baflameline_entrypoint_7(PlayerState *self);

void _baflameline_entrypoint_1(PlayerState *self);
void _baflameline_entrypoint_2(PlayerState *self);
void _baflameline_entrypoint_3(PlayerState *self);
void _baflameline_entrypoint_4(PlayerState *self, f32 origin[3]);
void _baflameline_entrypoint_5(PlayerState *self, f32 direction[3]);
void _baflameline_entrypoint_6(PlayerState *self, f32 length);
void _baflameline_entrypoint_7(PlayerState *self);

#endif // __BA_FLAMELINE__
