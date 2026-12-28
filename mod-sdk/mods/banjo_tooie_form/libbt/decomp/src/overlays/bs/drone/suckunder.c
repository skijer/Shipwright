#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronesuckunder_entrypoint_0
#define bsdronesuckunder_entrypoint_0 bsdronesuckunder_entrypoint_0_shared
#undef _bsdronesuckunder_entrypoint_1
#define bsdronesuckunder_entrypoint_1 bsdronesuckunder_entrypoint_1_shared
#undef _bsdronesuckunder_entrypoint_2
#define bsdronesuckunder_entrypoint_2 bsdronesuckunder_entrypoint_2_shared
#undef _bsdronesuckunder_entrypoint_3
#define bsdronesuckunder_entrypoint_3 bsdronesuckunder_entrypoint_3_shared

#include "../../../../include/bs/drone/suckunder.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/timer.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E72EA0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1EC8070.h"
#include "../../../../include/physicstypes.h"

void func_80800000_bsdronesuckunder(PlayerState *self) {
    f32 velocity[3];

    ml_vec3f_assign_value(velocity, 0.0f, -333.3333f, 0.0f);
    func_8009BA9C(self, velocity);
}

void bsdronesuckunder_entrypoint_0(PlayerState *self) {
    func_800961A0(self, 0);
}

void bsdronesuckunder_entrypoint_1(PlayerState *self) {
    enum asset_e anim_id;
    f32 duration;

    _badata_entrypoint_4(self, &anim_id, &duration);
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_8_UNKNOWN);
    _batimer_set(self, 0xA, 0.3f);
    func_800961A0(self, 1);
    func_80800000_bsdronesuckunder(self);
}

void bsdronesuckunder_entrypoint_2(PlayerState *self) {
    switch (func_8009E6EC(self)) {
        case 0x26:
        case 0x51:
        case 0x52:
        case 0x6A:
            func_80099B94(self);
            break;

        default:
            func_80099AA8(self);
            break;
    }
}

void bsdronesuckunder_entrypoint_3(PlayerState *self) {
    _batimer_decrement(self, 0xA);
    if (_batimer_get(self, 0xA) != 0.0f) {
        func_80800000_bsdronesuckunder(self);
        return;
    }
    func_8009BA9C(self, NULL);
}
