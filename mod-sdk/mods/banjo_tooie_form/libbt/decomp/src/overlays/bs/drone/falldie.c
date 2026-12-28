#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronefalldie_entrypoint_0
#define bsdronefalldie_entrypoint_0 bsdronefalldie_entrypoint_0_shared
#undef _bsdronefalldie_entrypoint_1
#define bsdronefalldie_entrypoint_1 bsdronefalldie_entrypoint_1_shared
#undef _bsdronefalldie_entrypoint_2
#define bsdronefalldie_entrypoint_2 bsdronefalldie_entrypoint_2_shared
#undef _bsdronefalldie_entrypoint_3
#define bsdronefalldie_entrypoint_3 bsdronefalldie_entrypoint_3_shared

#include "../../../../include/bs/drone/falldie.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/sudie.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/core2/1E6B900.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E72180.h"
#include "../../../../include/core2/1E72EA0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E7D460.h"
#include "../../../../include/core2/1ED4E30.h"
#include "../../../../include/core2/anctrl.h"
#include "../../../../include/physicstypes.h"


void func_80800000_bsdronefalldie(PlayerState *self, s32 substate) {
    if (substate == 2) {
        _basudie_entrypoint_0(self);
    }
    self->unk190.droneSubstate = substate;
}

void bsdronefalldie_entrypoint_0(PlayerState *self) {
    func_800961AC(self, 1);
    func_80092880(self, 1);
}

void bsdronefalldie_entrypoint_1(PlayerState *self) {
    AnimCtrl *anctrl;
    s32 anim_id;
    f32 duration;
    f32 start;
    f32 end;

    _basudie_entrypoint_1(self);
    anctrl = baanim_getAnimCtrlPtr(self);
    _badata_entrypoint_6(self, &anim_id, &duration, &start, &end);
    anctrl_reset(anctrl);
    anctrl_setIndex(anctrl, anim_id);
    anctrl_setDuration(anctrl, duration);
    if (start == end) {
        anctrl_setStart(anctrl, start);
        anctrl_setSubrange(anctrl, start, end);
        anctrl_setPlaybackType(anctrl, 1);
    } else {
        anctrl_setSubrange(anctrl, start, end);
        anctrl_setPlaybackType(anctrl, 4);
    }
    anctrl_start(anctrl);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
    func_800961AC(self, 6);
    func_800A0180(self);
    func_800A4DFC(self, 5);
    func_80098B4C(self, 0);
    func_80092880(self, 0);
    self->unk190.droneSubstate = 0;
    func_80800000_bsdronefalldie(self, 1);
}

void bsdronefalldie_entrypoint_2(PlayerState *self) {
    if (func_8009E6EC(self) != 0x91) {
        func_80099AA8(self);
    }
}

void bsdronefalldie_entrypoint_3(PlayerState *self) {
    if (self->unk190.droneSubstate != 1) {
        return;
    }
    if (!func_800FCCD4(_badata_entrypoint_16())) {
        func_80800000_bsdronefalldie(self, 2);
    }
}
