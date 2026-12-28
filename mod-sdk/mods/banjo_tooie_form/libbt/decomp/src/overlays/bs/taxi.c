#include "../../../../port/generated/entrypoints.h"
#undef _bstaxi_entrypoint_0
#define bstaxi_entrypoint_0 bstaxi_entrypoint_0_shared
#undef _bstaxi_entrypoint_1
#define bstaxi_entrypoint_1 bstaxi_entrypoint_1_shared
#undef _bstaxi_entrypoint_2
#define bstaxi_entrypoint_2 bstaxi_entrypoint_2_shared
#undef _bstaxi_entrypoint_3
#define bstaxi_entrypoint_3 bstaxi_entrypoint_3_shared
#undef _bstaxi_entrypoint_4
#define bstaxi_entrypoint_4 bstaxi_entrypoint_4_shared
#undef _bstaxi_entrypoint_5
#define bstaxi_entrypoint_5 bstaxi_entrypoint_5_shared
#undef _bstaxi_entrypoint_6
#define bstaxi_entrypoint_6 bstaxi_entrypoint_6_shared
#undef _bstaxi_entrypoint_7
#define bstaxi_entrypoint_7 bstaxi_entrypoint_7_shared
#undef _bstaxi_entrypoint_8
#define bstaxi_entrypoint_8 bstaxi_entrypoint_8_shared
#undef _bstaxi_entrypoint_9
#define bstaxi_entrypoint_9 bstaxi_entrypoint_9_shared
#undef _bstaxi_entrypoint_10
#define bstaxi_entrypoint_10 bstaxi_entrypoint_10_shared
#undef _bstaxi_entrypoint_11
#define bstaxi_entrypoint_11 bstaxi_entrypoint_11_shared
#undef _bstaxi_entrypoint_12
#define bstaxi_entrypoint_12 bstaxi_entrypoint_12_shared
#undef _bstaxi_entrypoint_13
#define bstaxi_entrypoint_13 bstaxi_entrypoint_13_shared
#undef _bstaxi_entrypoint_14
#define bstaxi_entrypoint_14 bstaxi_entrypoint_14_shared
#undef _bstaxi_entrypoint_15
#define bstaxi_entrypoint_15 bstaxi_entrypoint_15_shared
#undef _bstaxi_entrypoint_16
#define bstaxi_entrypoint_16 bstaxi_entrypoint_16_shared
#undef _bstaxi_entrypoint_17
#define bstaxi_entrypoint_17 bstaxi_entrypoint_17_shared
#undef _bstaxi_entrypoint_18
#define bstaxi_entrypoint_18 bstaxi_entrypoint_18_shared
#undef _bstaxi_entrypoint_19
#define bstaxi_entrypoint_19 bstaxi_entrypoint_19_shared
#undef _bstaxi_entrypoint_20
#define bstaxi_entrypoint_20 bstaxi_entrypoint_20_shared
#undef _bstaxi_entrypoint_21
#define bstaxi_entrypoint_21 bstaxi_entrypoint_21_shared
#undef _bstaxi_entrypoint_22
#define bstaxi_entrypoint_22 bstaxi_entrypoint_22_shared
#undef _bstaxi_entrypoint_23
#define bstaxi_entrypoint_23 bstaxi_entrypoint_23_shared
#undef _bstaxi_entrypoint_24
#define bstaxi_entrypoint_24 bstaxi_entrypoint_24_shared
#undef _bstaxi_entrypoint_25
#define bstaxi_entrypoint_25 bstaxi_entrypoint_25_shared
#undef _bstaxi_entrypoint_26
#define bstaxi_entrypoint_26 bstaxi_entrypoint_26_shared
#undef _bstaxi_entrypoint_27
#define bstaxi_entrypoint_27 bstaxi_entrypoint_27_shared
#undef _bstaxi_entrypoint_28
#define bstaxi_entrypoint_28 bstaxi_entrypoint_28_shared
#undef _bstaxi_entrypoint_29
#define bstaxi_entrypoint_29 bstaxi_entrypoint_29_shared
#undef _bstaxi_entrypoint_30
#define bstaxi_entrypoint_30 bstaxi_entrypoint_30_shared
#undef _bstaxi_entrypoint_31
#define bstaxi_entrypoint_31 bstaxi_entrypoint_31_shared
#undef _bstaxi_entrypoint_32
#define bstaxi_entrypoint_32 bstaxi_entrypoint_32_shared
#undef _bstaxi_entrypoint_33
#define bstaxi_entrypoint_33 bstaxi_entrypoint_33_shared
#undef _bstaxi_entrypoint_34
#define bstaxi_entrypoint_34 bstaxi_entrypoint_34_shared
#undef _bstaxi_entrypoint_35
#define bstaxi_entrypoint_35 bstaxi_entrypoint_35_shared

#include "../../../include/bs/taxi.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/backpack.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/input.h"
#include "../../../include/ba/key.h"
#include "../../../include/ba/move/hover.h"
#include "../../../include/ba/packctrl.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/roll.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/timer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/bs/state.h"
#include "../../../include/buttons.h"
#include "../../../include/core1/1E29B60.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E6A190.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E76880.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E79FD0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1E8F430.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1EA0210.h"
#include "../../../include/core2/1EABAC0.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECD170.h"
#include "../../../include/core2/1ED4E30.h"
#include "../../../include/core2/1ED8C80.h"
#include "../../../include/core2/anctrl.h"
#include "../../../include/physicstypes.h"
#include "../../../include/player.h"

extern s32 D_808020D0_bstaxi[];
extern s32 D_808020F0_bstaxi[];
extern s32 D_80802110_bstaxi[];
extern void (*D_80802130_bstaxi[])(PlayerState *);
extern s32 D_80802140_bstaxi[];
extern void (*D_80802188_bstaxi[])(PlayerState *);
extern void (*D_80802198_bstaxi[])(PlayerState *);
extern void (*D_808021A8_bstaxi[])(PlayerState *);
extern void (*D_808021B8_bstaxi[])(PlayerState *);
extern void (*D_808021C8_bstaxi[])(PlayerState *);
extern void (*D_808021D8_bstaxi[])(PlayerState *);
extern void (*D_808021E8_bstaxi[])(PlayerState *);
extern void (*D_808021F8_bstaxi[])(PlayerState *);

void func_800CB598(s32 packType, f32 position[3], f32 yaw);
void func_800CB5D4(s32 packType, f32 position[3], f32 yaw);
void func_800CB698(s32 packType, s32 arg1);
void func_8009DC98(PlayerState *self, s32 sfxId, f32 minPitch, f32 maxPitch);
void _subaddietaxi_entrypoint_7(Unk80132ED0 *passenger);
void _subaddietaxi_entrypoint_8(Unk80132ED0 *passenger, f32 position[3], f32 arg2, f32 arg3, s32 packType);

void func_80800000_bstaxi(PlayerState *self) {
    f32 zone_position = bastick_getZonePosition(self);

    if (bastick_getZone(self) == BS_STICK_ZONE_ID_0) {
        baphysics_set_target_horizontal_velocity(self, 0.0f);
        return;
    }
    baphysics_set_target_horizontal_velocity(self, ml_mapNormal_f(zone_position, 30.0f, 200.0f));
}

BanjoStateId func_80800064_bstaxi(PlayerState *self, BanjoStateId next_state) {
    if (bakey_released(self, BUTTON_Z)) {
        next_state = 0x127;
    }
    if (bakey_pressed(self, BUTTON_B)) {
        next_state = 0x124;
    }
    if (bakey_pressed(self, BUTTON_A)) {
        next_state = 0x126;
    }
    return next_state;
}

void bstaxi_entrypoint_0(PlayerState *self) {
    if (func_8009E74C(self, 0xE)) {
        return;
    }
    func_800A0CD0(self, 1);
    _babackpack_set_state(self, 1);
    func_8009BF5C(self, 0.0f);
    baroll_setIdeal(self, 0.0f);
    bastick_popZone(self);
    func_8009E474(self);
}

void bstaxi_entrypoint_1(PlayerState *self) {
    if (func_8009E77C(self, 0xE)) {
        return;
    }
    bastick_pushZone(self);
    bastick_setZoneMax(self, 0, 0.12f);
    bastick_setZoneMax(self, 1, 1.0f);
    func_8009E4AC(self);
}

void bstaxi_entrypoint_2(PlayerState *self) {
    self->unk160.word = 0;
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_3(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_onceSmooth(self, 0x129, 5.0f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 0);
}

void bstaxi_entrypoint_4(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 pack_position[3];
    s32 pack_type;

    bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 1);
    func_8009D3A8(self, 0);
    if (baanim_isAt(self, 0.0161f)) {
        _babackpack_set_state(self, 3);
        func_800A0CD0(self, 0);
    }
    if (baanim_isAt(self, 0.33f)) {
        func_8009D454(self, 0, D_808020D0_bstaxi);
    }
    if (baanim_isAt(self, 0.435f)) {
        func_8009D454(self, 0, D_808020F0_bstaxi);
    }
    if (baanim_isAt(self, 0.545f)) {
        func_8009D454(self, 0, D_80802110_bstaxi);
    }
    if (baanim_isAt(self, 0.5662f)) {
        _babackpack_entrypoint_6(self, pack_position, 0);
        pack_type = _bapackctrl_entrypoint_1(self);
        _bapackctrl_entrypoint_4(self, 0);
        func_8009DB04(self, 0x5C2, 1.8f, 0x7FFF);
        func_800CB598(pack_type, pack_position, yaw_get(self));
    }
    if (baanim_isAt(self, 0.8153f)) {
        _babackpack_set_state(self, 1);
        func_800A0CD0(self, 1);
    }
    if (baanim_isStopped(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    if (baanim_getTimer(self) > 0.8153f && bastick_getZone(self) > 0) {
        next_state = BS_STATE_2_SLOW_WALK;
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_5(s32 arg0))(PlayerState *) {
    return D_80802130_bstaxi[arg0];
}

void func_80800420_bstaxi(PlayerState *self) {
    f32 position[3];
    s32 pack_type;

    player_getCoords(self, position);
    position[1] += 50.0f;
    pack_type = _bapackctrl_entrypoint_1(self);
    _bapackctrl_entrypoint_4(self, 0);
    func_8009DB04(self, 0x5C2, 1.8f, 0x7FFF);
    func_800CB598(pack_type, position, yaw_get(self));
}

void func_808004A8_bstaxi(PlayerState *self) {
    switch (func_8009E6EC(self)) {
        case 0x15:
        case 0x1C:
        case 0x1D:
        case 0x1E:
        case 0x1F:
        case 0x20:
        case 0x21:
        case 0x24:
        case 0x25:
        case 0x2D:
        case 0x2E:
        case 0x43:
        case 0x45:
        case 0x4E:
        case 0x51:
        case 0x52:
        case 0x59:
        case 0x5A:
        case 0x5B:
        case 0x5C:
            func_80800420_bstaxi(self);
            func_80099B94(self);
            break;

        default:
            func_80099B94(self);
            break;
    }
}

void func_80800524_bstaxi(PlayerState *self) {
    f32 velocity[3];
    f32 stick_distance = bastick_distance(self);

    if (stick_distance == 0.0f) {
        _bamovehover_entrypoint_4(self, NULL);
        return;
    }
    ml_vec3f_getVecFromYaw(velocity, bastick_getAngleRelativeToBanjo(self), ml_map_f(stick_distance, 0.0f, 1.0f, 0.0f, 400.0f));
    _bamovehover_entrypoint_4(self, velocity);
}

void func_808005B8_bstaxi(PlayerState *self) {
    baroll_setIdeal(self, 0.0f);
    func_8009BF5C(self, 0.0f);
    bstaxi_entrypoint_0(self);
}

void func_808005F0_bstaxi(PlayerState *self) {
    f32 hover_position[3];
    f32 min_height;
    AnimCtrl *anctrl;

    bstaxi_entrypoint_1(self);
    _batimer_set(self, 0, self->unk16C);
    anctrl = baanim_getAnimCtrlPtr(self);
    anctrl_reset(anctrl);
    anctrl_setIndex(anctrl, 0x24A);
    anctrl_setDuration(anctrl, 3.0f);
    func_8008B1C8(anctrl, 0.6f);
    anctrl_setPlaybackType(anctrl, 2);
    anctrl_start(anctrl);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_3_BOUNDED, 1, 0x13);
    yaw_setVelocityBounded(self, 300.0f, 3.5f);
    player_getCoords(self, hover_position);
    min_height = player_getGroundHeight(self) + 200.0f;
    if (min_height < hover_position[1]) {
        min_height = hover_position[1] + 200.0f;
    }
    hover_position[1] = min_height;
    _bamovehover_entrypoint_3(self, hover_position);
}

void func_808006F4_bstaxi(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    s32 should_drop_passenger = FALSE;
    unkStruct800BA198 *particle_emitter;
    f32 position[3];

    _batimer_decrement(self, 0);
    func_800D2498(0x100, (s32)_batimer_get(self, 0), 0);
    func_80800524_bstaxi(self);
    if (func_8001210C(1)) {
        particle_emitter = func_800B5BE4(0x1C);
        player_getCoords_Dupe(self, position);
        func_800BABB8(particle_emitter, position, position, 1.0f, D_80802140_bstaxi);
        func_800BA22C((void *)(uintptr_t)particle_emitter, 1);
    }
    if (_batimer_isZero(self, 0)) {
        should_drop_passenger = TRUE;
        next_state = BS_STATE_2F_FALL;
    } else if (bakey_pressed(self, BUTTON_B)) {
        should_drop_passenger = TRUE;
        next_state = BS_STATE_2F_FALL;
    }
    if (should_drop_passenger) {
        func_80800420_bstaxi(self);
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_6(s32 arg0))(PlayerState *) {
    return D_80802188_bstaxi[arg0];
}

void bstaxi_entrypoint_7(PlayerState *self) {
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_8(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_onceSmooth(self, 0xF3, 1.1f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 0);
}

void bstaxi_entrypoint_9(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 timer;

    bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 1);
    if (baanim_isAt(self, 0.3f)) {
        func_8009DEC0(self, 0x588, 0.95f, 1.05f, 0x4E20, 0x55F0);
    }
    func_8009D3A8(self, 0);
    if (baanim_isAt(self, 0.084f)) {
        _babackpack_set_state(self, 3);
        func_800A0CD0(self, 0);
    }
    if (baanim_isStopped(self)) {
        next_state = 0x125;
    }
    timer = baanim_getTimer(self);
    if (timer > 0.6723f) {
        if (bastick_getZone(self) > 0) {
            next_state = 0x123;
        }
        if (bakey_released(self, BUTTON_Z)) {
            next_state = 0x127;
        }
    }
    if (timer > 0.2f && bakey_pressed(self, BUTTON_B)) {
        next_state = 0x124;
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_10(s32 arg0))(PlayerState *) {
    return D_80802198_bstaxi[arg0];
}

void func_80800A18_bstaxi(PlayerState *self, s32 substate) {
    switch (substate) {
        case 0:
            if (self->unk15C.bytes[0] == 3) {
                _bapackctrl_entrypoint_5(self, 2);
            }
            break;

        case 1:
            self->unk15C.bytes[1] = 0;
            baanim_playForDuration_onceSmooth(self, 0x121, 1.1f);
            bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 0);
            break;

        case 2:
            baanim_playForDuration_loopSmooth(self, 0x12B, 4.5f);
            break;

        case 3:
            baanim_playForDuration_onceSmooth(self, 0x12D, 2.8f);
            break;

        case 4:
            baanim_playForDuration_onceSmooth(self, 0x12C, 1.4f);
            break;

        default:
            break;
    }
    self->unk15C.bytes[0] = substate;
}

void bstaxi_entrypoint_11(PlayerState *self) {
    func_80800A18_bstaxi(self, 0);
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_12(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_80800A18_bstaxi(self, 1);
}

void bstaxi_entrypoint_13(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 timer = baanim_getTimer(self);
    f32 probe[3];
    f32 hit_normal[3];
    f32 pack_position[3];
    s32 pack_type;

    func_8009D3A8(self, 0);
    switch (self->unk15C.bytes[0]) {
        case 1:
            bainput_enable(self, BA_INPUT_0_ROTATE_CAMERA_LEFT, 1);
            if (baanim_isAt(self, 0.084f)) {
                _babackpack_set_state(self, 3);
                func_800A0CD0(self, 0);
            }
            if (bakey_pressed(self, BUTTON_B)) {
                self->unk15C.bytes[1] = 1;
            }
            if ((timer > 0.3883f && self->unk15C.bytes[1] != 0) || baanim_isStopped(self)) {
                func_80800A18_bstaxi(self, 2);
            }
            break;

        case 2:
            if (bakey_pressed(self, BUTTON_B) || self->unk15C.bytes[1] != 0) {
                self->unk15C.bytes[1] = 0;
                player_getCoords(self, probe);
                ml_translateAngleDist(probe, yaw_get(self), 45.0f);
                probe[1] += 80.0f;
                if (func_800C6C94(probe, 40.0f, hit_normal, 0x420020)) {
                    func_800FC6B0(0xF);
                } else {
                    func_80800A18_bstaxi(self, 3);
                }
            }
            if (bakey_released(self, BUTTON_Z)) {
                func_80800A18_bstaxi(self, 4);
            }
            break;

        case 3:
            if (baanim_isAt(self, 0.16f)) {
                _babackpack_entrypoint_6(self, pack_position, 0);
                pack_type = _bapackctrl_entrypoint_1(self);
                _bapackctrl_entrypoint_4(self, 0);
                func_8009DEC0(self, 0x53C, 0.95f, 1.05f, 0x6978, 0x6D60);
                func_800CB5D4(pack_type, pack_position, yaw_get(self));
            }
            if (baanim_isAt(self, 0.6511f)) {
                _babackpack_set_state(self, 1);
                func_800A0CD0(self, 1);
            }
            if (timer > 0.6511f) {
                next_state = BS_STATE_20_LANDING;
            }
            break;

        case 4:
            if (baanim_isAt(self, 0.48f)) {
                func_8009DEC0(self, 0x584, 0.95f, 1.05f, 0x55F0, 0x55F0);
            }
            if (baanim_isAt(self, 0.5053f)) {
                _babackpack_set_state(self, 1);
                func_800A0CD0(self, 1);
            }
            if (timer > 0.5053f) {
                next_state = BS_STATE_20_LANDING;
            }
            break;

        default:
            break;
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_14(s32 arg0))(PlayerState *) {
    return D_808021A8_bstaxi[arg0];
}

void bstaxi_entrypoint_15(PlayerState *self) {
    AnimCtrl *anctrl;

    bstaxi_entrypoint_1(self);
    anctrl = baanim_getAnimCtrlPtr(self);
    anctrl_reset(anctrl);
    anctrl_setSmoothTransition(anctrl, 0);
    anctrl_setIndex(anctrl, 0x125);
    anctrl_setStart(anctrl, 0.1522f);
    anctrl_setSubrange(anctrl, 0.0f, 0.3824f);
    anctrl_setDuration(anctrl, 1.0f);
    anctrl_setPlaybackType(anctrl, 1);
    anctrl_start(anctrl);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_6_AIRBORN);
    if (bastick_distance(self) != 0.0f) {
        yaw_setIdeal(self, bastick_getAngleRelativeToBanjo(self));
    }
    baphysics_set_target_yaw(self, yaw_getIdeal(self));
    func_80800000_bstaxi(self);
    baphysics_set_horizontal_velocity(self, yaw_getIdeal(self), baphysics_get_target_horizontal_velocity(self));
    baphysics_set_vertical_velocity(self, 500.0f);
    baphysics_set_gravity(self, -1900.0f);
    func_8009D7A4(self, 0.91f, 1.09f);
    self->unk15C.bytes[0] = 0;
}

void bstaxi_entrypoint_16(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    AnimCtrl *anctrl = baanim_getAnimCtrlPtr(self);
    f32 velocity[3];

    func_80800000_bstaxi(self);
    func_8009BB24(self, velocity);
    if (bakey_released(self, BUTTON_A) && velocity[1] > 0.0f) {
        baphysics_reset_gravity(self);
    }
    switch (self->unk15C.bytes[0]) {
        case 0:
            if (func_8008DF8C(self, 0x82)) {
                baanim_setEndAndDuration(self, 1.0f, 0.7f);
                self->unk15C.bytes[0] = 2;
            } else if (anctrl_isStopped(anctrl)) {
                baanim_setEndAndDuration(self, 0.472f, 3.0f);
                self->unk15C.bytes[0] = 1;
            }
            break;

        case 1:
            if (func_8008DF8C(self, 0x82)) {
                baanim_setEndAndDuration(self, 1.0f, 1.0f);
                self->unk15C.bytes[0] = 2;
            }
            break;

        case 2:
            func_8009D3A8(self, 0);
            if (player_isStable(self)) {
                func_8009FE58(self);
                baanim_setEndAndDuration(self, 1.0f, 1.0f);
                self->unk15C.bytes[0] = 3;
            }
            break;

        case 3:
            baphysics_set_target_horizontal_velocity(self, baphysics_get_horizontal_velocity(self) * 0.25f);
            func_8009D2D8(self, 3);
            func_8009D3A8(self, 0);
            if (baphysics_get_horizontal_velocity(self) > 0.0f) {
                next_state = 0x123;
            } else if (anctrl_isStopped(anctrl)) {
                next_state = 0x125;
            }
            if (bakey_pressed(self, BUTTON_B)) {
                next_state = 0x124;
            }
            break;

        default:
            break;
    }
    if (baphysics_get_vertical_velocity(self) < 0.0f && player_inWater(self)) {
        next_state = BS_STATE_4C_LANDING_IN_WATER;
    }
    if (player_isStable(self) && bakey_pressed(self, BUTTON_A)) {
        next_state = 0x126;
    }
    if (func_8008E148(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    if (func_8008E260(self)) {
        next_state = BS_STATE_3D_FALL_TUMBLING;
    }
    bs_setState(self, next_state);
}

void bstaxi_entrypoint_17(PlayerState *self) {
    baphysics_reset_gravity(self);
    func_8009BF5C(self, 0.0f);
    baroll_setIdeal(self, 0.0f);
    bstaxi_entrypoint_0(self);
}

void (*bstaxi_entrypoint_18(s32 arg0))(PlayerState *) {
    return D_808021B8_bstaxi[arg0];
}

void bstaxi_entrypoint_19(PlayerState *self) {
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_20(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_loopSmooth(self, 0xF4, 1.0f);
    func_8009FFD8(self, BAANIM_UPDATE_2_SCALE_HORZ, YAW_TYPE_1_DEFAULT, 1, BA_PHYSICS_2_NORMAL);
    baanim_setDurationRange(self, 0.3f, 1.5f);
    func_8008C9F0(self, 30.0f, 200.0f, 1.1f, 0.53f);
    func_8008CA30(self, 1.0f);
}

void bstaxi_entrypoint_21(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    func_8009D3A8(self, 0);
    func_800A2CE8(self, 0.1f, 4);
    func_800A2CE8(self, 0.6f, 3);
    func_80800000_bstaxi(self);
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_0) {
        next_state = 0x125;
    }
    next_state = func_80800064_bstaxi(self, next_state);
    if (func_8008E148(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    if (func_8008E260(self)) {
        next_state = BS_STATE_3D_FALL_TUMBLING;
    }
    if (player_inWater(self)) {
        next_state = BS_STATE_4C_LANDING_IN_WATER;
    }
    bs_setState(self, func_800A02DC(self, next_state));
}

void (*bstaxi_entrypoint_22(s32 arg0))(PlayerState *) {
    return D_808021C8_bstaxi[arg0];
}

void bstaxi_entrypoint_23(PlayerState *self) {
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_24(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_onceSmooth(self, 0x128, 1.4f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
}

void bstaxi_entrypoint_25(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    func_8009D3A8(self, 0);
    if (baanim_isAt(self, 0.5053f)) {
        _babackpack_set_state(self, 1);
        func_800A0CD0(self, 1);
    }
    if (baanim_isAt(self, 0.48f)) {
        func_8009DEC0(self, 0x584, 0.95f, 1.05f, 0x55F0, 0x55F0);
    }
    if (baanim_getTimer(self) > 0.5053f) {
        next_state = BS_STATE_20_LANDING;
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_26(s32 arg0))(PlayerState *) {
    return D_808021D8_bstaxi[arg0];
}

void func_80801600_bstaxi(PlayerState *self, s32 substate) {
    f32 position[3];

    switch (substate) {
        case 0:
            if (func_8008E0C8(self)) {
                _bapackctrl_entrypoint_5(self, 1);
            }
            baflag_clear(self, 0x33);
            func_8009E55C(self, 2, 0.0f);
            if (self->unk160.object != NULL) {
                func_800FFA88(self->unk160.object);
                self->unk160.object = NULL;
            }
            break;

        case 1:
            self->unk160.object = NULL;
            self->unk16C = 0.0f;
            func_8009E55C(self, 2, 50.0f);
            func_8009E4E0(self, 2, (void (*)(PlayerState *, s32, s32))_babackpack_entrypoint_6);
            break;

        case 2:
            _bapackctrl_entrypoint_4(self, self->unk164.bytes[0]);
            baflag_clear(self, 0x33);
            _batimer_set(self, 0, 0.5f);
            player_getCoords(self, position);
            _subaddietaxi_entrypoint_7(self->unk160.object);
            break;

        case 3:
            func_8009DBB0(self, 0x5AD, 0.9f, 1.1f, 0x3E80);
            break;

        case 4:
            func_800CB698(self->unk164.bytes[0], 2);
            func_800FFA88(self->unk160.object);
            self->unk160.object = NULL;
            break;

        case 5:
            baanim_playForDuration_onceSmooth(self, 0x126, 2.5f);
            break;

        default:
            break;
    }
    self->unk15C.bytes[0] = substate;
}

void bstaxi_entrypoint_27(PlayerState *self) {
    func_80801600_bstaxi(self, 0);
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_28(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_onceSmooth(self, 0xF5, 0.7f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    self->unk15C.bytes[0] = 0;
    func_80801600_bstaxi(self, 1);
}

void bstaxi_entrypoint_29(PlayerState *self) {
    switch (func_8009E6EC(self)) {
        case 0x1F:
        case 0x20:
        case 0x21:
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
            if (self->unk16C > 0.0f) {
                func_808004A8_bstaxi(self);
            } else if (self->unk160.object == NULL) {
                func_80099B94(self);
            }
            break;

        case 0x15:
        case 0x1C:
        case 0x1D:
        case 0x1E:
        case 0x25:
        case 0x43:
            if (self->unk16C > 0.0f) {
                func_808004A8_bstaxi(self);
            }
            break;

        case 0x48:
            if (self->unk160.object != NULL) {
                func_8009E830(self, 1);
                break;
            }
            self->unk160.object = func_80099A4C(self);
            self->unk164.bytes[0] = func_80099A58(self);
            func_80801600_bstaxi(self, 2);
            func_8009E830(self, 2);
            break;

        case 0x6E:
            self->unk16C = func_80099A34(self);
            func_8009E830(self, 2);
            break;

        default:
            func_80099B94(self);
            break;
    }
}

void bstaxi_entrypoint_30(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 pack_position[3];
    f32 lift_progress;
    f32 drop_progress;

    func_8009D3A8(self, 0);
    switch (self->unk15C.bytes[0]) {
        case 1:
            func_80800000_bstaxi(self);
            if (baflag_isTrue(self, 0x33)) {
                baflag_clear(self, 0x33);
            }
            if (baanim_isAt(self, 0.2f)) {
                baflag_set(self, 0x33);
            }
            if (baanim_isAt(self, 0.35f)) {
                func_80801600_bstaxi(self, 3);
            }
            break;

        case 2:
            if (baanim_isAt(self, 0.44f)) {
                func_8009DC98(self, 0x5AC, 0.95f, 1.05f);
            }
            if (baanim_isAt(self, 0.64f)) {
                baphysics_set_target_horizontal_velocity(self, 0.0f);
            }
            _babackpack_entrypoint_6(self, pack_position, 0);
            drop_progress = ml_map_f(_batimer_get(self, 0), 0.0f, 0.5f, 0.0f, 1.0f);
            lift_progress = ml_map_f(_batimer_get(self, 0), 0.19999999f, 0.5f, 0.0f, 1.0f);
            _subaddietaxi_entrypoint_8(self->unk160.object, pack_position, lift_progress, drop_progress, _bapackctrl_entrypoint_1(self));
            if (_batimer_decrement(self, 0)) {
                func_80801600_bstaxi(self, 4);
            }
            break;

        case 3:
            if (baanim_isAt(self, 0.64f)) {
                baphysics_set_target_horizontal_velocity(self, 0.0f);
            }
            if (baanim_isStopped(self)) {
                next_state = 0x125;
            }
            break;

        case 4:
            if (baanim_isStopped(self)) {
                func_80801600_bstaxi(self, 5);
            }
            break;

        case 5:
            if (baanim_isAt(self, 0.1f)) {
                func_8009DF18(self, 0x5AF, 1.0f, 0x6D60);
            }
            if (baanim_isAt(self, 0.3f)) {
                func_8009DF18(self, 0x5AF, 0.9f, 0x6D60);
            }
            if (baanim_isAt(self, 0.5f)) {
                func_8009DFD4(self, 0x5AE, 0.95f, 1.05f, 0x4E20, 0x55F0);
            }
            if (baanim_isAt(self, 0.707f)) {
                _babackpack_set_state(self, 1);
                func_800A0CD0(self, 1);
                _bapackctrl_entrypoint_5(self, 5);
                func_8009E55C(self, 2, 0.0f);
            }
            if (baanim_isStopped(self)) {
                next_state = (self->unk16C != 0.0f) ? 0x6F : BS_STATE_1_IDLE;
            }
            break;

        default:
            break;
    }
    bs_setState(self, next_state);
}

void (*bstaxi_entrypoint_31(s32 arg0))(PlayerState *) {
    return D_808021E8_bstaxi[arg0];
}

void bstaxi_entrypoint_32(PlayerState *self) {
    func_80090A2C(self);
    bstaxi_entrypoint_0(self);
}

void bstaxi_entrypoint_33(PlayerState *self) {
    bstaxi_entrypoint_1(self);
    baanim_playForDuration_loopSmooth(self, 0x124, 6.0f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 1, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_800909CC(self);
}

void bstaxi_entrypoint_34(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    func_8009D3A8(self, 0);
    if (bastick_getZone(self) > 0) {
        next_state = 0x123;
    }
    next_state = func_80800064_bstaxi(self, next_state);
    if (func_8008E148(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    if (func_8008E260(self)) {
        next_state = BS_STATE_3D_FALL_TUMBLING;
    }
    if (player_inWater(self)) {
        next_state = BS_STATE_4C_LANDING_IN_WATER;
    }
    bs_setState(self, func_800A02DC(self, next_state));
}

void (*bstaxi_entrypoint_35(s32 arg0))(PlayerState *) {
    return D_808021F8_bstaxi[arg0];
}
