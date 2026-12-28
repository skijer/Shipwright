#ifndef __BA_MOVE_THRUST_H__
#define __BA_MOVE_THRUST_H__

#include "../../../../port/include/ultra64.h"
#include "../playerstate.h"

// Lives inside ba_unknown_C8_s (offsets 0x84-0x8F), which the shared header only declares as padding.
typedef struct ba_move_thrust_s {
    /* 0x84 */ f32 drag;
    /* 0x88 */ f32 unk88;
    /* 0x8C */ f32 thrust;
} BaMoveThrust;

#define BA_MOVE_THRUST(self) ((BaMoveThrust *)&(self)->unkC8->pad58[0x84 - 0x58])

void func_80800000_bamovethrust(PlayerState *self, f32 velocity[3], f32 thrust);
void bamovethrust_entrypoint_0(PlayerState *self);
void bamovethrust_entrypoint_1(PlayerState *self);
void bamovethrust_entrypoint_2(PlayerState *self, f32 thrust);
void bamovethrust_entrypoint_3(PlayerState *self, f32 thrust);
void bamovethrust_entrypoint_4(PlayerState *self, f32 drag);
void bamovethrust_entrypoint_5(PlayerState *self);
f32 bamovethrust_entrypoint_6(PlayerState *self);
extern f32 _bamovethrust_entrypoint_6(PlayerState *self);

extern void _bamovethrust_entrypoint_0(PlayerState*);
extern void _bamovethrust_entrypoint_1(PlayerState*);
extern void _bamovethrust_entrypoint_2(PlayerState *self, f32);
extern void _bamovethrust_entrypoint_3(PlayerState *self, f32);
extern void _bamovethrust_entrypoint_4(PlayerState *self, f32);
extern void _bamovethrust_entrypoint_5(PlayerState*);
#endif // __BA_MOVE_THRUST_H__
