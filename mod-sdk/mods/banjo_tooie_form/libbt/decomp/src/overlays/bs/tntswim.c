#include "../../../../port/generated/entrypoints.h"
#undef _bstntswim_entrypoint_0
#define bstntswim_entrypoint_0 bstntswim_entrypoint_0_shared
#undef _bstntswim_entrypoint_1
#define bstntswim_entrypoint_1 bstntswim_entrypoint_1_shared
#undef _bstntswim_entrypoint_2
#define bstntswim_entrypoint_2 bstntswim_entrypoint_2_shared
#undef _bstntswim_entrypoint_3
#define bstntswim_entrypoint_3 bstntswim_entrypoint_3_shared
#undef _bstntswim_entrypoint_4
#define bstntswim_entrypoint_4 bstntswim_entrypoint_4_shared

#include "../../../include/bs/tntswim.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/key.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs/drone.h"
#include "../../../include/bs/rest.h"
#include "../../../include/bs/state.h"
#include "../../../include/core1/1E29B60.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E76880.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/anctrl.h"
#include "../../../include/player.h"

extern void (*D_808009B0_bstntswim[])(PlayerState *);
extern void (*D_808009C0_bstntswim[])(PlayerState *);
extern void (*D_808009D0_bstntswim[])(PlayerState *);
extern void (*D_808009E0_bstntswim[])(PlayerState *);
extern void (*D_808009F0_bstntswim[])(PlayerState *);

void func_80800000_bstntswim(PlayerState* self) {
    f32 position[3];
    unkStruct800BA198 *sprite;

    if (func_80096544(self) == 0) {
        return;
    }
    if (rand_f() > 0.5f) {
        func_80092C00(self, position);
    } else {
        func_80092C24(self, position);
    }
    sprite = func_8009FBB0(self, position, 0.0f);
    func_800BA930((unkStruct800BA198*)sprite, -60, -100, -60, 60, 0, 60);
    func_800BA22C(sprite, 1);
}

void func_808000B0_bstntswim(PlayerState* self) {
    f32 zone_position;

    zone_position = bastick_getZonePosition(self);
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_0) {
        baphysics_set_target_horizontal_velocity(self, 0.0f);
        return;
    }
    baphysics_set_target_horizontal_velocity(self, ml_mapNormal_f(zone_position, 30.0f, 200.0f));
}

void func_80800114_bstntswim(PlayerState* self) {
    _bstnt_entrypoint_3(self);
    if (func_8009E6C4(self, 1) == 0) {
        baphysics_set_gravity(self, 100.0f);
        baphysics_set_terminal_velocity(self, 133.33f);
        func_800961AC(self, 3);
    }
}

void func_80800174_bstntswim(PlayerState* self) {
    if (func_8009E69C(self, 1) == 0) {
        baphysics_reset_terminal_velocity(self);
        baphysics_reset_gravity(self);
        func_800961AC(self, 1);
    }
    _bstnt_entrypoint_2(self);
}

void func_808001CC_bstntswim(PlayerState* self) {
    func_8009BC34(self);
    func_800961AC(self, 1);
    _bstnt_entrypoint_2(self);
}

void func_80800200_bstntswim(PlayerState* self) {
    f32 fall_speed;

    _bstnt_entrypoint_3(self);
    baphysics_set_gravity(self, 0.0f);
    baphysics_set_terminal_velocity(self, -399.99f);
    func_800961AC(self, 3);
    func_8009BC5C(self, 2.0f);
    func_800A046C(self);
    fall_speed = func_800A3298(self);
    baanim_playForDuration_loopSmooth(self, 0xE7, 6.5f);
    self->unk16C = ml_map_f(fall_speed, 40.0f, 1000.0f, -300.0f, -1200.0f);
    baphysics_set_vertical_velocity(self, self->unk16C);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_3_BOUNDED, 3, BA_PHYSICS_6_AIRBORN);
}

void func_808002D0_bstntswim(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 position[3];
    unkStruct800BA198 *sprite;

    player_getCoords(self, position);
    position[1] += 60.0f;
    sprite = func_8009FBB0(self, position, 20.0f);
    func_800BA930((unkStruct800BA198*)sprite, -30, -30, -30, 30, 30, 30);
    func_800BA22C(sprite, 1);
    if (self->unk16C < 0.0f) {
        self->unk16C += ml_max_f(mlAbsF(self->unk16C) * 0.1f, 50.0f);
        baphysics_set_vertical_velocity(self, self->unk16C);
    }
    if (player_isStable(self) != 0) {
        next_state = 0x10F;
    }
    if (player_inWater(self) == 0) {
        next_state = 0x10C;
    }
    if (baphysics_get_vertical_velocity(self) >= 0.0f) {
        next_state = 0x10F;
    }
    _bstnt_entrypoint_4(self);
    bs_setState(self, next_state);
}

void (*bstntswim_entrypoint_0(s32 arg0))(PlayerState *) {
    return D_808009B0_bstntswim[arg0];
}

void func_8080042C_bstntswim(PlayerState* self) {
    func_80800114_bstntswim(self);
    baanim_playForDuration_loopSmooth(self, 0xE7, 6.5f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_3_BOUNDED, 3, BA_PHYSICS_2_NORMAL);
    yaw_setVelocityBounded(self, 500.0f, 5.0f);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
}

void func_8080049C_bstntswim(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    AnimCtrl* anim_ctrl;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    if ((func_8001210C(7) == 0) && (rand_f() < 0.5f)) {
        func_8009FC34(self, 1);
    }
    if ((func_8001210C(7) == 0) && (rand_f() < 0.5f)) {
        func_80800000_bstntswim(self);
    }
    if (anctrl_isAt(anim_ctrl, 0.01f) != 0) {
        func_8009DEC0(self, 0x46F, 0.85f, 1.15f, 16000, 16000);
    }
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_1) {
        next_state = 0x110;
    }
    if (player_inWater(self) == 0) {
        next_state = 0x10C;
    }
    if (_bstnt_entrypoint_8(self) != 0) {
        next_state = 0x10E;
    }
    if ((player_atWaterSurface(self) != 0) && (bakey_pressed(self, BUTTON_A) != 0)) {
        next_state = 0x107;
    }
    _bstnt_entrypoint_4(self);
    bs_setState(self, next_state);
}

void func_808005FC_bstntswim(PlayerState* self) {
    func_80800174_bstntswim(self);
}

void (*bstntswim_entrypoint_1(s32 arg0))(PlayerState *) {
    return D_808009C0_bstntswim[arg0];
}

void func_80800630_bstntswim(PlayerState* self) {
    func_80800114_bstntswim(self);
    baanim_playForDuration_loopSmooth(self, 0xE8, 0.8f);
    func_8008CA4C(self, BAANIM_UPDATE_2_SCALE_HORZ);
    baanim_setDurationRange(self, 0.3f, 1.5f);
    func_8008C9F0(self, 30.0f, 200.0f, 0.8f, 0.45f);
    yaw_setUpdateType(self, YAW_TYPE_3_BOUNDED);
    yaw_setVelocityBounded(self, 500.0f, 5.0f);
    func_8009D2D8(self, 1);
    baphysics_set_type(self, BA_PHYSICS_2_NORMAL);
}

void func_808006E4_bstntswim(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    AnimCtrl* anim_ctrl;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    if (anctrl_isAt(anim_ctrl, 0.38f) != 0) {
        func_8009FD24(self, 1);
    }
    if (anctrl_isAt(anim_ctrl, 0.88f) != 0) {
        func_8009FD24(self, 0);
    }
    if (anctrl_isAt(anim_ctrl, 0.2f) != 0) {
        func_8009DE74(self, 0x40C, 0.9f, 1.1f);
    }
    if (anctrl_isAt(anim_ctrl, 0.7f) != 0) {
        func_8009DE74(self, 0x40C, 0.9f, 1.1f);
    }
    func_808000B0_bstntswim(self);
    if (bastick_getZone(self) == BS_STICK_ZONE_ID_0) {
        next_state = 0x10F;
    }
    if (player_inWater(self) == 0) {
        next_state = 0x10C;
    }
    if (_bstnt_entrypoint_8(self) != 0) {
        next_state = 0x10E;
    }
    if ((player_atWaterSurface(self) != 0) && (bakey_pressed(self, BUTTON_A) != 0)) {
        next_state = 0x107;
    }
    _bstnt_entrypoint_4(self);
    bs_setState(self, next_state);
}

void func_80800830_bstntswim(PlayerState* self) {
    func_80800174_bstntswim(self);
}

void (*bstntswim_entrypoint_2(s32 arg0))(PlayerState *) {
    return D_808009D0_bstntswim[arg0];
}

void func_80800864_bstntswim(PlayerState* self) {
    _bsrest_entrypoint_14(self);
    func_80800174_bstntswim(self);
}

void func_8080088C_bstntswim(PlayerState* self) {
    func_80800114_bstntswim(self);
    _bsrest_entrypoint_16(self);
}

void func_808008B4_bstntswim(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_bsrest_entrypoint_20(self) != 0) {
        next_state = 0x10F;
    }
    _bstnt_entrypoint_4(self);
    bs_setState(self, next_state);
}

void (*bstntswim_entrypoint_3(s32 arg0))(PlayerState *) {
    return D_808009E0_bstntswim[arg0];
}

void func_8080090C_bstntswim(PlayerState* self) {
    func_80800114_bstntswim(self);
    _bsdrone_entrypoint_0(self);
}

void func_80800934_bstntswim(PlayerState* self) {
    _bsdrone_entrypoint_1(self);
    _bstnt_entrypoint_4(self);
}

void func_8080095C_bstntswim(PlayerState* self) {
    _bsdrone_entrypoint_2(self);
    func_80800174_bstntswim(self);
}

void (*bstntswim_entrypoint_4(s32 arg0))(PlayerState *) {
    return D_808009F0_bstntswim[arg0];
}
