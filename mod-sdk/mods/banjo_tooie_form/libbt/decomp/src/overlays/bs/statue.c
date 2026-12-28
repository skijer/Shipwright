#include "../../../../port/generated/entrypoints.h"
#undef _bsstatue_entrypoint_0
#define bsstatue_entrypoint_0 bsstatue_entrypoint_0_shared
#undef _bsstatue_entrypoint_1
#define bsstatue_entrypoint_1 bsstatue_entrypoint_1_shared
#undef _bsstatue_entrypoint_2
#define bsstatue_entrypoint_2 bsstatue_entrypoint_2_shared
#undef _bsstatue_entrypoint_3
#define bsstatue_entrypoint_3 bsstatue_entrypoint_3_shared
#undef _bsstatue_entrypoint_4
#define bsstatue_entrypoint_4 bsstatue_entrypoint_4_shared
#undef _bsstatue_entrypoint_5
#define bsstatue_entrypoint_5 bsstatue_entrypoint_5_shared
#undef _bsstatue_entrypoint_6
#define bsstatue_entrypoint_6 bsstatue_entrypoint_6_shared
#undef _bsstatue_entrypoint_7
#define bsstatue_entrypoint_7 bsstatue_entrypoint_7_shared
#undef _bsstatue_entrypoint_8
#define bsstatue_entrypoint_8 bsstatue_entrypoint_8_shared
#undef _bsstatue_entrypoint_9
#define bsstatue_entrypoint_9 bsstatue_entrypoint_9_shared

#include "../../../include/bs/statue.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/drone.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/input.h"
#include "../../../include/ba/key.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/ba/dialog.h"
#include "../../../include/bs/drone.h"
#include "../../../include/bs/rest.h"
#include "../../../include/bs/state.h"
#include "../../../include/core1/1E29B60.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E67DA0.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1EA78C0.h"
#include "../../../include/core2/1ED4E30.h"
#include "../../../include/core2/anctrl.h"
#include "../../../include/player.h"

extern void (*D_808015A0_bsstatue[])(PlayerState *);
extern void (*D_808015B0_bsstatue[])(PlayerState *);
extern void (*D_808015C0_bsstatue[])(PlayerState *);
extern void (*D_808015D0_bsstatue[])(PlayerState *);
extern void (*D_808015E0_bsstatue[])(PlayerState *);
extern void (*D_808015F0_bsstatue[])(PlayerState *);
extern void (*D_80801600_bsstatue[])(PlayerState *);
extern void (*D_80801610_bsstatue[])(PlayerState *);

void func_80800000_bsstatue(PlayerState* self, s32 arg1) {
    s32 temp_v0;

    temp_v0 = func_800CEAA8(2);
    if (((temp_v0 != 0) && (arg1 == 0)) || ((temp_v0 == 0) && (arg1 != 0))) {
        func_800CE88C(2, arg1);
    }
}

f32 func_80800050_bsstatue(PlayerState* self) {
    return (f32)func_800CEA84(2);
}

s32 func_80800078_bsstatue(PlayerState* self) {
    return func_800CEAD0(2);
}

s32 func_8080009C_bsstatue(PlayerState* self) {
    return func_800CEAA8(2);
}

void func_808000C0_bsstatue(PlayerState* self, f32 arg1) {
    func_800CE8D8(2, arg1, (s32)arg1);
    func_800CE88C(2, 1);
}

s32 func_80800104_bsstatue(PlayerState* self) {
    return func_8001211C() == self->unk168.word;
}

void func_80800130_bsstatue(PlayerState* self) {
    if (func_8009E74C(self, 7) == 0) {
        func_800947EC(self, 1, 0);
        func_8009E474(self);
        bastick_popZone(self);
        func_80095A40(self);
        func_8009590C(self, 0.0f);
        func_800A4D6C(self, 1.0f, 1.0f);
        func_80092864(self, 1.0f);
        func_80095964(self, 0);
        func_800A25DC(self, 1);
        func_800A2018(self, -1);
        func_8009EB00(func_80800050_bsstatue(self));
        func_80800000_bsstatue(self, 0);
    }
}

void func_808001FC_bsstatue(PlayerState* self) {
    if (func_8009E77C(self, 7) == 0) {
        baflag_clear(self, 0x40);
        func_8009E4AC(self);
        func_8009E55C(self, 0, 150.0f);
        func_8009E53C(self, 0, 80.0f);
        func_8009E55C(self, 1, 160.0f);
        func_8009E53C(self, 1, -90.0f);
        func_800A4D6C(self, 1.5f, 1.0f);
        bastick_pushZone(self);
        bastick_setZoneMax(self, 0, 0.12f);
        bastick_setZoneMax(self, 1, 1.0f);
        func_800959C8(self, 200.0f, 110.0f);
        func_8009590C(self, 200.0f);
        func_80092864(self, 3.5999908f);
        if (func_8080009C_bsstatue(self) == 0) {
            func_808000C0_bsstatue(self, func_8009EA7C());
        }
        func_80095964(self, 1);
        func_800A25DC(self, 0);
        func_800A2018(self, 0);
        func_800947EC(self, 1, 1);
        self->unk168.word = func_8001211C() - 1;
    }
}

void bsstatue_entrypoint_0(PlayerState* self) {
    if (func_80800050_bsstatue(self) <= 1.0f) {
        baflag_set(self, 0x3F);
    }
}

void bsstatue_entrypoint_1(PlayerState* self) {
    func_808000C0_bsstatue(self, 75.0f);
}

void func_808003B4_bsstatue(PlayerState* self) {
    switch (func_8009E6EC(self)) {
        case 0x20:
        case 0x21:
        case 0x23:
        case 0x24:
        case 0x2D:
        case 0x2E:
        case 0x51:
        case 0x52:
            func_8009E830(self, 1);
            break;
        case 0x82:
            self->unk168.word = func_8001211C();
            func_8009E830(self, 2);
            break;
        default:
            func_80099B94(self);
            break;
    }
}

void func_80800474_bsstatue(PlayerState* self) {
    if (_badrone_entrypoint_31(self) != 0) {
        func_80800000_bsstatue(self, 1);
    }
    _bsdrone_entrypoint_2(self);
    func_80800130_bsstatue(self);
}

void func_808004B4_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    _bsdrone_entrypoint_0(self);
    if (_badrone_entrypoint_31(self) != 0) {
        func_80800000_bsstatue(self, 0);
    }
}

void func_808004F4_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    _bsdrone_entrypoint_1(self);
    if (func_80800078_bsstatue(self) != 0) {
        next_state = 0xFD;
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_2(s32 arg0))(PlayerState *) {
    return D_808015A0_bsstatue[arg0];
}

void func_8080054C_bsstatue(PlayerState* self, u32 arg1) {
    AnimCtrl* anim_ctrl;
    f32 yaw;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    self->unk15C.bytes[0] = arg1;
    switch (arg1) {
        case 0:
            baphysics_reset_gravity(self);
            baflag_clear(self, 0x2D);
            break;
        case 1:
            anctrl_reset(anim_ctrl);
            anctrl_setIndex(anim_ctrl, 0x1EF);
            anctrl_setDuration(anim_ctrl, 1.2f);
            anctrl_setSubrange(anim_ctrl, 0.0f, 0.2833f);
            anctrl_setPlaybackType(anim_ctrl, 1);
            anctrl_start(anim_ctrl);
            func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_6_AIRBORN);
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            if (bastick_distance(self) != 0.0f) {
                yaw_setIdeal(self, bastick_getAngleRelativeToBanjo(self));
            }
            break;
        case 2:
            baanim_setEndAndDuration(self, 0.4656f, 0.8f);
            baphysics_set_target_yaw(self, yaw_getIdeal(self));
            func_80800BEC_bsstatue(self);
            yaw = yaw_getIdeal(self);
            baphysics_set_horizontal_velocity(self, yaw, baphysics_get_target_horizontal_velocity(self));
            baphysics_set_vertical_velocity(self, 710.0f);
            baphysics_set_gravity(self, -2400.0f);
            break;
        case 3:
            baanim_setEndAndDuration(self, 0.5456f, 8.0f);
            break;
        case 4:
            func_8009E55C(self, 2, 250.0f);
            func_8009E53C(self, 2, -180.0f);
            func_8009E5A4(self, 2, 2);
            baflag_set(self, 0x2D);
            baanim_setEndAndDuration(self, 1.0f, 1.2f);
            break;
        case 5:
            func_800A2EAC(self);
            baflag_clear(self, 0x2D);
            func_8009E55C(self, 2, 0.0f);
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            break;
        default:
            break;
    }
}

void func_80800790_bsstatue(PlayerState* self) {
    if (baflag_isTrue(self, BA_FLAG_F) != 0) {
        func_8009B7C0(self);
        return;
    }
    func_80800BEC_bsstatue(self);
}

void func_808007D4_bsstatue(PlayerState* self) {
    func_80800130_bsstatue(self);
    func_8080054C_bsstatue(self, 0);
    if (bs_getNextState(self) == 0xF9) {
        baphysics_set_target_horizontal_velocity(self, 0.0f);
    }
}

void func_8080081C_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    self->unk15C.word = 0;
    func_8080054C_bsstatue(self, 1);
}

void func_8080084C_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 velocity[3];

    bsstatue_entrypoint_0(self);
    func_8009BB24(self, velocity);
    if (((bakey_released(self, BUTTON_A) != 0) && (velocity[1] > 0.0f)) || (player_canFullJump(self) == 0)) {
        baphysics_reset_gravity(self);
    }
    switch (self->unk15C.bytes[0]) {
        case 1:
            if (baanim_isStopped(self) != 0) {
                func_8080054C_bsstatue(self, 2);
            }
            break;
        case 2:
            func_80800790_bsstatue(self);
            if (baanim_isStopped(self) != 0) {
                func_8080054C_bsstatue(self, 3);
            }
            break;
        case 3:
            func_80800790_bsstatue(self);
            if (func_8008DF8C(self, 0x5A) != 0) {
                func_8080054C_bsstatue(self, 4);
            }
            break;
        case 4:
            func_80800790_bsstatue(self);
            if (player_isStable(self) != 0) {
                func_8080054C_bsstatue(self, 5);
            }
            break;
        case 5:
            if (baanim_isStopped(self) != 0) {
                next_state = 0xF9;
            }
            break;
        default:
            break;
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_3(s32 arg0))(PlayerState *) {
    return D_808015B0_bsstatue[arg0];
}

void func_808009C0_bsstatue(PlayerState* self) {
    func_8009E53C(self, 2, 0.0f);
    func_8009E5A4(self, 2, 3);
    func_8009E55C(self, 2, 0.0f);
    baflag_clear(self, 0x2B);
    func_80800130_bsstatue(self);
}

void func_80800A24_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    func_8009E55C(self, 2, 110.0f);
    func_8009E5A4(self, 2, 3);
    baanim_playForDuration_onceSmooth(self, 0x1F0, 1.3f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 2, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
}

void func_80800AA8_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsstatue_entrypoint_0(self);
    if (baanim_isAt(self, 0.05f) != 0) {
        func_8009DBB0(self, 0x4A1, 0.88f, 0.92f, 7000);
    }
    if (baanim_isAt(self, 0.4f) != 0) {
        func_8009DBB0(self, 0x632, 0.6f, 0.65f, 12000);
    }
    if (baanim_isAt(self, 0.85f) != 0) {
        func_8009DBB0(self, 0x4A1, 0.94f, 0.98f, 6000);
    }
    if (baanim_isAt(self, 0.5f) != 0) {
        baflag_clear(self, 0x2B);
    }
    if (baanim_isAt(self, 0.3597f) != 0) {
        baflag_set(self, 0x2B);
    }
    if (baanim_isStopped(self) != 0) {
        next_state = 0xF9;
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_4(s32 arg0))(PlayerState *) {
    return D_808015C0_bsstatue[arg0];
}

void func_80800BEC_bsstatue(PlayerState* self) {
    f32 zone_position;

    zone_position = bastick_getZonePosition(self);
    switch (bastick_getZone(self)) {
        case BS_STICK_ZONE_ID_0:
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            break;
        case BS_STICK_ZONE_ID_1:
            baphysics_set_target_horizontal_velocity(self, ml_mapNormal_f(zone_position, 100.0f, 650.0f));
            break;
        default:
            break;
    }
}

void func_80800C64_bsstatue(PlayerState* self) {
    func_80800000_bsstatue(self, 1);
    _bsrest_entrypoint_14(self);
    func_80800130_bsstatue(self);
}

void func_80800C98_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    _bsrest_entrypoint_16(self);
    func_80800000_bsstatue(self, 0);
}

void func_80800CCC_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_bsrest_entrypoint_20(self) != 0) {
        next_state = _bsrest_entrypoint_13(self);
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_5(s32 arg0))(PlayerState *) {
    return D_808015D0_bsstatue[arg0];
}

void func_80800D20_bsstatue(PlayerState* self) {
    if (func_8009E6EC(self) != 0x81) {
        func_808003B4_bsstatue(self);
        return;
    }
    if (func_80099A58(self) == 0x11E8) {
        self->unk164.word++;
    }
    func_8009E830(self, 2);
}

void func_80800D84_bsstatue(PlayerState* self) {
    func_800A05DC(self);
    func_8009EBD0();
    baflag_set(self, 0x40);
}

void func_80800DB8_bsstatue(PlayerState* self, u8 arg1) {
    self->unk15C.bytes[0] = arg1;
    switch (arg1) {
        case 1:
            baanim_playForDuration_loopSmooth(self, 0x1EE, 6.5f);
            func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 2, BA_PHYSICS_2_NORMAL);
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            func_8009BA9C(self, NULL);
            self->unk164.word = 0;
            break;
        case 2:
            baanim_playForDuration_onceSmooth(self, 0x1F1, 2.0f);
            func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 2, BA_PHYSICS_2_NORMAL);
            baphysics_set_target_horizontal_velocity(self, 0.0f);
            func_8009BA9C(self, NULL);
            func_800FC660(0x17);
            break;
        case 3:
            func_80800D84_bsstatue(self);
            break;
        default:
            break;
    }
}

void func_80800EAC_bsstatue(PlayerState* self) {
    func_8008E95C(self);
    func_80800130_bsstatue(self);
}

void func_80800ED4_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    func_8008E944(self);
    if (_badialog_entrypoint_4(self, 0x11E8, 4, FLAG_051_UNK) != 0) {
        func_80800DB8_bsstatue(self, 1);
        return;
    }
    func_80800DB8_bsstatue(self, 2);
}

void func_80800F3C_bsstatue(PlayerState* self) {
    func_8080147C_bsstatue(self);
    switch (self->unk15C.bytes[0]) {
        case 1:
            if (self->unk164.word != 0) {
                func_80800DB8_bsstatue(self, 2);
            }
            break;
        case 2:
            if (baanim_isAt(self, 0.9f) != 0) {
                func_80800DB8_bsstatue(self, 3);
            }
            break;
        default:
            break;
    }
}

void (*bsstatue_entrypoint_6(s32 arg0))(PlayerState *) {
    return D_808015E0_bsstatue[arg0];
}

void func_80800FCC_bsstatue(PlayerState* self) {
    func_80800130_bsstatue(self);
}

void func_80800FEC_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    baanim_playForDuration_onceSmooth(self, 0x1F1, 2.0f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 2, BA_PHYSICS_2_NORMAL);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_8009BA9C(self, NULL);
    func_800FC660(0x17);
}

void func_80801060_bsstatue(PlayerState* self) {
    func_8080147C_bsstatue(self);
    if (baanim_isAt(self, 0.9f) != 0) {
        func_80800D84_bsstatue(self);
    }
}

void (*bsstatue_entrypoint_7(s32 arg0))(PlayerState *) {
    return D_808015F0_bsstatue[arg0];
}

void func_808010B4_bsstatue(PlayerState* self) {
    func_80800130_bsstatue(self);
}

void func_808010D4_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    baanim_playForDuration_loopSmooth(self, 0x1EE, 6.5f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_3_BOUNDED, 1, BA_PHYSICS_2_NORMAL);
    yaw_setVelocityBounded(self, 300.0f, 3.5f);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
}

void func_80801144_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsstatue_entrypoint_0(self);
    if (bainput_should_enter_first_person(self) != 0) {
        next_state = _badrone_entrypoint_24(self);
    }
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_1) {
        next_state = 0xFA;
    }
    if (bakey_pressed(self, BUTTON_B) != 0) {
        next_state = 0xFC;
        if (func_80800104_bsstatue(self) != 0) {
            next_state = 0xF8;
        }
    }
    if (bakey_pressed(self, BUTTON_A) != 0) {
        next_state = 0xFB;
    }
    if (func_80800078_bsstatue(self) != 0) {
        next_state = 0xFD;
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_8(s32 arg0))(PlayerState *) {
    return D_80801600_bsstatue[arg0];
}

void func_80801218_bsstatue(PlayerState* self) {
    func_80800130_bsstatue(self);
}

void func_80801238_bsstatue(PlayerState* self) {
    func_808001FC_bsstatue(self);
    baanim_playForDuration_loopSmooth(self, 0x1E5, 1.38f);
    func_8009FFD8(self, BAANIM_UPDATE_2_SCALE_HORZ, YAW_TYPE_3_BOUNDED, 1, BA_PHYSICS_2_NORMAL);
    yaw_setVelocityBounded(self, 300.0f, 3.5f);
    baanim_setDurationRange(self, 0.3f, 4.0f);
    func_8008C9F0(self, 100.0f, 650.0f, 2.0f, 0.9f);
    func_8008CA30(self, 1.0f);
    self->unk160.word = 0;
}

void func_808012E8_bsstatue(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    bsstatue_entrypoint_0(self);
    func_800A2D2C(self, 0.4917f, 3);
    func_800A2D2C(self, 0.9917f, 4);
    if ((baanim_isAt(self, 0.4917f) != 0) || (baanim_isAt(self, 0.9917f) != 0)) {
        if ((self->unk160.word == 0) && (rand_f() < 0.55f)) {
            self->unk160.word = 1;
            func_8009DB04(self, 0x4A1, rand_fBounded(0.88f, 0.96f), 5000);
        } else {
            self->unk160.word = 0;
        }
    }
    func_80800BEC_bsstatue(self);
    if ((bastick_getZone(self) == BS_STICK_ZONE_ID_0) && (func_8009BCD4(self, 3.0f) != 0)) {
        next_state = 0xF9;
    }
    if (bakey_pressed(self, BUTTON_B) != 0) {
        if (func_80800104_bsstatue(self) != 0) {
            next_state = 0xF8;
        } else {
            next_state = 0xFC;
        }
    }
    if (bakey_pressed(self, BUTTON_A) != 0) {
        next_state = 0xFB;
    }
    if (func_80800078_bsstatue(self) != 0) {
        next_state = 0xFD;
    }
    bs_setState(self, next_state);
}

void (*bsstatue_entrypoint_9(s32 arg0))(PlayerState *) {
    return D_80801610_bsstatue[arg0];
}

void func_8080147C_bsstatue(PlayerState* self) {
    if (baanim_isAt(self, 0.16f) != 0) {
        func_8009DB04(self, 0x632, 0.8f, 12000);
    }
    if (baanim_isAt(self, 0.39f) != 0) {
        func_8009DB04(self, 0x632, 0.7f, 16000);
    }
    if (baanim_isAt(self, 0.74f) != 0) {
        func_8009DB04(self, 0x632, 0.6f, 20000);
    }
}
