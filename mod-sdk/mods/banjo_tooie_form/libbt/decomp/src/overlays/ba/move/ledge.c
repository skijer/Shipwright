#include "../../../../../port/generated/entrypoints.h"
#undef _bamoveledge_entrypoint_0
#define bamoveledge_entrypoint_0 bamoveledge_entrypoint_0_shared
#undef _bamoveledge_entrypoint_1
#define bamoveledge_entrypoint_1 bamoveledge_entrypoint_1_shared
#undef _bamoveledge_entrypoint_2
#define bamoveledge_entrypoint_2 bamoveledge_entrypoint_2_shared
#undef _bamoveledge_entrypoint_3
#define bamoveledge_entrypoint_3 bamoveledge_entrypoint_3_shared

#include "../../../../include/ba/move/ledge.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1EC8070.h"

s32 bamoveledge_entrypoint_0(void) {
    return 0x4;
}

void bamoveledge_entrypoint_1(PlayerState *self) {}

void bamoveledge_entrypoint_2(PlayerState *self) {}

void bamoveledge_entrypoint_3(PlayerState *self) {
    f32 position[3];
    f32 velocity[3];

    func_8009BC08(self, position);
    func_8009BB24(self, velocity);
    ml_vec3f_apply_scale(velocity, time_getDelta());
    ml_vec3f_add(position, velocity);
    func_8009B98C(self, position);
}
