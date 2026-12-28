#include "../../../../port/generated/entrypoints.h"
#undef _baspin_entrypoint_0
#define baspin_entrypoint_0 baspin_entrypoint_0_shared
#undef _baspin_entrypoint_1
#define baspin_entrypoint_1 baspin_entrypoint_1_shared
#undef _baspin_entrypoint_2
#define baspin_entrypoint_2 baspin_entrypoint_2_shared
#undef _baspin_entrypoint_3
#define baspin_entrypoint_3 baspin_entrypoint_3_shared

#include "../../../include/common.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/fpctrl.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/react.h"
#include "../../../include/ba/roll.h"
#include "../../../include/ba/timer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core1/1E2B200.h"
#include "../../../include/core2/1E67DA0.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E6E870.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E75620.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1E7D460.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECB0F0.h"
#include "../../../include/physicstypes.h"
#include "../../../include/ba/spin.h"

void _ncba1p_entrypoint_4(PlayerState *self, s32 arg1);

static BaSpin *baspin_get(PlayerState *self) {
    return self->spin;
}

static s32 baspin_isFirstPersonSpin(PlayerState *self) {
    return baspin_get(self)->mode == 1 && _bafpctrl_entrypoint_4(self) == 3;
}

s32 baspin_entrypoint_0(void) {
    return sizeof(BaSpin);
}

void baspin_entrypoint_1(PlayerState *self) {
    if (baspin_isFirstPersonSpin(self)) {
        _ncba1p_entrypoint_4(func_800A4CA8(self), 1);
    }
    func_8009BD88(self);
    func_8008E95C(self);
    func_800951B4(self);
    yaw_setIdeal(self, func_80092BE8(self));
    yaw_applyIdeal(self);
    func_800931AC(self, 1);
}

void baspin_entrypoint_2(PlayerState *self, enum asset_e anim_id, f32 duration, s8 turns, s32 mode) {
    f32 position[3];
    f32 source[3];
    f32 yaw;

    baspin_get(self)->mode = mode;
    baspin_get(self)->turns = turns;
    _bareact_entrypoint_1(self, func_80099A58(self));
    baanim_playForDuration_once(self, anim_id, duration);
    if (func_800A32EC(self) != 3) {
        func_8009D9D4(self);
    }
    player_getCoords(self, position);
    func_800A32C4(self, source);
    func_800F1E6C(source, position, &yaw);
    yaw_setIdeal(self, yaw);
    yaw_applyIdeal(self);
    baroll_setIdeal(self, 0.0f);
    func_8009BF5C(self, 0.0f);
    baspin_get(self)->startYaw = yaw_get(self);
    func_800931AC(self, 3);
    func_8009328C(self, baspin_get(self)->startYaw);
    baphysics_set_target_horizontal_velocity(self, _bareact_entrypoint_4(self));
    baphysics_set_target_yaw(self, yaw);
    baphysics_set_horizontal_velocity(self, yaw, baphysics_get_target_horizontal_velocity(self));
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 2, BA_PHYSICS_3_LOCKED_ROTATION);
    func_8008E944(self);
    func_8009514C(self);
    _batimer_set(self, 0xB, 1.5f);
    if (baspin_isFirstPersonSpin(self)) {
        _ncba1p_entrypoint_4(func_800A4CA8(self), 0);
    }
}

s32 baspin_entrypoint_3(PlayerState *self) {
    f32 total_rotation = baspin_get(self)->startYaw + (360.0f * baspin_get(self)->turns) + 180.0f;
    f32 yaw = func_80013970(ml_map_f(_batimer_get(self, 0xB), 0.0f, 1.5f, 1.0f, 0.0f) * 90.0f) * total_rotation;

    func_8009328C(self, yaw);
    if (baspin_isFirstPersonSpin(self)) {
        yaw_setIdeal(self, yaw);
        yaw_applyIdeal(self);
    }
    _batimer_decrement(self, 0xB);
    if (baanim_isAt(self, 0.5f)) {
        func_800951B4(self);
    }
    if (_batimer_get(self, 0xB) == 0.0f && baanim_isStopped(self)) {
        return 2;
    }
    return 1;
}
