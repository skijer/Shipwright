#include "../../../../port/generated/entrypoints.h"
#undef _bsride_entrypoint_0
#define bsride_entrypoint_0 bsride_entrypoint_0_shared
#undef _bsride_entrypoint_1
#define bsride_entrypoint_1 bsride_entrypoint_1_shared
#undef _bsride_entrypoint_2
#define bsride_entrypoint_2 bsride_entrypoint_2_shared
#undef _bsride_entrypoint_3
#define bsride_entrypoint_3 bsride_entrypoint_3_shared

#include "../../../include/bs/ride.h"
#include "../../../include/ba/anim.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/fpctrl.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/roll.h"
#include "../../../include/bs/state.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/anctrl.h"
#include "../../../include/su/baddiefind.h"
#include "../../../include/player.h"

extern void (*D_808009C0_bsride[])(PlayerState *);
extern BsRideAnimEntry D_808009D0_bsride[];
extern void (*D_80800A70_bsride[])(PlayerState *);
extern void (*D_80800A80_bsride[])(PlayerState *);
extern void (*D_80800A90_bsride[])(PlayerState *);

void func_80800000_bsride(PlayerState* self) {
    self->unk15C.word = (s32)_subaddiefind_entrypoint_2(func_8009EA64(), 0)->unk0;
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_800A34E4(self, 0);
    func_800961AC(self, 8);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_7_FREEZE);
    func_800947EC(self, 1, 1);
}

void func_8080008C_bsride(PlayerState* self) {
    self->unk15C.word = 0;
    func_800947EC(self, 1, 0);
    func_800A34E4(self, 1);
    func_800961AC(self, 1);
    baroll_setIdeal(self, 0.0f);
    func_8009BF5C(self, 0.0f);
}

void func_808000F0_bsride(PlayerState* self) {
    func_8009EAE8(0);
    func_8080008C_bsride(self);
}

void func_8080011C_bsride(PlayerState* self) {
    if (func_8009E6EC(self) == 0x28) {
        func_808000F0_bsride(self);
        func_8009E830(self, 2);
        return;
    }
    func_80099B94(self);
}

void func_8080016C_bsride(PlayerState* self) {
    func_8080008C_bsride(self);
}

void func_8080018C_bsride(PlayerState* self) {
    func_80800000_bsride(self);
    baanim_playForDuration_loopSmooth(self, 0x256, 0.9f);
    player_getCoords(self, &self->unk16C);
}

void func_808001CC_bsride(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    f32 position[3];
    f32 delta[3];
    f32* previous_position;
    f32 distance;
    f32 anim_duration;

    player_getCoords(self, position);
    previous_position = &self->unk16C;
    ml_getdiff_vec3f(delta, position, previous_position);
    ml_vec3f_copy(previous_position, position);
    distance = ml_vec3f_magnitude(delta);
    anim_duration = ml_map_f(distance / time_getDelta(), 0.0f, 2000.0f, 0.9f, 0.22f);
    anctrl_setDuration(baanim_getAnimCtrlPtr(self), anim_duration);
    if (self->unk15C.word == 0) {
        next_state = BS_STATE_2F_FALL;
    }
    bs_setState(self, next_state);
}

void (*bsride_entrypoint_0(s32 arg0))(PlayerState *) {
    return D_808009C0_bsride[arg0];
}

void func_808002A0_bsride(PlayerState* self) {
    s32 event_id;
    AnimCtrl* anim_ctrl;
    BsRideAnimEntry* entry;

    event_id = func_8009E6EC(self);
    anim_ctrl = baanim_getAnimCtrlPtr(self);
    for (entry = D_808009D0_bsride; entry->event_id != 0; entry++) {
        s32 is_same_anim;
        s32 should_start;
        s32 should_restart;
        s32 should_start_once;
        s32 is_past_threshold;

        if (event_id != entry->event_id) {
            continue;
        }
        is_same_anim = anctrl_getIndex(anim_ctrl) == entry->anim_id;
        should_start = (entry->mode == 1) && (self->unk160.word == 0);
        should_restart = (entry->mode == 1) && (self->unk160.word == 1);
        should_start_once = (entry->mode == 0) && (self->unk160.word == 0);
        is_past_threshold = (entry->restart_after_threshold == 1) && (entry->threshold < anctrl_getAnimTimer(anim_ctrl));
        if (should_start || (should_start_once && !is_same_anim) || (should_restart && is_past_threshold)) {
            anctrl_reset(anim_ctrl);
            anctrl_setIndex(anim_ctrl, entry->anim_id);
            anctrl_setDuration(anim_ctrl, entry->duration);
            if (entry->is_looping == 1) {
                anctrl_setPlaybackType(anim_ctrl, 2);
            } else {
                anctrl_setPlaybackType(anim_ctrl, 1);
                anctrl_setSubrange(anim_ctrl, 0.0f, entry->subrange_end);
            }
            anctrl_start(anim_ctrl);
            if (entry->mode == 1) {
                func_8009D89C(self, 1.0f);
            }
            self->unk160.word = entry->mode;
        }
        func_8009E830(self, 2);
        return;
    }
    func_8080011C_bsride(self);
}

void func_808004AC_bsride(PlayerState* self) {
    func_80093230(self, 1.0f);
    func_8080008C_bsride(self);
}

void func_808004D8_bsride(PlayerState* self) {
    func_80800000_bsride(self);
    baanim_playForDuration_loopSmooth(self, 0x281, 0.7f);
    func_80093230(self, 1.35f);
    self->unk160.word = 0;
}

void func_80800524_bsride(PlayerState* self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if ((self->unk160.word == 1) && (baanim_isStopped(self) != 0)) {
        baanim_playForDuration_loopSmooth(self, 0x281, 0.7f);
        self->unk160.word = 0;
    }
    if (self->unk15C.word == 0) {
        next_state = BS_STATE_2F_FALL;
    }
    bs_setState(self, next_state);
}

void (*bsride_entrypoint_1(s32 arg0))(PlayerState *) {
    return D_80800A70_bsride[arg0];
}

void func_808005B8_bsride(PlayerState* self) {
    func_8080008C_bsride(self);
}

void func_808005D8_bsride(PlayerState* self) {
    func_80800000_bsride(self);
    baanim_playForDuration_loopSmooth(self, 0x83, 1.8f);
}

void func_8080060C_bsride(PlayerState* self) {
    AnimCtrl* anim_ctrl;
    BanjoStateId next_state = BS_STATE_2F_FALL;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    if (self->unk15C.word != 0) {
        next_state = BS_STATE_0_INVALID;
        func_8008B10C(anim_ctrl, _chhandcart_entrypoint_1(self->unk15C.word));
    }
    bs_setState(self, next_state);
}

void func_8080066C_bsride(PlayerState* self) {
    if (func_8009E6EC(self) == 0x28) {
        func_808000F0_bsride(self);
        func_8009E830(self, 2);
        return;
    }
    func_80099B94(self);
}

void (*bsride_entrypoint_2(s32 arg0))(PlayerState *) {
    return D_80800A80_bsride[arg0];
}

void func_808006D0_bsride(PlayerState* self, s32 arg1) {
    self->unk160.word = arg1;
    switch (arg1) {
        case 0:
            _bafpctrl_entrypoint_14(self, 1);
            _bafpctrl_entrypoint_11(self, 0xF, 0);
            baflag_clear(self, 0x2E);
            break;
        case 1:
            _bafpctrl_entrypoint_14(self, 1);
            func_800F817C(self->unk184, 1);
            break;
        case 2:
            _bafpctrl_entrypoint_9(self, 0);
            _bafpctrl_entrypoint_11(self, 0xF, 1);
            _bafpctrl_entrypoint_14(self, 3);
            baflag_set(self, 0x24);
            break;
        default:
            break;
    }
}

void func_80800798_bsride(PlayerState* self) {
    switch (func_8009E6EC(self)) {
        case 0x28:
            func_808000F0_bsride(self);
            func_8009E830(self, 2);
            break;
        case 0x4B:
            if (self->unk160.word == 2) {
                func_808006D0_bsride(self, 1);
            } else {
                func_808006D0_bsride(self, 2);
            }
            func_8009E830(self, 2);
            break;
        default:
            func_80099B94(self);
            break;
    }
}

void func_8080084C_bsride(PlayerState* self) {
    func_808006D0_bsride(self, 0);
    func_8080008C_bsride(self);
}

void func_80800878_bsride(PlayerState* self) {
    func_80800000_bsride(self);
    baanim_playForDuration_loopSmooth(self, 0x481, 0.83f);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_7_FREEZE);
    baphysics_set_target_horizontal_velocity(self, 0.0f);
    func_800A34E4(self, 0);
    func_800961AC(self, 6);
    self->unk160.word = 0;
    func_808006D0_bsride(self, 1);
}

void func_80800904_bsride(PlayerState* self) {
    AnimCtrl* anim_ctrl;
    BanjoStateId next_state = BS_STATE_0_INVALID;

    anim_ctrl = baanim_getAnimCtrlPtr(self);
    if (self->unk160.word == 2) {
        baflag_set(self, 0x2E);
    }
    if (self->unk15C.word != 0) {
        _chflysaucer_entrypoint_0(self->unk15C.word, anctrl_getAnimTimer(anim_ctrl));
    } else {
        next_state = BS_STATE_2F_FALL;
    }
    bs_setState(self, next_state);
}

void (*bsride_entrypoint_3(s32 arg0))(PlayerState *) {
    return D_80800A90_bsride[arg0];
}
