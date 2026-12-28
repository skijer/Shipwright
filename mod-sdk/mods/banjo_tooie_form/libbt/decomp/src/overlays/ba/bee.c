#include "../../../../port/generated/entrypoints.h"
#undef _babee_entrypoint_0
#define babee_entrypoint_0 babee_entrypoint_0_shared
#define babee_entrypoint_1 babee_entrypoint_1_shared
#undef _babee_entrypoint_2
#define babee_entrypoint_2 babee_entrypoint_2_shared
#undef _babee_entrypoint_3
#define babee_entrypoint_3 babee_entrypoint_3_shared
#undef _babee_entrypoint_4
#define babee_entrypoint_4 babee_entrypoint_4_shared
#undef _babee_entrypoint_5
#define babee_entrypoint_5 babee_entrypoint_5_shared
#undef _babee_entrypoint_6
#define babee_entrypoint_6 babee_entrypoint_6_shared
#undef _babee_entrypoint_7
#define babee_entrypoint_7 babee_entrypoint_7_shared
#undef _babee_entrypoint_8
#define babee_entrypoint_8 babee_entrypoint_8_shared

#include "../../../include/common.h"

#include "../../../include/ba/bee.h"
#include "../../../include/ba/yaw.h"

#include "../../../include/ch/stinger.h"

#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1ECD170.h"

extern u32 D_80800390_babee[];
extern u32 D_808003BC_babee[];

s32 babee_entrypoint_0(void) {
    return sizeof(BaBee);
}

void func_80800008_babee(f32 arg0[3], f32 arg1[3], f32 arg2) {
    f32 sp24[3];
    func_800EFA98(sp24, arg1, arg2);
    ml_vec3f_add(sp24, arg0);
    func_800BBCB8(sp24, NULL, 1.0f, 1, &D_80800390_babee);
}

void babee_entrypoint_1(s32 arg0) {
    f32 sp5C[3];
    f32 sp50[3];
    f32 sp44[3];
    s32 sp40;
    s32 sp3C;
    PlayerState *self;
    BaBee *bee;
    f32 sp30;
    
    self = character_getPlayerState(arg0);
    bee = self->bee;
    sp3C = func_80092CDC(self, sp50, 4);
    sp40 = func_80092EB0(self);
    if (sp3C && sp40) {
        sp30 = (player_isStable(self)) ? 0.0f : -func_8009BFCC(self);
        func_800F3BD0(self, 0x5, sp5C);
        func_800EEC30(sp44, sp30, yaw_get(self), bee->unk0[bee->index].unk0);
        func_80800008_babee(sp50, sp44, 0.0f);
    } else {
        _baeggfire_entrypoint_3(self, sp5C, sp44);
        ml_vec3f_set_length(sp44, 100.0f);
        ml_vec3f_sum(sp50, sp5C, sp44);
        ml_vec3f_set_length(sp44, bee->unk0[bee->index].unk0);
        _baeggcursor_entrypoint_8(self);
        func_80800008_babee(sp50, sp44, 80.0f);
    }
    _chstinger_entrypoint_0(sp50, sp5C, sp44, bee->unk0[bee->index].unk8, arg0);
}

void babee_entrypoint_2(PlayerState *self) {
    BaBee *bee = self->bee;
    f32 sp20[3];

    if (!(0.0f < bee->cooldown)) {
        bee->cooldown += bee->unk0[bee->index].cooldown_time;
        player_getCoords(self, sp20);
        func_8010D930(0xB, -1, sp20, &D_808003BC_babee);
        _chbaddiesetup_entrypoint_1(_babee_entrypoint_1, self->unk184);
    }
}

void babee_entrypoint_3(PlayerState *self) {}

void babee_entrypoint_4(PlayerState *self) {
    BaBee *bee = self->bee;
    bee->index = 0;
    bee->cooldown = 0.0f;
    bee->unk0[0].unk8 = 3000.0f;
    bee->unk0[0].cooldown_time = 0.5f;
    bee->unk0[0].unk0 = 1500.0f;
}

void babee_entrypoint_5(PlayerState *self) {
    BaBee *bee = self->bee;
    bee->index--;
}
void babee_entrypoint_6(PlayerState *self) {
    BaBee *bee = self->bee;
    bee->index++;
}

void babee_entrypoint_7(PlayerState *self, f32 arg1, f32 cooldown, f32 arg3) {
    BaBee *bee = self->bee;
    bee->unk0[bee->index].unk0 = arg1;
    bee->unk0[bee->index].cooldown_time = cooldown;
    bee->unk0[bee->index].unk8 = arg3;
}

void babee_entrypoint_8(PlayerState *self) {
    BaBee *bee = self->bee;
    if (0.0f < bee->cooldown) {
        bee->cooldown -= time_getDelta();
    }
}
