#include "../../../../port/generated/entrypoints.h"
#undef _bapackctrl_entrypoint_0
#define bapackctrl_entrypoint_0 bapackctrl_entrypoint_0_shared
#undef _bapackctrl_entrypoint_1
#define bapackctrl_entrypoint_1 bapackctrl_entrypoint_1_shared
#undef _bapackctrl_entrypoint_2
#define bapackctrl_entrypoint_2 bapackctrl_entrypoint_2_shared
#undef _bapackctrl_entrypoint_3
#define bapackctrl_entrypoint_3 bapackctrl_entrypoint_3_shared
#undef _bapackctrl_entrypoint_4
#define bapackctrl_entrypoint_4 bapackctrl_entrypoint_4_shared
#undef _bapackctrl_entrypoint_5
#define bapackctrl_entrypoint_5 bapackctrl_entrypoint_5_shared

#include "../../../include/ba/packctrl.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1EC8070.h"

void func_80098480(PlayerState *self, s32 arg1, s32 arg2);
void func_80098494(PlayerState *self, f32 arg1, f32 arg2, f32 arg3, f32 arg4);
void func_800984CC(PlayerState *self, f32 offset[3]);
void func_800984F0(PlayerState *self, f32 scale[3]);

static BaPackCtrl *bapackctrl_get(PlayerState *self) {
    return self->packctrl;
}

s32 bapackctrl_entrypoint_0(void) {
    return sizeof(BaPackCtrl);
}

void func_80800008_bapackctrl(PlayerState *self) {
    f32 scale[3];

    if (bapackctrl_entrypoint_1(self)) {
        ml_vec3f_assign_value(scale, 1.7f, 1.7f, 2.6f);
    } else {
        ml_vec3f_assign_value(scale, 1.0f, 1.0f, 1.0f);
    }
    func_800984F0(self, scale);
}

s32 bapackctrl_entrypoint_1(PlayerState *self) {
    return func_8009EA58();
}

void bapackctrl_entrypoint_2(PlayerState *self) {
    bapackctrl_entrypoint_5(self, 0);
}

void bapackctrl_entrypoint_3(PlayerState *self) {
    BaPackCtrl *packctrl = bapackctrl_get(self);

    packctrl->unk8 = packctrl->unkC;
    packctrl->unk4 = packctrl->unkC;
    packctrl->unk0 = packctrl->unkC;
    ml_vec3f_clear(packctrl->offset);
    func_80800008_bapackctrl(self);
    packctrl->type = 0;
    bapackctrl_entrypoint_5(self, 1);
}

void bapackctrl_entrypoint_4(PlayerState *self, s32 type) {
    func_8009EADC(type);
    func_80800008_bapackctrl(self);
}

static void bapackctrl_setDimensions(BaPackCtrl *packctrl, f32 arg0, f32 arg1, f32 arg2, f32 arg3) {
    packctrl->unk0 = arg0;
    packctrl->unk4 = arg1;
    packctrl->unk8 = arg2;
    packctrl->unkC = arg3;
}

void bapackctrl_entrypoint_5(PlayerState *self, s32 type) {
    BaPackCtrl *packctrl = bapackctrl_get(self);

    packctrl->type = type;
    switch (type) {
        case 0:
        case 1:
            func_80098480(self, 0, 0);
            break;

        case 2:
            func_80098480(self, 1, 0);
            bapackctrl_setDimensions(packctrl, 80.0f, 13.0f, 50.0f, 40.0f);
            break;

        case 3:
            func_80098480(self, 1, 1);
            bapackctrl_setDimensions(packctrl, 80.0f, 13.0f, 50.0f, 40.0f);
            ml_vec3f_assign_value(packctrl->offset, 0.0f, -0.2f, -0.4f);
            break;

        case 4:
            func_80098480(self, 1, 1);
            bapackctrl_setDimensions(packctrl, 50.0f, 13.0f, 50.0f, 40.0f);
            ml_vec3f_assign_value(packctrl->offset, 0.0f, -0.2f, -0.4f);
            break;

        case 5:
            func_80098480(self, 1, 1);
            bapackctrl_setDimensions(packctrl, 0.0f, 0.0f, 0.0f, 0.0f);
            ml_vec3f_clear(packctrl->offset);
            break;

        default:
            break;
    }
    func_80098494(self, packctrl->unk0, packctrl->unk4, packctrl->unk8, packctrl->unkC);
    func_800984CC(self, packctrl->offset);
}
