#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronegoto_entrypoint_0
#define bsdronegoto_entrypoint_0 bsdronegoto_entrypoint_0_shared
#undef _bsdronegoto_entrypoint_1
#define bsdronegoto_entrypoint_1 bsdronegoto_entrypoint_1_shared
#undef _bsdronegoto_entrypoint_2
#define bsdronegoto_entrypoint_2 bsdronegoto_entrypoint_2_shared
#undef _bsdronegoto_entrypoint_3
#define bsdronegoto_entrypoint_3 bsdronegoto_entrypoint_3_shared

#include "../../../../include/bs/drone/goto.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/drone.h"
#include "../../../../include/ba/move/goto.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1E66990.h"
#include "../../../../include/core2/1E6B700.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E72EA0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E7BFA0.h"
#include "../../../../include/core2/1ECB0F0.h"
#include "../../../../include/physicstypes.h"
#include "../../../../include/player.h"
#include "../../../../include/transformations.h"

void _gcgoto_entrypoint_14(s32 is_active);
void func_8009FF00(PlayerState *self);
u8 func_80095898(PlayerState *self);


void func_80800000_bsdronegoto(PlayerState *self, s32 substate) {
    switch (self->unk190.droneSubstate) {
        case 1:
            func_80800148_bsdronegoto(self);
            break;

        case 2:
            func_8080032C_bsdronegoto(self);
            break;

        default:
            break;
    }
    self->unk190.droneSubstate = substate;
    switch (substate) {
        case 1:
            func_808000C0_bsdronegoto(self);
            break;

        case 2:
            func_80800150_bsdronegoto(self);
            break;

        default:
            break;
    }
}

s32 func_8080009C_bsdronegoto(PlayerState *self) {
    return player_getTransformation(self) != TRANSFORM_12_TREXSMALL;
}

void func_808000C0_bsdronegoto(PlayerState *self) {
    func_8009B7C0(self);
}

void func_808000E0_bsdronegoto(PlayerState *self) {
    func_8009B7C0(self);
    if ((func_8080009C_bsdronegoto(self) && player_inWater(self)) || player_isStable(self)) {
        func_80800000_bsdronegoto(self, 2);
    }
}

void func_80800148_bsdronegoto(PlayerState *self) {}

void func_80800150_bsdronegoto(PlayerState *self) {
    enum asset_e anim_id;
    f32 duration;
    f32 target[3];
    f32 speed;

    _badata_entrypoint_1(self, &anim_id, &duration);
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    _badrone_entrypoint_8(self, target, &duration, &speed);
    _bamovegoto_entrypoint_0(self);
    _bamovegoto_entrypoint_12(self, target);
    if (duration != 0.0f) {
        _bamovegoto_entrypoint_9(self, 1);
        _bamovegoto_entrypoint_7(self, duration);
    } else {
        _bamovegoto_entrypoint_9(self, 2);
        _bamovegoto_entrypoint_8(self, speed);
    }
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_0_NONE);
    self->unk198.droneSavedValue = func_80095898(self);
    if (_badrone_entrypoint_7(self)) {
        func_800961A0(self, 0);
        _bamovegoto_entrypoint_10(self, 1);
    } else {
        func_800961A0(self, 1);
    }
    _bamovegoto_entrypoint_13(self);
}

void func_8080026C_bsdronegoto(PlayerState *self) {
    f32 velocity[3];
    f32 yaw;

    func_8009BB24(self, velocity);
    if (func_800F1EA4(velocity, &yaw)) {
        yaw_setIdeal(self, yaw);
    }
    func_8009FF00(self);
    if (!_bamovegoto_entrypoint_4(self) || self->unk194.droneHasArrived != 0) {
        return;
    }
    self->unk194.droneHasArrived++;
    if (_badrone_entrypoint_9(self) == 1) {
        bs_setState(self, func_8008E124(self) ? _badata_entrypoint_32(self) : _badata_entrypoint_34(self));
    }
    _badrone_entrypoint_6(self);
}

void func_8080032C_bsdronegoto(PlayerState *self) {
    func_800961A0(self, self->unk198.droneSavedValue);
}

void bsdronegoto_entrypoint_0(PlayerState *self) {
    self->unk190.droneSubstate = 0;
    self->unk194.droneHasArrived = 0;
    _gcgoto_entrypoint_14(1);
    func_80091E48(self, 0x3F);
    if (!player_isStable(self) && _badata_entrypoint_14(self)) {
        func_80800000_bsdronegoto(self, 1);
        return;
    }
    func_80800000_bsdronegoto(self, 2);
}

void bsdronegoto_entrypoint_1(PlayerState *self) {
    switch (self->unk190.droneSubstate) {
        case 1:
            func_808000E0_bsdronegoto(self);
            break;

        case 2:
            func_8080026C_bsdronegoto(self);
            break;

        default:
            break;
    }
}

void bsdronegoto_entrypoint_2(PlayerState *self) {
    func_80800000_bsdronegoto(self, 0);
    func_80091E6C(self);
    _gcgoto_entrypoint_14(0);
}

void bsdronegoto_entrypoint_3(PlayerState *self) {
    if (self->unk194.droneHasArrived != 0) {
        func_80099B94(self);
        return;
    }
    switch (func_8009E6EC(self)) {
        case 0x56:
        case 0x5D:
        case 0x61:
        case 0x62:
        case 0x63:
        case 0x95:
        case 0x96:
            func_80099B94(self);
            break;

        case 0x8F:
            _bamovegoto_entrypoint_1(self);
            func_8009E830(self, 2);
            break;

        default:
            func_80099AA8(self);
            break;
    }
}
