#include "../../../../../port/generated/entrypoints.h"
#undef _bamovespline_entrypoint_0
#define bamovespline_entrypoint_0 bamovespline_entrypoint_0_shared
#undef _bamovespline_entrypoint_1
#define bamovespline_entrypoint_1 bamovespline_entrypoint_1_shared
#undef _bamovespline_entrypoint_2
#define bamovespline_entrypoint_2 bamovespline_entrypoint_2_shared
#undef _bamovespline_entrypoint_3
#define bamovespline_entrypoint_3 bamovespline_entrypoint_3_shared
#undef _bamovespline_entrypoint_4
#define bamovespline_entrypoint_4 bamovespline_entrypoint_4_shared
#undef _bamovespline_entrypoint_5
#define bamovespline_entrypoint_5 bamovespline_entrypoint_5_shared
#undef _bamovespline_entrypoint_6
#define bamovespline_entrypoint_6 bamovespline_entrypoint_6_shared
#undef _bamovespline_entrypoint_7
#define bamovespline_entrypoint_7 bamovespline_entrypoint_7_shared
#undef _bamovespline_entrypoint_8
#define bamovespline_entrypoint_8 bamovespline_entrypoint_8_shared
#undef _bamovespline_entrypoint_9
#define bamovespline_entrypoint_9 bamovespline_entrypoint_9_shared
#undef _bamovespline_entrypoint_10
#define bamovespline_entrypoint_10 bamovespline_entrypoint_10_shared

#include "../../../../include/common.h"
#include "../../../../include/ba/move/spline.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/stick.h"
#include "../../../../include/bs.h"
#include "../../../../include/core1/1E2B200.h"
#include "../../../../include/core2/1E75920.h"
#include "../../../../include/core2/1EA1270.h"
#include "../../../../include/core2/1EB2130.h"
#include "../../../../include/core2/1EAF950.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1EC8070.h"
#include "../../../../include/core2/1ECB0F0.h"
#include "../../../../include/core2/1ECB9F0.h"


void func_800C810C(Unk800C7A68 *spline, f32 progress, f32 normal[3], f32 tangent[3]);
f32 func_800C7FD4(Unk800C7A68 *spline, f32 progress, f32 distance);
f32 func_800C82CC(Unk800C7A68 *spline, f32 position[3]);

static BaMoveSpline *bamovespline_get(PlayerState *self) {
    return BA_MOVE_SPLINE(self);
}

static void bamovespline_samplePoint(Unk800C7A68 *spline, f32 progress, f32 point[3]) {
    func_800C7A68(spline, progress, point);
}

void func_80800000_bamovespline(PlayerState *self) {
    ba_unknown_C8_s *physics = self->unkC8;
    f32 facing[3];
    f32 velocity[3];
    f32 scaled_velocity[3];
    f32 drift[3];

    ml_vec3f_getVecFromYaw(physics->unk1C, physics->unk40[0], physics->unk34[2]);
    velocity[0] = self->unkC8->unk10[0];
    velocity[1] = 0.0f;
    velocity[2] = self->unkC8->unk10[2];
    ml_vec3f_copy(facing, self->unkC8->unk1C);
    facing[1] = 0.0f;
    ml_getScaledVec3f(drift, facing, func_800D8840(2));
    ml_getScaledVec3f(scaled_velocity, velocity, func_800D8840(2));
    ml_vec3f_subtract(drift, scaled_velocity);
    ml_vec3f_apply_scale(drift, time_getDelta() * 30.0f);
    ml_vec3f_add(self->unkC8->unk10, drift);
    func_800F2168(self->unkC8->unk10, 0.0001f);
}

void func_808000F4_bamovespline(PlayerState *self, s32 state) {
    switch (state) {
        case 1:
            bamovespline_get(self)->isAtEnd = FALSE;
            bamovespline_get(self)->isAtStart = FALSE;
            bamovespline_get(self)->step = 0.0f;
            break;

        case 3:
            player_getCoords(self, bamovespline_get(self)->anchor);
            break;

        default:
            break;
    }
    bamovespline_get(self)->state = state;
}

void bamovespline_entrypoint_0(PlayerState *self, f32 normal[3]) {
    f32 tangent[3];

    if (bamovespline_get(self)->state != BA_MOVE_SPLINE_STATE_4_FOLLOW) {
        ml_vec3f_assign_value(normal, 0.0f, 1.0f, 0.0f);
        return;
    }
    func_800C810C(func_800D7520(bamovespline_get(self)->splineId), bamovespline_get(self)->progress, normal, tangent);
}

s32 bamovespline_entrypoint_1(PlayerState *self, f32 radius) {
    BaMoveSpline *spline_state = bamovespline_get(self);
    Unk800C7A68 *spline;
    f32 current_point[3];
    f32 start_point[3];

    if (spline_state->state != BA_MOVE_SPLINE_STATE_4_FOLLOW) {
        return FALSE;
    }
    if (spline_state->step >= 0.0f) {
        return FALSE;
    }
    spline = func_800D7520(spline_state->splineId);
    bamovespline_samplePoint(spline, bamovespline_get(self)->progress, current_point);
    bamovespline_samplePoint(spline, 0.0f, start_point);
    return ml_vec3f_distance_sq(current_point, start_point) < radius * radius;
}

u8 bamovespline_entrypoint_2(PlayerState *self) {
    return bamovespline_get(self)->isAtEnd;
}

u8 bamovespline_entrypoint_3(PlayerState *self) {
    return bamovespline_get(self)->isAtStart;
}

s32 bamovespline_entrypoint_4(PlayerState *self) {
    return bamovespline_get(self)->state == BA_MOVE_SPLINE_STATE_4_FOLLOW;
}

void bamovespline_entrypoint_5(PlayerState *self) {}

void bamovespline_entrypoint_6(PlayerState *self) {
    bamovespline_get(self)->state = 0;
    func_808000F4_bamovespline(self, 1);
}

void bamovespline_entrypoint_7(PlayerState *self, s16 spline_id) {
    bamovespline_get(self)->splineId = spline_id;
}

void bamovespline_entrypoint_8(PlayerState *self) {
    func_808000F4_bamovespline(self, BA_MOVE_SPLINE_STATE_2_ATTACH);
}

void bamovespline_entrypoint_9(PlayerState *self, f32 progress) {
    bamovespline_get(self)->progress = progress;
    func_808000F4_bamovespline(self, BA_MOVE_SPLINE_STATE_4_FOLLOW);
}

void func_80800374_bamovespline(PlayerState *self) {
    Unk800C7A68 *spline = func_800D7520(bamovespline_get(self)->splineId);
    f32 anchor[3];
    f32 point[3];
    f32 spline_yaw;
    f32 yaw_difference;
    f32 step;
    f32 point_distance;

    ml_vec3f_copy(anchor, bamovespline_get(self)->anchor);
    bamovespline_samplePoint(spline, bamovespline_get(self)->progress, point);
    spline_yaw = func_800F1DF4(anchor, point);
    if (bastick_distance(self) != 0.0f) {
        if (mlAbsF(func_800F1DCC(spline_yaw, bastick_getAngleRelativeToBanjo(self))) < 90.0f) {
            baphysics_set_target_yaw(self, spline_yaw);
        } else {
            baphysics_set_target_yaw(self, ml_normalizeAngle_f(spline_yaw + 180.0f));
        }
    }
    func_80800000_bamovespline(self);
    yaw_difference = func_800F1DCC(spline_yaw, self->unkC8->unk40[0]);
    bamovespline_get(self)->isAtStart = mlAbsF(yaw_difference) > 40.0f;
    step = time_getDelta() * ml_vec2f_magnitude(self->unkC8->unk10);
    bamovespline_get(self)->step = step;
    ml_getdiff_vec3f(self->unkC8->unk28, point, anchor);
    ml_vec3f_set_length(self->unkC8->unk28, step);
    if (mlAbsF(yaw_difference) > 90.0f) {
        ml_vec3f_apply_scale(self->unkC8->unk28, -1.0f);
    }
    ml_vec3f_add(self->unkC8->unk4, self->unkC8->unk28);
    point_distance = ml_vec3f_distance(point, anchor);
    if (point_distance < ml_vec3f_distance(self->unkC8->unk4, anchor)) {
        func_808000F4_bamovespline(self, BA_MOVE_SPLINE_STATE_4_FOLLOW);
    }
}

void func_8080057C_bamovespline(PlayerState *self) {
    Unk800C7A68 *spline;
    f32 previous_point[3];
    f32 step;

    if (bastick_distance(self) != 0.0f) {
        baphysics_set_target_yaw(self, bastick_getAngle(self));
    }
    func_80800000_bamovespline(self);
    spline = func_800D7520(bamovespline_get(self)->splineId);
    bamovespline_samplePoint(spline, bamovespline_get(self)->progress, previous_point);
    step = ml_vec2f_magnitude(self->unkC8->unk10);
    if (func_8009BB18(self) > 180.0f) {
        step = -step;
    }
    bamovespline_get(self)->progress = func_800C7FD4(spline, bamovespline_get(self)->progress, step);
    bamovespline_get(self)->step = step;
    bamovespline_get(self)->isAtEnd = step > 0.0f && bamovespline_get(self)->progress == 1.0f;
    bamovespline_get(self)->isAtStart = step < 0.0f && bamovespline_get(self)->progress == 0.0f;
    bamovespline_samplePoint(spline, bamovespline_get(self)->progress, self->unkC8->unk4);
    ml_getdiff_vec3f(self->unkC8->unk28, self->unkC8->unk4, previous_point);
}

void bamovespline_entrypoint_10(PlayerState *self) {
    f32 position[3];

    switch (bamovespline_get(self)->state) {
        case BA_MOVE_SPLINE_STATE_2_ATTACH:
            player_getCoords(self, position);
            bamovespline_get(self)->progress = func_800C82CC(func_800D7520(bamovespline_get(self)->splineId), position);
            func_808000F4_bamovespline(self, BA_MOVE_SPLINE_STATE_3_APPROACH);
            break;

        case BA_MOVE_SPLINE_STATE_3_APPROACH:
            func_80800374_bamovespline(self);
            break;

        case BA_MOVE_SPLINE_STATE_4_FOLLOW:
            func_8080057C_bamovespline(self);
            break;

        default:
            break;
    }
}
