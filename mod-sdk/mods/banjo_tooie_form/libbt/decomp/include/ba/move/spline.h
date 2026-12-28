#ifndef __BA_MOVE_SPLINE_H__
#define __BA_MOVE_SPLINE_H__

#include "../playerstate.h"

typedef enum {
    BA_MOVE_SPLINE_STATE_2_ATTACH = 2,
    BA_MOVE_SPLINE_STATE_3_APPROACH = 3,
    BA_MOVE_SPLINE_STATE_4_FOLLOW = 4
} BaMoveSplineState;

// Lives inside ba_unknown_C8_s (offsets 0x90-0xAB), which the shared header only declares as padding.
typedef struct ba_move_spline_s {
    /* 0x90 */ u8 state;
    /* 0x91 */ u8 isAtEnd;
    /* 0x92 */ u8 isAtStart;
    /* 0x94 */ s16 splineId;
    /* 0x98 */ f32 progress;
    /* 0x9C */ f32 anchor[3];
    /* 0xA8 */ f32 step;
} BaMoveSpline;

#define BA_MOVE_SPLINE(self) ((BaMoveSpline *)&(self)->unkC8->pad58[0x90 - 0x58])

void func_80800000_bamovespline(PlayerState *self);
void func_808000F4_bamovespline(PlayerState *self, s32 state);
void bamovespline_entrypoint_0(PlayerState *self, f32 normal[3]);
s32 bamovespline_entrypoint_1(PlayerState *self, f32 radius);
u8 bamovespline_entrypoint_2(PlayerState *self);
u8 bamovespline_entrypoint_3(PlayerState *self);
s32 bamovespline_entrypoint_4(PlayerState *self);
void bamovespline_entrypoint_5(PlayerState *self);
void bamovespline_entrypoint_6(PlayerState *self);
void bamovespline_entrypoint_7(PlayerState *self, s16 spline_id);
void bamovespline_entrypoint_8(PlayerState *self);
void bamovespline_entrypoint_9(PlayerState *self, f32 progress);
void func_80800374_bamovespline(PlayerState *self);
void func_8080057C_bamovespline(PlayerState *self);
void bamovespline_entrypoint_10(PlayerState *self);

extern void _bamovespline_entrypoint_0(PlayerState *self, f32 normal[3]);
extern s32 _bamovespline_entrypoint_1(PlayerState *self, f32);
extern s32 _bamovespline_entrypoint_2(PlayerState *self);
extern s32 _bamovespline_entrypoint_3(PlayerState *self);
extern s32 _bamovespline_entrypoint_4(PlayerState *self);
extern void _bamovespline_entrypoint_5(PlayerState*);
extern void _bamovespline_entrypoint_6(PlayerState*);
extern void _bamovespline_entrypoint_7(PlayerState *self, s16 spline_id);
extern void _bamovespline_entrypoint_8(PlayerState *self);
extern void _bamovespline_entrypoint_9(PlayerState *self, f32 progress);
extern void _bamovespline_entrypoint_10(PlayerState*);

#endif // __BA_MOVE_SPLINE_H__
