#include "../../../../port/generated/entrypoints.h"
#undef _bsbabykaz_entrypoint_0
#define bsbabykaz_entrypoint_0 bsbabykaz_entrypoint_0_shared
#undef _bsbabykaz_entrypoint_1
#define bsbabykaz_entrypoint_1 bsbabykaz_entrypoint_1_shared
#undef _bsbabykaz_entrypoint_2
#define bsbabykaz_entrypoint_2 bsbabykaz_entrypoint_2_shared
#undef _bsbabykaz_entrypoint_3
#define bsbabykaz_entrypoint_3 bsbabykaz_entrypoint_3_shared
#undef _bsbabykaz_entrypoint_4
#define bsbabykaz_entrypoint_4 bsbabykaz_entrypoint_4_shared
#undef _bsbabykaz_entrypoint_5
#define bsbabykaz_entrypoint_5 bsbabykaz_entrypoint_5_shared
#undef _bsbabykaz_entrypoint_6
#define bsbabykaz_entrypoint_6 bsbabykaz_entrypoint_6_shared
#undef _bsbabykaz_entrypoint_7
#define bsbabykaz_entrypoint_7 bsbabykaz_entrypoint_7_shared
#undef _bsbabykaz_entrypoint_8
#define bsbabykaz_entrypoint_8 bsbabykaz_entrypoint_8_shared
#undef _bsbabykaz_entrypoint_9
#define bsbabykaz_entrypoint_9 bsbabykaz_entrypoint_9_shared
#undef _bsbabykaz_entrypoint_10
#define bsbabykaz_entrypoint_10 bsbabykaz_entrypoint_10_shared
#undef _bsbabykaz_entrypoint_11
#define bsbabykaz_entrypoint_11 bsbabykaz_entrypoint_11_shared
#undef _bsbabykaz_entrypoint_12
#define bsbabykaz_entrypoint_12 bsbabykaz_entrypoint_12_shared
#undef _bsbabykaz_entrypoint_13
#define bsbabykaz_entrypoint_13 bsbabykaz_entrypoint_13_shared
#undef _bsbabykaz_entrypoint_14
#define bsbabykaz_entrypoint_14 bsbabykaz_entrypoint_14_shared

#include "../../../include/bs/babykaz.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/babykaz.h"
#include "../../../include/ba/drone.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/input.h"
#include "../../../include/ba/key.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/roll.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/timer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs/drone.h"
#include "../../../include/bs/rest.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E6A190.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1ED4E30.h"
#include "../../../include/core2/anctrl.h"
#include "../../../include/player.h"

extern void (*D_80801730_bsbabykaz[])(PlayerState *);
extern void (*D_80801740_bsbabykaz[])(PlayerState *);
extern void (*D_80801750_bsbabykaz[])(PlayerState *);
extern void (*D_80801760_bsbabykaz[])(PlayerState *);
extern void (*D_80801770_bsbabykaz[])(PlayerState *);
extern void (*D_80801780_bsbabykaz[])(PlayerState *);
extern void (*D_80801790_bsbabykaz[])(PlayerState *);
extern void (*D_808017A0_bsbabykaz[])(PlayerState *);

void bsbabykaz_entrypoint_0(PlayerState* self) {
    f32 position[3];
    f32 yaw;

    player_getCoords(self, position);
    yaw = yaw_get(self);
    _cheggclockwork_entrypoint_3(position, yaw, _bababykaz_entrypoint_4(self), self->unk160.object);
}

void func_80800050_bsbabykaz(PlayerState* self) {
    self->unk170 = 0.0f;
}

void func_8080005C_bsbabykaz(PlayerState* self) {
    Unkfunc_800E0960_1* model;

    model = func_80092AD8(self);
    func_800E0AF0(model, 1.0f);
    func_800E0AFC(model, 0x5B, 1.0f, -50.0f, 0.0f, 0.0f);
    func_800E0AFC(model, 0x5D, 1.0f, 0.0f, self->unk170, 0.0f);
    self->unk170 += time_getDelta() * 500.0f;
}

s32 func_808000F8_bsbabykaz(PlayerState* self) {
    if (bakey_pressed(self, BUTTON_B) != 0) {
        _bababykaz_entrypoint_7(self, 1);
    }
    return _bababykaz_entrypoint_3(self);
}

void func_80800134_bsbabykaz(PlayerState* self) {
    f32 zone_position;

    zone_position = bastick_getZonePosition(self);
    switch (bastick_getZone(self)) {
        case BS_STICK_ZONE_ID_0:
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            break;
        case BS_STICK_ZONE_ID_1:
            baphysics_set_target_horizontal_velocity(self, ml_mapNormal_f(zone_position, 80.0f, 400.0f));
            break;
        default:
            break;
    }
}

BanjoStateId func_808001A8_bsbabykaz(PlayerState* self, BanjoStateId next_state) {
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_1) {
        next_state = 0x135;
    }
    if (bakey_pressed(self, BUTTON_A) != 0) {
        next_state = 0x134;
    }
    if (func_808000F8_bsbabykaz(self) != 0) {
        next_state = 0x94;
    }
    return next_state;
}

void func_80800214_bsbabykaz(PlayerState* self) {
    f32 position[3];

    player_getCoords(self, position);
    func_801013A8(position, 0x39, 0);
    bs_setState(self, 0x5A);
    _bababykaz_entrypoint_9(self);
    func_800F82C0(self->unk184);
    func_800F9AFC();
}

void bsbabykaz_entrypoint_1(PlayerState* self) {
    switch (func_8009E6EC(self)) {
        case 0x1F:
        case 0x20:
        case 0x21:
        case 0x23:
        case 0x24:
        case 0x2D:
        case 0x2E:
        case 0x45:
        case 0x4E:
        case 0x51:
        case 0x52:
        case 0x59:
        case 0x5A:
        case 0x5B:
        case 0x5C:
        case 0x91:
            bs_setState(self, 0x94);
            func_8009E830(self, 2);
            break;
        case 0x66:
            func_8009E830(self, 1);
            break;
        case 0x87:
            bs_setState(self, 0x94);
            func_8009E830(self, 2);
            _batimer_set(self, 0, 0.0f);
            break;
        case 0x86:
            func_80800214_bsbabykaz(self);
            func_8009E830(self, 2);
            break;
        case 0x8E:
            self->unk160.word = 0;
            bs_setState(self, 0x94);
            func_8009E830(self, 2);
            _batimer_set(self, 0, 0.0f);
            break;
        default:
            func_80099B94(self);
            break;
    }
}

void func_808003D0_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_3(self);
}

void func_808003F0_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 1, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
}

void func_80800438_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsbabykaz_entrypoint_5(self);
    if (baanim_isStopped(self) != 0) {
        next_state = 0x136;
    }
    if (func_8008DD04(self) != 0) {
        next_state = 0x133;
    }
    bs_setState(self, func_808001A8_bsbabykaz(self, next_state));
}

void (*bsbabykaz_entrypoint_2(s32 arg0))(PlayerState *) {
    return D_80801730_bsbabykaz[arg0];
}

void bsbabykaz_entrypoint_3(PlayerState* self) {
    if (func_8009E69C(self, 0x20) == 0) {
        bastick_popZone(self);
        func_800A4D6C(self, 1.0f, 1.0f);
        func_80095A40(self);
        func_8009590C(self, 0.0f);
        func_800A1040(self);
        func_8009E474(self);
        func_800947EC(self, 1, 0);
        func_80092864(self, 1.0f);
        func_80095A74(self, 0);
    }
}

void bsbabykaz_entrypoint_4(PlayerState* self) {
    if (func_8009E6C4(self, 0x20) == 0) {
        _bababykaz_entrypoint_7(self, 0);
        func_800A106C(self, 20.0f, 40.0f);
        bastick_pushZone(self);
        bastick_setZoneMax(self, 0, 0.12f);
        bastick_setZoneMax(self, 1, 1.0f);
        func_800A4D6C(self, 0.32998657f, 0.32998657f);
        func_800959C8(self, 35.0f, 12.0f);
        func_8009590C(self, 35.0f);
        func_8009E4AC(self);
        func_8009E55C(self, 0, 20.0f);
        func_8009E53C(self, 0, 0.0f);
        func_8009E55C(self, 1, 0.0f);
        _bababykaz_entrypoint_10(self, -1);
        _bababykaz_entrypoint_6(self);
        func_800947EC(self, 1, 1);
        func_80800050_bsbabykaz(self);
        self->unk160.word = 1;
        func_80092864(self, 0.2999878f);
        func_80095A74(self, 1);
    }
}

void bsbabykaz_entrypoint_5(PlayerState* self) {
    s32 held_actor;

    if (func_8008DD70(self) == 0) {
        held_actor = _bababykaz_entrypoint_5(self);
        if ((held_actor != -1) && (func_800F7180(held_actor) == 0)) {
            _bababykaz_entrypoint_7(self, 1);
        }
        if ((player_isStable(self) != 0) && (func_80096694(self) == 0x14)) {
            _bababykaz_entrypoint_7(self, 1);
        }
    }
    func_8080005C_bsbabykaz(self);
    _bababykaz_entrypoint_11(self);
}

void func_8080072C_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_3(self);
    _bsdrone_entrypoint_2(self);
}
void func_80800754_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    _bsdrone_entrypoint_0(self);
}
void func_8080077C_bsbabykaz(PlayerState* self) {
    _bsdrone_entrypoint_1(self);
    bsbabykaz_entrypoint_5(self);
    if ((_bababykaz_entrypoint_3(self) != 0) && (_badrone_entrypoint_3(self) != 1)) {
        bs_setState(self, 0x94);
    }
}

void (*bsbabykaz_entrypoint_6(s32 arg0))(PlayerState *) {
    return D_80801740_bsbabykaz[arg0];
}

void func_808007EC_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_3(self);
}

void func_8080080C_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    baanim_playForDuration_loopSmooth(self, ASSET_A9_ANIM_BSKAZJUMP_UNKNOWN, 0.38f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_6_AIRBORN);
    self->unk15C.word = 0;
}

void func_80800864_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    AnimCtrl* anim_ctrl;
    f32 velocity[3];

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    bsbabykaz_entrypoint_5(self);
    if (baflag_isTrue(self, BA_FLAG_F) != 0) {
        func_8009B7C0(self);
    } else {
        func_80800134_bsbabykaz(self);
    }
    func_8009BB24(self, velocity);
    if ((self->unk15C.word == 0) && (func_8008DF8C(self, 0x5A) != 0)) {
        anctrl_reset(anim_ctrl);
        anctrl_setIndex(anim_ctrl, ASSET_A9_ANIM_BSKAZJUMP_UNKNOWN);
        anctrl_setStart(anim_ctrl, 0.6667f);
        anctrl_setDuration(anim_ctrl, 2.0f);
        anctrl_setPlaybackType(anim_ctrl, 1);
        anctrl_start(anim_ctrl);
        self->unk15C.word = 1;
    }
    if (player_isStable(self) != 0) {
        func_8009FE58(self);
        if (anctrl_getPlaybackType(anim_ctrl) == 1) {
            next_state = 0x132;
        } else {
            next_state = 0x136;
        }
    }
    if (func_808000F8_bsbabykaz(self) != 0) {
        next_state = 0x94;
    }
    bs_setState(self, next_state);
}

void (*bsbabykaz_entrypoint_7(s32 arg0))(PlayerState *) {
    return D_80801750_bsbabykaz[arg0];
}

void func_808009C4_bsbabykaz(PlayerState* self) {
    baphysics_reset_gravity(self);
    bsbabykaz_entrypoint_3(self);
}
void func_808009EC_bsbabykaz(PlayerState* self) {
    AnimCtrl* anim_ctrl;
    f32 yaw;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    bsbabykaz_entrypoint_4(self);
    anctrl_reset(anim_ctrl);
    anctrl_setIndex(anim_ctrl, ASSET_A9_ANIM_BSKAZJUMP_UNKNOWN);
    anctrl_setDuration(anim_ctrl, 1.9f);
    func_8008B1C8(anim_ctrl, 0.134f);
    anctrl_setStart(anim_ctrl, 0.3f);
    anctrl_setSubrange(anim_ctrl, 0.0f, 0.5042f);
    anctrl_setPlaybackType(anim_ctrl, 1);
    anctrl_start(anim_ctrl);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_6_AIRBORN);
    if (bastick_distance(self) != 0.0f) {
        yaw_setIdeal(self, bastick_getAngleRelativeToBanjo(self));
    }
    baphysics_set_target_yaw(self, yaw_getIdeal(self));
    func_80800134_bsbabykaz(self);
    yaw = yaw_getIdeal(self);
    baphysics_set_horizontal_velocity(self, yaw, baphysics_get_target_horizontal_velocity(self));
    baphysics_set_vertical_velocity(self, 475.0f);
    baphysics_set_gravity(self, -1200.0f);
    self->unk15C.word = 0;
    func_8009DE38(self, 0x432, 1.4f);
}

void func_80800B54_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    AnimCtrl* anim_ctrl;
    f32 velocity[3];

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    bsbabykaz_entrypoint_5(self);
    if (baflag_isTrue(self, BA_FLAG_F) != 0) {
        func_8009B7C0(self);
    } else {
        func_80800134_bsbabykaz(self);
    }
    func_8009BB24(self, velocity);
    if (((bakey_released(self, BUTTON_A) != 0) && (velocity[1] > 0.0f)) || (player_canFullJump(self) == 0)) {
        baphysics_reset_gravity(self);
    }
    switch (self->unk15C.word) {
        case 0:
            if (anctrl_isStopped(anim_ctrl) != 0) {
                baanim_setEndAndDuration(self, 0.6667f, 4.0f);
                self->unk15C.word = 1;
            }
            if (func_8008DF8C(self, 0x82) != 0) {
                baanim_setEndAndDuration(self, 1.0f, 1.4f);
                self->unk15C.word = 2;
            }
            break;
        case 1:
            if (baanim_isStopped(self) != 0) {
                next_state = 0x133;
            }
            if (func_8008DF8C(self, 0x5A) != 0) {
                baanim_setEndAndDuration(self, 1.0f, 2.0f);
                self->unk15C.word = 2;
            }
            break;
        default:
            break;
    }
    if (player_isStable(self) != 0) {
        func_8009FE58(self);
        next_state = 0x132;
    }
    if (func_808000F8_bsbabykaz(self) != 0) {
        next_state = 0x94;
    }
    bs_setState(self, next_state);
}

void (*bsbabykaz_entrypoint_8(s32 arg0))(PlayerState *) {
    return D_80801760_bsbabykaz[arg0];
}

void func_80800D18_bsbabykaz(PlayerState* self) {
    _bsrest_entrypoint_14(self);
    bsbabykaz_entrypoint_3(self);
}
void func_80800D40_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    _bsrest_entrypoint_16(self);
}
void func_80800D68_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_bsrest_entrypoint_20(self) != 0) {
        next_state = 0x136;
    }
    bsbabykaz_entrypoint_5(self);
    if (_bababykaz_entrypoint_3(self) != 0) {
        next_state = 0x94;
    }
    bs_setState(self, next_state);
}

void (*bsbabykaz_entrypoint_9(s32 arg0))(PlayerState *) {
    return D_80801770_bsbabykaz[arg0];
}

void func_80800DD4_bsbabykaz(PlayerState* self) {
    func_8009BF5C(self, 0.0f);
    baroll_setIdeal(self, 0.0f);
    bsbabykaz_entrypoint_3(self);
}

void func_80800E0C_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    baanim_playForDuration_loopSmooth(self, ASSET_A6_ANIM_BSKAZMOVE_UNKNOWN, 0.66f);
    func_8009FFD8(self, BAANIM_UPDATE_2_SCALE_HORZ, YAW_TYPE_1_DEFAULT, 1, BA_PHYSICS_2_NORMAL);
    baanim_setDurationRange(self, 0.3f, 1.5f);
    func_8008C9F0(self, 80.0f, 400.0f, 0.54f, 0.35f);
    func_8008CA30(self, 1.0f);
    func_8009BFE4(self, 1000.0f, 12.0f);
    baroll_setAngularVelocity(self, 1000.0f, 12.0f);
}

void func_80800EC8_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsbabykaz_entrypoint_5(self);
    func_8009D2F0(self, 0, 0.5f);
    if (baanim_isAt(self, 0.47f) != 0) {
        func_8009DBB0(self, 0x555, 1.25f, 1.35f, 10000);
    }
    if (baanim_isAt(self, 0.97f) != 0) {
        func_8009DBB0(self, 0x556, 1.25f, 1.35f, 10000);
    }
    func_80800134_bsbabykaz(self);
    if ((bastick_getZone(self) == BS_STICK_ZONE_ID_0) && (func_8009BCD4(self, 3.0f) != 0)) {
        next_state = 0x136;
    }
    if (func_8008E148(self) != 0) {
        next_state = _badrone_entrypoint_25(self);
    }
    if (func_8008DD04(self) != 0) {
        next_state = 0x133;
    }
    if (bakey_pressed(self, BUTTON_A) != 0) {
        next_state = 0x134;
    }
    if (func_808000F8_bsbabykaz(self) != 0) {
        next_state = 0x94;
    }
    bs_setState(self, next_state);
}

void (*bsbabykaz_entrypoint_10(s32 arg0))(PlayerState *) {
    return D_80801780_bsbabykaz[arg0];
}

void func_80801014_bsbabykaz(PlayerState* self) {
    func_80090A2C(self);
    func_800951B4(self);
    bsbabykaz_entrypoint_3(self);
}

void func_80801044_bsbabykaz(PlayerState* self) {
    bsbabykaz_entrypoint_4(self);
    baanim_playForDuration_loopSmooth(self, ASSET_A4_ANIM_BSKAZSHOESSUCKSPLINE, 6.5f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 1, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_800909CC(self);
}

void func_808010AC_bsbabykaz(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsbabykaz_entrypoint_5(self);
    if (func_8008E148(self) != 0) {
        next_state = _badrone_entrypoint_25(self);
    }
    if (func_8008DD04(self) != 0) {
        next_state = 0x133;
    }
    bs_setState(self, func_808001A8_bsbabykaz(self, next_state));
}

void (*bsbabykaz_entrypoint_11(s32 arg0))(PlayerState *) {
    return D_80801790_bsbabykaz[arg0];
}

void func_80801134_bsbabykaz(PlayerState* self, s32 arg1) {
    switch (arg1) {
        case 1:
        case 2:
            _batimer_set(self, 0, (func_800EA068(0x400) != 0) ? 0.3f : 2.0f);
            break;
        default:
            break;
    }
    self->unk15C.word = arg1;
}

void func_808011EC_bsbabykaz(PlayerState* self) {
    switch (func_8009E6EC(self)) {
        case 0x87:
            _batimer_set(self, 0, 0.0f);
            func_8009E830(self, 2);
            break;
        case 0x17:
            if (func_80099A58(self) == 1) {
                func_800F9BA4();
                func_80801134_bsbabykaz(self, 3);
                func_8009E830(self, 2);
            }
            break;
        case 0x94:
            if (self->unk15C.word == 2) {
                func_800F9B54(self);
                func_80801134_bsbabykaz(self, 3);
            }
            break;
        default:
            break;
    }
}

void func_808012C4_bsbabykaz(PlayerState* self) {
    func_80091E6C(self);
    bsbabykaz_entrypoint_3(self);
}
void func_808012EC_bsbabykaz(PlayerState* self) {
    s32 held_actor;

    bsbabykaz_entrypoint_4(self);
    held_actor = _bababykaz_entrypoint_5(self);
    _bababykaz_entrypoint_10(self, held_actor);
    bsbabykaz_entrypoint_0(self);
    _bababykaz_entrypoint_9(self);
    func_80091E48(self, 0x20);
    if (held_actor < 0) {
        func_80801134_bsbabykaz(self, 1);
        return;
    }
    func_800F80D8(held_actor);
    func_800F8EBC(held_actor);
    func_80801134_bsbabykaz(self, 2);
}

void func_80801384_bsbabykaz(PlayerState* self) {
    s32 timer_expired;
    f32 position[3];
    s32 event_result;

    if (self->unk15C.word == 3) {
        return;
    }
    _batimer_decrement(self, 0);
    timer_expired = _batimer_isZero(self, 0);
    if ((func_8009CC68(self) != 0) || (func_800DB9B0() != 0)) {
        return;
    }
    if (func_800F6D24(character_getActiveIndex()) != 0) {
        return;
    }
    switch (self->unk15C.word) {
        case 1:
            if (timer_expired == 0) {
                break;
            }
            player_getCoords_Dupe(self, position);
            event_result = 0;
            if (D_8012762C == 0x18) {
                event_result = event_sendToActorsOfType(0x418, 0x39, 0);
            }
            if (event_result != 1) {
                func_800F9ADC();
            }
            func_80801134_bsbabykaz(self, 3);
            break;
        case 2:
            if (timer_expired == 0) {
                break;
            }
            player_getCoords_Dupe(self, position);
            func_801013A8(position, 0x39, 0);
            func_800F9ADC();
            func_80801134_bsbabykaz(self, 3);
            break;
        default:
            break;
    }
}

void (*bsbabykaz_entrypoint_12(s32 arg0))(PlayerState *) {
    return D_808017A0_bsbabykaz[arg0];
}

void bsbabykaz_entrypoint_13(PlayerState* self) {
    _bababykaz_entrypoint_7(self, 1);
}

s32 bsbabykaz_entrypoint_14(f32* position) {
    f32 start[3];
    f32 hit_normal[3];
    f32 head[3];
    f32 saved_head[3];

    ml_vec3f_copy(start, position);
    ml_vec3f_assign_value(head, position[0], position[1] + 35.0f, position[2]);
    if (func_800C6A7C(head, start, hit_normal, 0x400005) != 0) {
        return 0;
    }
    ml_vec3f_copy(start, position);
    ml_vec3f_copy(saved_head, head);
    if (func_800C6A7C(start, head, hit_normal, 0x400005) != 0) {
        return 0;
    }
    ml_vec3f_copy(head, saved_head);
    if (func_800C6C94(head, 12.0f, hit_normal, 0x400005) != 0) {
        return 0;
    }
    return 1;
}
