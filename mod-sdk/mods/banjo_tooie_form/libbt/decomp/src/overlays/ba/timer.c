#include "../../../../port/generated/entrypoints.h"
#undef _batimer_get_size
#define batimer_get_size batimer_get_size_shared
#undef _batimer_incrementBy
#define batimer_incrementBy batimer_incrementBy_shared
#undef _batimer_decrement
#define batimer_decrement batimer_decrement_shared
#undef _batimer_increment
#define batimer_increment batimer_increment_shared
#undef _batimer_get
#define batimer_get batimer_get_shared
#undef _batimer_isAt_falling
#define batimer_isAt_falling batimer_isAt_falling_shared
#undef _batimer_isAt_rising
#define batimer_isAt_rising batimer_isAt_rising_shared
#undef _batimer_isLessThan
#define batimer_isLessThan batimer_isLessThan_shared
#undef _batimer_isGreaterThan
#define batimer_isGreaterThan batimer_isGreaterThan_shared
#undef _batimer_isNonzero
#define batimer_isNonzero batimer_isNonzero_shared
#undef _batimer_isZero
#define batimer_isZero batimer_isZero_shared
#undef _batimer_set
#define batimer_set batimer_set_shared

#include "../../../include/common.h"

#include "../../../include/ba/timer.h"

#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1ECA640.h"

s32 batimer_get_size(void) {
    return sizeof(BaTimer);
}

void batimer_incrementBy(PlayerState *self, s32 id, f32 arg2) {
    self->timer->unk3C[id] = self->timer->unk0[id];
    self->timer->unk0[id] += arg2;
}

int batimer_decrement(PlayerState *self, s32 id){
    self->timer->unk3C[id] = self->timer->unk0[id];
    if (self->timer->unk0[id] == 0.0f) {
        return 0;
    }

    self->timer->unk0[id] = ml_max_f(0.0f, self->timer->unk0[id] - time_getDelta());
    return (self->timer->unk0[id] == 0.0f); 
    
}

void batimer_increment(PlayerState *self, s32 id) {
    self->timer->unk3C[id] = self->timer->unk0[id];
    self->timer->unk0[id] += time_getDelta();
}

f32 batimer_get(PlayerState *self, s32 id) {
    return self->timer->unk0[id];
}

int batimer_isAt_falling(PlayerState *self, s32 id, f32 time) {
    return (time <= self->timer->unk3C[id]) && (self->timer->unk0[id] < time);
}

int batimer_isAt_rising(PlayerState *self, s32 id, f32 time) {
    return (self->timer->unk3C[id] <= time) && (time < self->timer->unk0[id]);
}

int batimer_isLessThan(PlayerState *self, s32 id, f32 time) {
    return (self->timer->unk0[id] < time); 
}

int batimer_isGreaterThan(PlayerState *self, s32 id, f32 time) {
    return (self->timer->unk0[id] > time); 
}

int batimer_isNonzero(PlayerState *self, s32 id) {
    return (self->timer->unk0[id] != 0.0f); 
}

int batimer_isZero(PlayerState *self, s32 id) {
    return (self->timer->unk0[id] == 0.0f); 
}

void batimer_set(PlayerState *self, s32 id, f32 value) {
    self->timer->unk3C[id] = value;
    self->timer->unk0[id] = value;
}
