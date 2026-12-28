#ifndef __BA_MOVE_GOTO_H__
#define __BA_MOVE_GOTO_H__

#include "../../../../port/include/ultra64.h"
#include "../playerstate.h"

typedef enum {
    BA_MOVE_GOTO_STATE_0_NONE = 0,
    BA_MOVE_GOTO_STATE_2_START_INTERPOLATE = 2,
    BA_MOVE_GOTO_STATE_3_INTERPOLATE = 3,
    BA_MOVE_GOTO_STATE_4_START_WALK = 4,
    BA_MOVE_GOTO_STATE_5_WALK = 5,
    BA_MOVE_GOTO_STATE_6_DONE = 6
} BaMoveGotoState;

typedef f32 (*BaMoveGotoEasing)(PlayerState *self, f32 progress);
typedef void (*BaMoveGotoStepCallback)(PlayerState *self, f32 position[3], f32 progress);

// Lives inside ba_unknown_C8_s (offsets 0x54-0x83), which the shared header declares as other fields/padding.
typedef struct ba_move_goto_s {
    /* 0x54 */ u8 state;
    /* 0x55 */ s8 isInterpolated;
    /* 0x56 */ s8 hasGravity;
    /* 0x58 */ f32 start[3];
    /* 0x64 */ f32 target[3];
    /* 0x70 */ f32 duration;
    /* 0x74 */ f32 elapsed;
    /* 0x78 */ f32 speed;
    /* 0x7C */ BaMoveGotoStepCallback onStep;
    /* 0x80 */ BaMoveGotoEasing easing;
} BaMoveGoto;

#define BA_MOVE_GOTO(self) ((BaMoveGoto *)((u8 *)(self)->unkC8 + 0x54))

void func_80800000_bamovegoto(PlayerState *self, s32 state);
void bamovegoto_entrypoint_0(PlayerState *self);
void bamovegoto_entrypoint_1(PlayerState *self);
f32 bamovegoto_entrypoint_2(PlayerState *self);
f32 bamovegoto_entrypoint_3(PlayerState *self);
s32 bamovegoto_entrypoint_4(PlayerState *self);
void bamovegoto_entrypoint_5(PlayerState *self);
void bamovegoto_entrypoint_6(PlayerState *self);
void bamovegoto_entrypoint_7(PlayerState *self, f32 duration);
void bamovegoto_entrypoint_8(PlayerState *self, f32 speed);
void bamovegoto_entrypoint_9(PlayerState *self, s8 is_interpolated);
void bamovegoto_entrypoint_10(PlayerState *self, s8 has_gravity);
void bamovegoto_entrypoint_11(PlayerState *self, BaMoveGotoEasing easing, BaMoveGotoStepCallback on_step);
void bamovegoto_entrypoint_12(PlayerState *self, f32 target[3]);
void bamovegoto_entrypoint_13(PlayerState *self);
void bamovegoto_entrypoint_14(PlayerState *self);

extern void _bamovegoto_entrypoint_0(PlayerState *self);
extern void _bamovegoto_entrypoint_1(PlayerState *self);
extern f32 _bamovegoto_entrypoint_2(PlayerState *self);
extern f32 _bamovegoto_entrypoint_3(PlayerState*);
extern s32 _bamovegoto_entrypoint_4(PlayerState *self);
extern void _bamovegoto_entrypoint_5(PlayerState*);
extern void _bamovegoto_entrypoint_6(PlayerState*);
extern void _bamovegoto_entrypoint_7(PlayerState *self, f32);
extern void _bamovegoto_entrypoint_8(PlayerState*, f32);
extern void _bamovegoto_entrypoint_9(PlayerState *self, s8 is_interpolated);
extern void _bamovegoto_entrypoint_10(PlayerState *self, s8 has_gravity);
extern void _bamovegoto_entrypoint_11(PlayerState*, s32*, s32*);
extern void _bamovegoto_entrypoint_12(PlayerState *self, f32 *);
extern void _bamovegoto_entrypoint_13(PlayerState *self);
void _bamovegoto_entrypoint_14(PlayerState*);
#endif // __BA_MOVE_GOTO_H__
