#include "../../../../port/generated/entrypoints.h"
#undef _basquash_entrypoint_0
#define basquash_entrypoint_0 basquash_entrypoint_0_shared
#undef _basquash_entrypoint_1
#define basquash_entrypoint_1 basquash_entrypoint_1_shared
#undef _basquash_entrypoint_2
#define basquash_entrypoint_2 basquash_entrypoint_2_shared
#undef _basquash_entrypoint_3
#define basquash_entrypoint_3 basquash_entrypoint_3_shared
#undef _basquash_entrypoint_4
#define basquash_entrypoint_4 basquash_entrypoint_4_shared

#include "../../../include/ba/squash.h"
#include "../../../include/ba/physics.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core1/1E2B200.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EBA250.h"
#include "../../../include/core2/1ECA640.h"

extern s32 D_808006B0_basquash[];
extern s32 D_808006C4_basquash[][3];

#define BASQUASH_STAGE_DURATION 0.56666666f

static BaSquash *basquash_get(PlayerState *self) {
    return self->squash;
}

s32 basquash_entrypoint_0(void) {
    return sizeof(BaSquash);
}

void func_80800008_basquash(PlayerState *self, s32 state) {
    switch (state) {
        case 1:
            basquash_get(self)->timer = 0.0f;
            basquash_get(self)->amount = 0.0f;
            func_8009ADF0(self, 0xA, 0);
            break;

        case 2:
            basquash_get(self)->stage = 0;
            basquash_get(self)->timer = 5.0f;
            basquash_get(self)->amount = 1.0f;
            func_8009ADF0(self, 0xA, 1);
            break;

        case 3:
            basquash_get(self)->timer = 1.7f;
            break;

        default:
            break;
    }
    basquash_get(self)->state = state;
}

void basquash_entrypoint_1(PlayerState *self) {}

void func_80800140_basquash(PlayerState *self) {
    s32 stage = basquash_get(self)->timer / BASQUASH_STAGE_DURATION;
    f32 stage_time;
    f32 wobble;

    if (stage != basquash_get(self)->stage) {
        func_8009D454(self, func_8009D454(self, 0, D_808006B0_basquash) & 0xFF, D_808006C4_basquash[stage]);
    }
    basquash_get(self)->stage = stage;
    stage_time = ml_remainder_f(basquash_get(self)->timer, BASQUASH_STAGE_DURATION);
    wobble = func_80013970(func_800F0F9C(stage_time, 0.15f) * 360.0f);
    basquash_get(self)->amount = wobble * ml_map_f(stage_time, 0.0f, BASQUASH_STAGE_DURATION, 0.0f, 0.6f) + stage / 3.0f;
}

void func_80800260_basquash(PlayerState *self) {
    Unkfunc_800E0960_1 *model = func_80092AD8(self);
    f32 squash_scale;
    f32 stretch_scale;
    s32 is_banjo_model = FALSE;
    s32 is_kazooie_model = FALSE;
    s32 is_mumbo_model = FALSE;

    func_800E0AF0(model, 1.0f);
    squash_scale = ml_max_f(ml_mapRange_f(basquash_get(self)->amount, 0.0f, 1.0f, 1.0f, 0.08f), 0.08f);
    stretch_scale = 1.0f / squash_scale;
    switch (func_80092B80(self)) {
        case 0x607:
        case 0x608:
        case 0x61F:
            is_banjo_model = TRUE;
            break;

        case 0x61C:
        case 0x83A:
            is_kazooie_model = TRUE;
            break;

        case 0x60C:
            is_mumbo_model = TRUE;
            break;

        default:
            break;
    }
    switch (basquash_get(self)->direction) {
        case 1:
            if (is_mumbo_model) {
                func_800E0B8C(model, 0x43, 1.0f, 1.0f, squash_scale, 1.0f);
            } else if (is_kazooie_model) {
                func_800E0B8C(model, 0x6B, 1.0f, 1.0f, squash_scale, 1.0f);
            } else {
                func_800E0B8C(model, 1, 1.0f, 1.0f, squash_scale, 1.0f);
                func_800E0B8C(model, 0x1C, 1.0f, 1.0f, stretch_scale, 1.0f);
                func_800E0B8C(model, 0xE, 1.0f, 1.0f, stretch_scale, 1.0f);
            }
            break;

        case 2:
            func_800E0B8C(model, 3, 1.0f, squash_scale, 1.0f, 1.0f);
            if (is_banjo_model || is_kazooie_model) {
                func_800E0B8C(model, 0xA, 1.0f, stretch_scale, squash_scale, 1.0f);
                func_800E0B8C(model, 0x18, 1.0f, stretch_scale, squash_scale, 1.0f);
                func_800E0B8C(model, 0xE, 1.0f, stretch_scale, squash_scale, 1.0f);
                func_800E0B8C(model, 0x1C, 1.0f, stretch_scale, squash_scale, 1.0f);
            }
            break;

        default:
            break;
    }
}

void basquash_entrypoint_2(PlayerState *self) {
    basquash_get(self)->direction = 0;
    basquash_get(self)->state = 0;
    func_80800008_basquash(self, 1);
}

void basquash_entrypoint_3(PlayerState *self, s8 direction) {
    basquash_get(self)->direction = direction;
    func_80800008_basquash(self, 2);
}

void basquash_entrypoint_4(PlayerState *self) {
    timer_reachedZero(&basquash_get(self)->timer);
    switch (basquash_get(self)->state) {
        case 2:
            func_80800260_basquash(self);
            if (basquash_get(self)->timer == 0.0f) {
                func_80800008_basquash(self, 3);
            }
            break;

        case 3:
            func_80800140_basquash(self);
            func_80800260_basquash(self);
            if (basquash_get(self)->timer == 0.0f) {
                func_80800008_basquash(self, 1);
            }
            break;

        default:
            break;
    }
}
