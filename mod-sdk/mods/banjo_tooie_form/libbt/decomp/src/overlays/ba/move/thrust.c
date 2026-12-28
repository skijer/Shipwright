#include "../../../../../port/generated/entrypoints.h"
#undef _bamovethrust_entrypoint_0
#define bamovethrust_entrypoint_0 bamovethrust_entrypoint_0_shared
#undef _bamovethrust_entrypoint_1
#define bamovethrust_entrypoint_1 bamovethrust_entrypoint_1_shared
#undef _bamovethrust_entrypoint_2
#define bamovethrust_entrypoint_2 bamovethrust_entrypoint_2_shared
#undef _bamovethrust_entrypoint_3
#define bamovethrust_entrypoint_3 bamovethrust_entrypoint_3_shared
#undef _bamovethrust_entrypoint_4
#define bamovethrust_entrypoint_4 bamovethrust_entrypoint_4_shared
#undef _bamovethrust_entrypoint_5
#define bamovethrust_entrypoint_5 bamovethrust_entrypoint_5_shared
#undef _bamovethrust_entrypoint_6
#define bamovethrust_entrypoint_6 bamovethrust_entrypoint_6_shared

#include "../../../../include/common.h"
#include "../../../../include/ba/move/thrust.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1E75710.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1EC8070.h"

static BaMoveThrust *bamovethrust_get(PlayerState *self) {
    return BA_MOVE_THRUST(self);
}

void func_80800000_bamovethrust(PlayerState *self, f32 velocity[3], f32 thrust) {
    f32 pitch = func_8009BFCC(self);

    func_800EF4E4(velocity, pitch, yaw_get(self), 0.0f, 0.0f, thrust);
}

void bamovethrust_entrypoint_0(PlayerState *self) {}

void bamovethrust_entrypoint_1(PlayerState *self) {
    bamovethrust_get(self)->thrust = 1.0f;
    bamovethrust_get(self)->drag = 1.0f;
    bamovethrust_get(self)->unk88 = 1.0f;
}

void bamovethrust_entrypoint_2(PlayerState *self, f32 thrust) {
    func_80800000_bamovethrust(self, self->unkC8->unk10, thrust);
}

void bamovethrust_entrypoint_3(PlayerState *self, f32 thrust) {
    bamovethrust_get(self)->thrust = thrust;
}

void bamovethrust_entrypoint_4(PlayerState *self, f32 drag) {
    bamovethrust_get(self)->drag = drag;
}

void bamovethrust_entrypoint_5(PlayerState *self) {
    ba_unknown_C8_s *physics;
    f32 thrust_velocity[3];
    f32 kept_velocity[3];
    f32 delta;

    func_80800000_bamovethrust(self, thrust_velocity, bamovethrust_get(self)->thrust);
    ml_vec3f_copy(kept_velocity, self->unkC8->unk10);
    ml_vec3f_apply_scale(kept_velocity, bamovethrust_get(self)->drag);
    ml_vec3f_sum(self->unkC8->unk10, kept_velocity, thrust_velocity);
    delta = time_getDelta();
    physics = self->unkC8;
    physics->unk10[1] += physics->unk34[0] * delta;
    if (physics->unk10[1] < physics->unk34[1]) {
        physics->unk10[1] = physics->unk34[1];
    }
    ml_getScaledVec3f(self->unkC8->unk28, self->unkC8->unk10, delta);
    ml_vec3f_add(self->unkC8->unk4, self->unkC8->unk28);
}

f32 bamovethrust_entrypoint_6(PlayerState *self) {
    return bamovethrust_get(self)->thrust;
}
