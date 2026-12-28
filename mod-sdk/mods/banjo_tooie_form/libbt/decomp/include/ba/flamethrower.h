#ifndef __BA_FLAMETHROWER_H__
#define __BA_FLAMETHROWER_H__

#include "../common.h"
#include "playerstate.h"

typedef void (*BaFlamethrowerNozzleFn)(PlayerState *self, f32 origin[3], f32 direction[3]);

typedef struct ba_flamethrower_s {
    /* 0x00 */ BaFlamethrowerNozzleFn getNozzle;
    /* 0x04 */ f32 length;
    /* 0x08 */ f32 targetLength;
    /* 0x0C */ u8 state;
} BaFlamethrower;

s32 baflamethrower_entrypoint_0(void);
void func_80800008_baflamethrower(PlayerState *self);
void func_80800088_baflamethrower(PlayerState *self, u8 state);
void baflamethrower_entrypoint_1(PlayerState *self);
void baflamethrower_entrypoint_2(PlayerState *self, BaFlamethrowerNozzleFn get_nozzle);
void baflamethrower_entrypoint_3(PlayerState *self);
void baflamethrower_entrypoint_4(PlayerState *self);
void baflamethrower_entrypoint_5(PlayerState *self);

void _baflamethrower_entrypoint_1(PlayerState*);
void _baflamethrower_entrypoint_2(PlayerState*, s32*);
void _baflamethrower_entrypoint_3(PlayerState*);
void _baflamethrower_entrypoint_4(PlayerState*);
void _baflamethrower_entrypoint_5(PlayerState*);

#endif // __BA_BKFLAMETHROWER_H__
