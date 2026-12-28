#include "../../../../port/generated/entrypoints.h"
#undef _bapreload_entrypoint_0
#define bapreload_entrypoint_0 bapreload_entrypoint_0_shared
#undef _bapreload_entrypoint_1
#define bapreload_entrypoint_1 bapreload_entrypoint_1_shared

#include "../../../include/common.h"
#include "../../../include/ba/preload.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E82660.h"
#include "../../../include/core2/1EAD060.h"
#include "../../../include/core2/1EC3810.h"

extern u8 D_8012762C;

// Each transformation owns a 4-byte record: model id at +0, alternate model id at +2.
extern s16 D_808002A0_bapreload[];

extern BaPreloadModels D_808002F0_bapreload[];
extern BaPreloadModels D_80800300_bapreload[];
extern BaPreloadModels D_80800310_bapreload[];
extern BaPreloadModels D_80800320_bapreload[];

void func_80800000_bapreload(PlayerState *self, s32 transformation, s16 *model_id, s16 *extra_model_id) {
    BaPreloadModels *models;
    s32 index;

    switch (transformation) {
        case 1:
            models = D_808002F0_bapreload;
            break;

        case 6:
            models = D_80800310_bapreload;
            break;

        case 11:
            models = D_80800300_bapreload;
            break;

        case 12:
            models = D_80800320_bapreload;
            break;

        case 17:
            *model_id = 0x60E;
            *extra_model_id = 0;
            return;

        default:
            *model_id = 0x607;
            *extra_model_id = 0;
            return;
    }
    index = func_800EA068(0x20) ? func_800A940C(self->unk184) : self->unk184;
    *model_id = models[index].model;
    *extra_model_id = models[index].extraModel;
}

void bapreload_entrypoint_0(PlayerState *self, s32 transformation, s16 *model_id, s16 *extra_model_id) {
    if (func_800D3948()) {
        func_80800000_bapreload(self, transformation, model_id, extra_model_id);
        return;
    }
    if (transformation == 0xB) {
        *model_id = bs_getDragonKazooieState() ? 0x83A : 0x61C;
        *extra_model_id = 0;
        return;
    }
    *model_id = D_808002A0_bapreload[transformation * 2];
    *extra_model_id = 0;
    if (*model_id == 0) {
        *model_id = (D_8012762C == 0xD) ? 0 : 0x607;
    }
}

s16 bapreload_entrypoint_1(s32 transformation, s32 *is_dragon) {
    s16 model_id = D_808002A0_bapreload[transformation * 2 + 1];

    *is_dragon = FALSE;
    switch (transformation) {
        case 1:
        case 0xA:
            if (bs_getDragonKazooieState()) {
                *is_dragon = TRUE;
            }
            break;

        case 0xB:
            if (bs_getDragonKazooieState()) {
                model_id = 0x62E;
            }
            break;

        default:
            break;
    }
    return model_id;
}
