#ifndef __BA_INVISIBLE_H__
#define __BA_INVISIBLE_H__

#include "../common.h"
#include "playerstate.h"

typedef enum {
    BA_INVISIBLE_STATE_0_VISIBLE,
    BA_INVISIBLE_STATE_1_APPEAR,
    BA_INVISIBLE_STATE_2_START,
    BA_INVISIBLE_STATE_3_INVISIBLE,
    BA_INVISIBLE_STATE_4_FADE
} BaInvisibleState;

typedef struct ba_invisible_layer_s {
    /* 0x00 */ u8 state;
    /* 0x04 */ f32 delay;
    /* 0x08 */ f32 targetAlpha;
    /* 0x0C */ f32 alpha;
    /* 0x10 */ f32 minAlpha;
    /* 0x14 */ f32 maxAlpha;
    /* 0x18 */ f32 limitTimer;
    /* 0x1C */ u8 hasLimits;
    /* 0x20 */ f32 fadeTargetAlpha;
    /* 0x24 */ f32 fadeStartAlpha;
    /* 0x28 */ f32 fadeElapsed;
    /* 0x2C */ f32 fadeDuration;
} BaInvisibleLayer;

typedef struct ba_invisible_s {
    /* 0x00 */ f32 lastPosition[3];
    /* 0x0C */ f32 lastYaw;
    /* 0x10 */ f32 motion;
    /* 0x14 */ f32 maxSpeed;
    /* 0x18 */ f32 maxTurnRate;
    /* 0x1C */ BaInvisibleLayer layers[2];
} BaInvisible;

void func_80800000_bainvisible(PlayerState *self, BaInvisibleLayer *layer, u8 state);
void func_808001BC_bainvisible(PlayerState *self);
s32 func_808003AC_bainvisible(BaInvisibleLayer *layer);
s32 bainvisible_entrypoint_0(void);
void bainvisible_entrypoint_1(PlayerState *self, f32 max_speed, f32 max_turn_rate);
f32 bainvisible_entrypoint_2(PlayerState *self, u8 layer_index);
void bainvisible_entrypoint_3(PlayerState *self);
void bainvisible_entrypoint_4(PlayerState *self);
void bainvisible_entrypoint_5(PlayerState *self, f32 duration);
void bainvisible_entrypoint_6(PlayerState *self);
void bainvisible_entrypoint_7(PlayerState *self, s32 layer_mask, f32 min_alpha, f32 max_alpha, f32 duration);
void func_808007CC_bainvisible(PlayerState *self, BaInvisibleLayer *layer, f32 target_alpha, f32 duration);
void bainvisible_entrypoint_8(PlayerState *self, s32 layer_mask, f32 target_alpha, f32 duration);
void bainvisible_entrypoint_9(PlayerState **players, s32 count, f32 origin[3]);

f32 _bainvisible_entrypoint_2(PlayerState*, u8);
void _bainvisible_entrypoint_3(PlayerState*);
void _bainvisible_entrypoint_4(PlayerState*);
void _bainvisible_entrypoint_6(PlayerState*);
void _bainvisible_entrypoint_9(void*, u8, f32*);

#endif
