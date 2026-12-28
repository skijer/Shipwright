#ifndef __BA_SQUASH__
#define __BA_SQUASH__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"

typedef struct ba_squash_s {
    /* 0x00 */ u8 stage;
    /* 0x01 */ u8 state;
    /* 0x02 */ u8 direction;
    /* 0x04 */ f32 timer;
    /* 0x08 */ f32 amount;
} BaSquash;

s32 basquash_entrypoint_0(void);
void func_80800008_basquash(PlayerState *self, s32 state);
void basquash_entrypoint_1(PlayerState *self);
void func_80800140_basquash(PlayerState *self);
void func_80800260_basquash(PlayerState *self);
void basquash_entrypoint_2(PlayerState *self);
void basquash_entrypoint_3(PlayerState *self, s8 direction);
void basquash_entrypoint_4(PlayerState *self);

void _basquash_entrypoint_1(PlayerState*);
void _basquash_entrypoint_2(PlayerState*);
void _basquash_entrypoint_4(PlayerState*);

#endif // __BA_SQUASH__
