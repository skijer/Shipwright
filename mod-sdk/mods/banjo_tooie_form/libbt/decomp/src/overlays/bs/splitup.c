#include "../../../../port/generated/entrypoints.h"
#undef _bssplitup_entrypoint_0
#define bssplitup_entrypoint_0 bssplitup_entrypoint_0_shared
#undef _bssplitup_entrypoint_1
#define bssplitup_entrypoint_1 bssplitup_entrypoint_1_shared
#undef _bssplitup_entrypoint_2
#define bssplitup_entrypoint_2 bssplitup_entrypoint_2_shared
#undef _bssplitup_entrypoint_3
#define bssplitup_entrypoint_3 bssplitup_entrypoint_3_shared
#undef _bssplitup_entrypoint_4
#define bssplitup_entrypoint_4 bssplitup_entrypoint_4_shared
#undef _bssplitup_entrypoint_5
#define bssplitup_entrypoint_5 bssplitup_entrypoint_5_shared
#undef _bssplitup_entrypoint_6
#define bssplitup_entrypoint_6 bssplitup_entrypoint_6_shared
#undef _bssplitup_entrypoint_7
#define bssplitup_entrypoint_7 bssplitup_entrypoint_7_shared
#undef _bssplitup_entrypoint_8
#define bssplitup_entrypoint_8 bssplitup_entrypoint_8_shared
#undef _bssplitup_entrypoint_9
#define bssplitup_entrypoint_9 bssplitup_entrypoint_9_shared
#undef _bssplitup_entrypoint_10
#define bssplitup_entrypoint_10 bssplitup_entrypoint_10_shared
#undef _bssplitup_entrypoint_11
#define bssplitup_entrypoint_11 bssplitup_entrypoint_11_shared
#undef _bssplitup_entrypoint_12
#define bssplitup_entrypoint_12 bssplitup_entrypoint_12_shared
#undef _bssplitup_entrypoint_13
#define bssplitup_entrypoint_13 bssplitup_entrypoint_13_shared
#undef _bssplitup_entrypoint_14
#define bssplitup_entrypoint_14 bssplitup_entrypoint_14_shared
#undef _bssplitup_entrypoint_15
#define bssplitup_entrypoint_15 bssplitup_entrypoint_15_shared
#undef _bssplitup_entrypoint_16
#define bssplitup_entrypoint_16 bssplitup_entrypoint_16_shared
#undef _bssplitup_entrypoint_17
#define bssplitup_entrypoint_17 bssplitup_entrypoint_17_shared
#undef _bssplitup_entrypoint_18
#define bssplitup_entrypoint_18 bssplitup_entrypoint_18_shared
#undef _bssplitup_entrypoint_19
#define bssplitup_entrypoint_19 bssplitup_entrypoint_19_shared

#include "../../../include/bs/splitup.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/duo.h"
#include "../../../include/ba/move/goto.h"
#include "../../../include/ba/packctrl.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/playerstate.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/timer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/bs/state.h"
#include "../../../include/core1/1E2B200.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E79FD0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECD170.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/physicstypes.h"
#include "../../../include/su/dialog.h"
#include "../../../include/transformations.h"

extern void (*D_80800700_bssplitup[])(PlayerState *);
extern void (*D_80800710_bssplitup[])(PlayerState *);
extern void (*D_80800720_bssplitup[])(PlayerState *);
extern void (*D_80800730_bssplitup[])(PlayerState *);
extern void (*D_80800740_bssplitup[])(PlayerState *);

Actor *_subaddiefind_entrypoint_5(s32 propId, Actor **found, s32 arg2, f32 position[3], f32 radius, f32 (*distanceFn)(f32[3], f32[3]));
void _baduo_entrypoint_16(PlayerState *self);

void bssplitup_entrypoint_0(PlayerState *self) {
    player_setTransformation(self, TRANSFORM_A_BANJO);
    _bapackctrl_entrypoint_5(self, 3);
    baanim_playForDuration_onceSmooth(self, 0xA2, 2.2f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    func_8009B94C(self, NULL);
    func_8009BA9C(self, NULL);
}

void bssplitup_entrypoint_1(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (baanim_isStopped(self)) {
        next_state = BS_STATE_1_IDLE;
        if (character_getActiveIndex() != self->unk184) {
            func_800F457C(self, 2);
        }
    }
    bs_setState(self, next_state);
}

void bssplitup_entrypoint_2(PlayerState *self) {
    _baduo_entrypoint_7(self, 3);
    if (bs_getNextState(self) != 0x5A) {
        _sudialog_entrypoint_0(0x4F5, 0xC);
    }
}

void (*bssplitup_entrypoint_3(s32 arg0))(PlayerState *) {
    return D_80800700_bssplitup[arg0];
}

void func_8080012C_bssplitup(PlayerState *self, s32 substate) {
    f32 target[3];
    Actor *kazooie;

    self->unk15C.word = substate;
    switch (substate) {
        case 1:
            baanim_playForDuration_onceSmooth(self, 0xA3, 2.2f);
            func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
            func_8009B94C(self, NULL);
            func_8009BA9C(self, NULL);
            func_8009DF18(self, 0x4592, 1.0f, 0x6D60);
            break;

        case 2:
            player_getCoords(self, target);
            _subaddiefind_entrypoint_5(0x156, &kazooie, 2, target, 800.0f, ml_vec3f_distance_sq);
            ml_vec3f_copy(target, kazooie->position);
            _bamovegoto_entrypoint_0(self);
            _bamovegoto_entrypoint_12(self, target);
            _bamovegoto_entrypoint_7(self, (0.51f - baanim_getTimer(self)) * 2.2f);
            _bamovegoto_entrypoint_13(self);
            func_800F9098(0xB, target);
            break;

        case 3:
            baphysics_set_type(self, BA_PHYSICS_2_NORMAL);
            break;

        default:
            break;
    }
}

void bssplitup_entrypoint_4(PlayerState *self) {
    player_setTransformation(self, TRANSFORM_B_KAZOOIE);
    func_800A38F0(self, 0, 0);
    func_80092778(self);
    bastick_func_8009F258(self);
    self->unk15C.word = 0;
    func_8080012C_bssplitup(self, 1);
}

void bssplitup_entrypoint_5(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    switch (self->unk15C.word) {
        case 1:
            if (baanim_isAt(self, 0.05f)) {
                func_8080012C_bssplitup(self, 2);
            }
            break;

        case 2:
            if (baanim_isAt(self, 0.51f)) {
                func_8080012C_bssplitup(self, 3);
            }
            break;

        default:
            break;
    }
    if (baanim_isStopped(self)) {
        next_state = BS_STATE_BB;
        if (character_getActiveIndex() != self->unk184) {
            func_800F457C(self, 2);
        }
    }
    bs_setState(self, next_state);
}

void bssplitup_entrypoint_6(PlayerState *self) {
    _baduo_entrypoint_7(self, 3);
    func_800F8EE4(self->unk184);
}

void (*bssplitup_entrypoint_7(s32 arg0))(PlayerState *) {
    return D_80800710_bssplitup[arg0];
}

void bssplitup_entrypoint_8(PlayerState *self) {
    baanim_playForDuration_loopSmooth(self, 0x6F, 5.5f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    func_8009B94C(self, NULL);
    func_8009BA9C(self, NULL);
    _batimer_set(self, 0, 0.1f);
}

void bssplitup_entrypoint_9(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_batimer_decrement(self, 0)) {
        _baduo_entrypoint_16(self);
        next_state = 0xB9;
    }
    bs_setState(self, next_state);
}

void bssplitup_entrypoint_10(PlayerState *self) {}

void (*bssplitup_entrypoint_11(s32 arg0))(PlayerState *) {
    return D_80800720_bssplitup[arg0];
}

void bssplitup_entrypoint_12(PlayerState *self) {
    baanim_playForDuration_once(self, 0x296, 0.8f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    func_8009B94C(self, NULL);
    baphysics_set_horizontal_velocity(self, ml_normalizeAngle_f(yaw_get(self) + 180.0f), 800.0f);
    func_800A0CF4(self, 1);
    func_8009DF18(self, 0x3EA, 1.0f, 0x6D60);
}

void bssplitup_entrypoint_13(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (baanim_isStopped(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    bs_setState(self, next_state);
}

void bssplitup_entrypoint_14(PlayerState *self) {
    func_800A0CF4(self, 0);
}

void (*bssplitup_entrypoint_15(s32 arg0))(PlayerState *) {
    return D_80800730_bssplitup[arg0];
}

void bssplitup_entrypoint_16(PlayerState *self) {
    baanim_playForDuration_once(self, 0x292, 0.8f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    func_8009B94C(self, NULL);
    baphysics_set_horizontal_velocity(self, yaw_get(self), 800.0f);
    func_800A0CF4(self, 1);
    func_8009DF18(self, 0x3EA, 1.0f, 0x6D60);
}

void bssplitup_entrypoint_17(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (baanim_isStopped(self)) {
        next_state = BS_STATE_1_IDLE;
    }
    bs_setState(self, next_state);
}

void bssplitup_entrypoint_18(PlayerState *self) {
    func_800A0CF4(self, 0);
}

void (*bssplitup_entrypoint_19(s32 arg0))(PlayerState *) {
    return D_80800740_bssplitup[arg0];
}
