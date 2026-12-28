#include "../../../../../port/generated/entrypoints.h"
#undef _bamovegoto_entrypoint_0
#define bamovegoto_entrypoint_0 bamovegoto_entrypoint_0_shared
#undef _bamovegoto_entrypoint_1
#define bamovegoto_entrypoint_1 bamovegoto_entrypoint_1_shared
#undef _bamovegoto_entrypoint_2
#define bamovegoto_entrypoint_2 bamovegoto_entrypoint_2_shared
#undef _bamovegoto_entrypoint_3
#define bamovegoto_entrypoint_3 bamovegoto_entrypoint_3_shared
#undef _bamovegoto_entrypoint_4
#define bamovegoto_entrypoint_4 bamovegoto_entrypoint_4_shared
#undef _bamovegoto_entrypoint_5
#define bamovegoto_entrypoint_5 bamovegoto_entrypoint_5_shared
#undef _bamovegoto_entrypoint_6
#define bamovegoto_entrypoint_6 bamovegoto_entrypoint_6_shared
#undef _bamovegoto_entrypoint_7
#define bamovegoto_entrypoint_7 bamovegoto_entrypoint_7_shared
#undef _bamovegoto_entrypoint_8
#define bamovegoto_entrypoint_8 bamovegoto_entrypoint_8_shared
#undef _bamovegoto_entrypoint_9
#define bamovegoto_entrypoint_9 bamovegoto_entrypoint_9_shared
#undef _bamovegoto_entrypoint_10
#define bamovegoto_entrypoint_10 bamovegoto_entrypoint_10_shared
#undef _bamovegoto_entrypoint_11
#define bamovegoto_entrypoint_11 bamovegoto_entrypoint_11_shared
#undef _bamovegoto_entrypoint_12
#define bamovegoto_entrypoint_12 bamovegoto_entrypoint_12_shared
#undef _bamovegoto_entrypoint_13
#define bamovegoto_entrypoint_13 bamovegoto_entrypoint_13_shared
#undef _bamovegoto_entrypoint_14
#define bamovegoto_entrypoint_14 bamovegoto_entrypoint_14_shared

#include "../../../../include/common.h"
#include "../../../../include/ba/move/goto.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1E75920.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1EC8070.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/physicstypes.h"

static BaMoveGoto *bamovegoto_get(PlayerState *self) {
    return BA_MOVE_GOTO(self);
}

void func_80800000_bamovegoto(PlayerState *self, s32 state) {
    if (state == BA_MOVE_GOTO_STATE_0_NONE || state == BA_MOVE_GOTO_STATE_6_DONE) {
        baphysics_set_target_horizontal_velocity(self, 0.0f);
        func_8009BA9C(self, NULL);
    }
    bamovegoto_get(self)->state = state;
}

void bamovegoto_entrypoint_0(PlayerState *self) {
    bamovegoto_get(self)->easing = NULL;
    bamovegoto_get(self)->onStep = NULL;
    bamovegoto_get(self)->speed = 0.0f;
    bamovegoto_get(self)->isInterpolated = TRUE;
    bamovegoto_get(self)->hasGravity = FALSE;
    bamovegoto_get(self)->state = BA_MOVE_GOTO_STATE_0_NONE;
    bamovegoto_get(self)->duration = 1.0f;
    bamovegoto_get(self)->elapsed = 0.0f;
    ml_vec3f_clear(bamovegoto_get(self)->start);
    ml_vec3f_clear(bamovegoto_get(self)->target);
}

void bamovegoto_entrypoint_1(PlayerState *self) {
    ml_vec3f_copy(self->unkC8->unk4, bamovegoto_get(self)->target);
    player_setCoords(self, bamovegoto_get(self)->target);
    func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_6_DONE);
}

f32 bamovegoto_entrypoint_2(PlayerState *self) {
    return bamovegoto_get(self)->elapsed;
}

f32 bamovegoto_entrypoint_3(PlayerState *self) {
    return ml_vec3f_distance(bamovegoto_get(self)->start, bamovegoto_get(self)->target);
}

s32 bamovegoto_entrypoint_4(PlayerState *self) {
    return bamovegoto_get(self)->state == BA_MOVE_GOTO_STATE_6_DONE;
}

void bamovegoto_entrypoint_5(PlayerState *self) {
    func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_0_NONE);
}

void bamovegoto_entrypoint_6(PlayerState *self) {
    bamovegoto_get(self)->state = BA_MOVE_GOTO_STATE_0_NONE;
}

void bamovegoto_entrypoint_7(PlayerState *self, f32 duration) {
    bamovegoto_get(self)->duration = duration;
}

void bamovegoto_entrypoint_8(PlayerState *self, f32 speed) {
    bamovegoto_get(self)->speed = speed;
}

void bamovegoto_entrypoint_9(PlayerState *self, s8 is_interpolated) {
    bamovegoto_get(self)->isInterpolated = is_interpolated;
}

void bamovegoto_entrypoint_10(PlayerState *self, s8 has_gravity) {
    bamovegoto_get(self)->hasGravity = has_gravity;
}

void bamovegoto_entrypoint_11(PlayerState *self, BaMoveGotoEasing easing, BaMoveGotoStepCallback on_step) {
    bamovegoto_get(self)->easing = easing;
    bamovegoto_get(self)->onStep = on_step;
}

void bamovegoto_entrypoint_12(PlayerState *self, f32 target[3]) {
    ml_vec3f_copy(bamovegoto_get(self)->target, target);
}

void bamovegoto_entrypoint_13(PlayerState *self) {
    baphysics_set_type(self, BA_PHYSICS_C_GOTO);
    if (bamovegoto_get(self)->isInterpolated == TRUE) {
        func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_2_START_INTERPOLATE);
        return;
    }
    func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_4_START_WALK);
}

static void bamovegoto_beginInterpolation(PlayerState *self) {
    f32 offset[3];

    player_getCoords(self, bamovegoto_get(self)->start);
    if (bamovegoto_get(self)->speed != 0.0f) {
        ml_getdiff_vec3f(offset, bamovegoto_get(self)->target, bamovegoto_get(self)->start);
        bamovegoto_get(self)->duration = ml_vec2f_magnitude(offset) / bamovegoto_get(self)->speed;
    }
    bamovegoto_get(self)->elapsed = 0.0f;
    func_8009BA9C(self, NULL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_3_INTERPOLATE);
}

static void bamovegoto_interpolate(PlayerState *self) {
    BaMoveGoto *move = bamovegoto_get(self);
    f32 progress;
    f32 eased_progress;
    f32 previous_position[3];
    s32 i;

    move->elapsed += time_getDelta();
    progress = ml_map_f(move->elapsed, 0.0f, move->duration, 0.0f, 1.0f);
    eased_progress = (move->easing != NULL) ? move->easing(self, progress) : progress;
    ml_vec3f_copy(previous_position, self->unkC8->unk4);
    for (i = 0; i < 3; i++) {
        self->unkC8->unk4[i] = ml_mapNormal_f(eased_progress, move->start[i], move->target[i]);
    }
    if (move->onStep != NULL) {
        move->onStep(self, self->unkC8->unk4, progress);
    }
    ml_getdiff_vec3f(self->unkC8->unk10, self->unkC8->unk4, previous_position);
    ml_vec3f_apply_scale(self->unkC8->unk10, 1.0f / time_getDelta());
    baphysics_set_target_horizontal_velocity(self, ml_vec3f_magnitude(self->unkC8->unk10));
    if (progress == 1.0f) {
        func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_6_DONE);
    }
}

static void bamovegoto_walk(PlayerState *self) {
    ba_unknown_C8_s *physics;
    f32 delta = time_getDelta();
    f32 velocity[3];

    ml_getdiff_vec3f(velocity, bamovegoto_get(self)->target, self->unkC8->unk4);
    velocity[1] = 0.0f;
    if (ml_vec2f_magnitude(velocity) <= bamovegoto_get(self)->speed * delta) {
        func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_6_DONE);
    } else {
        ml_vec3f_set_length(velocity, bamovegoto_get(self)->speed);
    }
    self->unkC8->unk10[0] = velocity[0];
    self->unkC8->unk10[2] = velocity[2];
    if (bamovegoto_get(self)->hasGravity) {
        physics = self->unkC8;
        physics->unk10[1] += physics->unk34[0] * delta;
        if (physics->unk10[1] < physics->unk34[1]) {
            physics->unk10[1] = physics->unk34[1];
        }
    }
    ml_getScaledVec3f(self->unkC8->unk28, self->unkC8->unk10, delta);
    baphysics_set_target_horizontal_velocity(self, ml_vec3f_magnitude(self->unkC8->unk10));
    ml_vec3f_add(self->unkC8->unk4, self->unkC8->unk28);
}

void bamovegoto_entrypoint_14(PlayerState *self) {
    switch (bamovegoto_get(self)->state) {
        case BA_MOVE_GOTO_STATE_2_START_INTERPOLATE:
            bamovegoto_beginInterpolation(self);
            break;

        case BA_MOVE_GOTO_STATE_3_INTERPOLATE:
            bamovegoto_interpolate(self);
            break;

        case BA_MOVE_GOTO_STATE_4_START_WALK:
            player_getCoords(self, bamovegoto_get(self)->start);
            func_80800000_bamovegoto(self, BA_MOVE_GOTO_STATE_5_WALK);
            break;

        case BA_MOVE_GOTO_STATE_5_WALK:
            bamovegoto_walk(self);
            break;

        default:
            break;
    }
}
