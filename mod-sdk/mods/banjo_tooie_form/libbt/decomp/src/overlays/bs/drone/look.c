#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronelook_entrypoint_0
#define bsdronelook_entrypoint_0 bsdronelook_entrypoint_0_shared
#undef _bsdronelook_entrypoint_1
#define bsdronelook_entrypoint_1 bsdronelook_entrypoint_1_shared
#undef _bsdronelook_entrypoint_2
#define bsdronelook_entrypoint_2 bsdronelook_entrypoint_2_shared
#undef _bsdronelook_entrypoint_3
#define bsdronelook_entrypoint_3 bsdronelook_entrypoint_3_shared
#undef _bsdronelook_entrypoint_4
#define bsdronelook_entrypoint_4 bsdronelook_entrypoint_4_shared

#include "../../../../include/bs/drone/look.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/fpctrl.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/bs/state.h"
#include "../../../../include/core2/1E72EA0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E7BFA0.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/physicstypes.h"
#include "../../../../include/transformations.h"

void _bafpctrl_entrypoint_13(PlayerState *self, s32 arg1);
s32 _bafpctrl_entrypoint_6(PlayerState *self);
void func_800A4EC8(PlayerState *self);
void func_800A4E94(PlayerState *self);
u8 func_800A3404(PlayerState *self);

void bsdronelook_entrypoint_0(PlayerState *self) {
    if (_bafpctrl_entrypoint_4(self) == 2) {
        _bafpctrl_entrypoint_13(self, 1);
    }
    if (_bafpctrl_entrypoint_6(self)) {
        func_800A4EC8(self);
        _bafpctrl_entrypoint_17(self);
    }
}

void bsdronelook_entrypoint_1(PlayerState *self) {
    enum asset_e anim_id;
    f32 duration;

    _badata_entrypoint_3(self, &anim_id, &duration);
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_8009BA9C(self, NULL);
    if (_bafpctrl_entrypoint_4(self) == 3) {
        return;
    }
    func_800A4E94(self);
    switch (player_getTransformation(self)) {
        case TRANSFORM_2_SNOWBALL:
        case TRANSFORM_8_STONY:
        case TRANSFORM_A_BANJO:
        case TRANSFORM_D_MUMBO:
        case TRANSFORM_E_GOLDENGOLIATH:
        case TRANSFORM_F_DETONATOR:
        case TRANSFORM_10_VAN:
        case TRANSFORM_11_CLOCKWORK:
        case TRANSFORM_12_TREXSMALL:
        case TRANSFORM_13_TREXLARGE:
            _bafpctrl_entrypoint_11(self, 4, 1);
            break;

        default:
            break;
    }
    _bafpctrl_entrypoint_16(self, 3);
}

f32 bsdronelook_entrypoint_2(f32 pitch) {
    if (pitch > 180.0f) {
        return ml_max_f(292.0f, pitch);
    }
    if (pitch < -65.0f) {
        return ml_max_f(-65.0f, pitch);
    }
    return ml_min_f(70.0f, pitch);
}

void bsdronelook_entrypoint_3(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_bafpctrl_entrypoint_4(self) != 3 && !func_800A3404(self)) {
        next_state = _badata_entrypoint_34(self);
    }
    bs_setState(self, next_state);
}

void bsdronelook_entrypoint_4(PlayerState *self) {
    func_80099B94(self);
}
