#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronewaitbabykaz_entrypoint_0
#define bsdronewaitbabykaz_entrypoint_0 bsdronewaitbabykaz_entrypoint_0_shared
#undef _bsdronewaitbabykaz_entrypoint_1
#define bsdronewaitbabykaz_entrypoint_1 bsdronewaitbabykaz_entrypoint_1_shared
#undef _bsdronewaitbabykaz_entrypoint_2
#define bsdronewaitbabykaz_entrypoint_2 bsdronewaitbabykaz_entrypoint_2_shared
#undef _bsdronewaitbabykaz_entrypoint_3
#define bsdronewaitbabykaz_entrypoint_3 bsdronewaitbabykaz_entrypoint_3_shared

#include "../../../../include/bs/drone/waitbabykaz.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/bs/state.h"
#include "../../../../include/core2/1E72EA0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1ECE0B0.h"
#include "../../../../include/physicstypes.h"
#include "../../../../include/pl/su.h"
#include "../../../../include/transformations.h"

void bsdronewaitbabykaz_entrypoint_0(PlayerState *self) {}

void bsdronewaitbabykaz_entrypoint_1(PlayerState *self) {
    enum asset_e anim_id;
    f32 duration;

    _badata_entrypoint_3(self, &anim_id, &duration);
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_2_NORMAL);
}

void bsdronewaitbabykaz_entrypoint_2(PlayerState *self) {
    s32 clockwork_index;

    switch (func_8009E6EC(self)) {
        case 0x20:
        case 0x21:
        case 0x24:
        case 0x2D:
        case 0x2E:
        case 0x2F:
        case 0x4E:
        case 0x51:
        case 0x52:
        case 0x59:
        case 0x5A:
        case 0x5B:
        case 0x5C:
            func_80099B94(self);
            clockwork_index = _character_findCharOfTransform(TRANSFORM_11_CLOCKWORK);
            if (clockwork_index != -1) {
                func_800F7B9C(clockwork_index, 0x87);
            }
            func_8009E830(self, 2);
            break;

        default:
            func_80099B94(self);
            break;
    }
}

void bsdronewaitbabykaz_entrypoint_3(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;

    if (_character_findCharOfTransform(TRANSFORM_11_CLOCKWORK) == -1) {
        next_state = _badata_entrypoint_34(self);
    }
    bs_setState(self, next_state);
}
