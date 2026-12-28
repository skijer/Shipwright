#include "../../../../../port/generated/entrypoints.h"
#undef _bsdroneslide_entrypoint_0
#define bsdroneslide_entrypoint_0 bsdroneslide_entrypoint_0_shared
#undef _bsdroneslide_entrypoint_1
#define bsdroneslide_entrypoint_1 bsdroneslide_entrypoint_1_shared
#undef _bsdroneslide_entrypoint_2
#define bsdroneslide_entrypoint_2 bsdroneslide_entrypoint_2_shared

#include "../../../../include/bs/drone/slide.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/key.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/stick.h"
#include "../../../../include/ba/timer.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/bs/state.h"
#include "../../../../include/buttons.h"
#include "../../../../include/core1/1E2B200.h"
#include "../../../../include/core2/1E66990.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E75710.h"
#include "../../../../include/core2/1E76CC0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E7D460.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/core2/1ECB0F0.h"
#include "../../../../include/physicstypes.h"
#include "../../../../include/player.h"

s32 func_800F1988(f32 normal[3], f32 *slope, f32 *yaw);
void _badust_entrypoint_7(PlayerState *self);


void func_80800000_bsdroneslide(PlayerState *self, enum asset_e anim_id, f32 duration) {
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_3_LOCKED_ROTATION);
    func_8009BFE4(self, 800.0f, 8.0f);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_8009D658(self);
    _batimer_set(self, 0xA, 1.0f);
}

void func_80800080_bsdroneslide(PlayerState *self, s32 direction) {
    s32 anim_id;
    f32 duration;

    switch (direction) {
        case 1:
            _badata_entrypoint_13(self, &anim_id, &duration);
            func_80800000_bsdroneslide(self, anim_id, duration);
            break;

        case 2:
            _badata_entrypoint_12(self, &anim_id, &duration);
            func_80800000_bsdroneslide(self, anim_id, duration);
            break;

        default:
            break;
    }
    self->unk190.droneSlideDirection = direction;
}

s32 func_80800110_bsdroneslide(PlayerState *self, f32 *slope, f32 *yaw) {
    f32 normal[3];

    func_800963C0(self, normal);
    return func_800F1988(normal, slope, yaw);
}

void func_808001F4_bsdroneslide(PlayerState *self, f32 slope_yaw) {
    f32 current_yaw;
    f32 yaw_difference;

    if (bastick_distance(self) != 0.0f) {
        slope_yaw += func_800F0DC0(func_800F1DCC(bastick_getAngleRelativeToBanjo(self), slope_yaw), 60.0f);
    }
    current_yaw = func_8009BB18(self);
    yaw_difference = func_800F1DCC(slope_yaw, current_yaw);
    baphysics_set_target_yaw(self, current_yaw + yaw_difference * time_getDelta());
    func_800A4DA4(self, 8);
}

void bsdroneslide_entrypoint_0(PlayerState *self) {
    f32 slope;
    f32 slope_yaw;
    f32 relative_yaw;
    s32 direction = 1;

    self->unk190.droneSlideDirection = 0;
    if (func_8008E148(self)) {
        func_80800110_bsdroneslide(self, &slope, &slope_yaw);
        relative_yaw = ml_normalizeAngle_f(yaw_get(self) - slope_yaw);
        if (relative_yaw < 90.0f || relative_yaw > 270.0f) {
            direction = 2;
        }
        baphysics_set_target_yaw(self, slope_yaw);
    }
    func_80800080_bsdroneslide(self, direction);
}

void bsdroneslide_entrypoint_1(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 slope;
    f32 slope_yaw;

    func_8009D658(self);
    _batimer_decrement(self, 0xA);
    if (func_8008E148(self)) {
        if (func_80800110_bsdroneslide(self, &slope, &slope_yaw)) {
            if (self->unk190.droneSlideDirection == 1) {
                yaw_setIdeal(self, slope_yaw + 180.0f);
                func_8009BF5C(self, -slope);
            } else {
                yaw_setIdeal(self, slope_yaw);
                func_8009BF5C(self, slope);
            }
            baphysics_set_target_horizontal_velocity(self, ml_map_f(slope, 20.0f, 60.0f, 550.0f, 700.0f));
            func_808001F4_bsdroneslide(self, slope_yaw);
        } else {
            baphysics_set_target_horizontal_velocity(self, 500.0f);
        }
        _badust_entrypoint_7(self);
    } else {
        next_state = _badata_entrypoint_24(self);
    }
    if (player_inWater(self)) {
        next_state = _badata_entrypoint_24(self);
    }
    if (_batimer_isZero(self, 0xA) && bakey_pressed(self, BUTTON_A)) {
        next_state = _badata_entrypoint_25(self);
    }
    bs_setState(self, next_state);
}

void bsdroneslide_entrypoint_2(PlayerState *self) {
    func_8009BF5C(self, 0.0f);
    func_800A4E30(self);
}
