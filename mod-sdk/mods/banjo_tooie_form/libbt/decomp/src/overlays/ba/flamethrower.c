#include "../../../../port/generated/entrypoints.h"
#undef _baflamethrower_entrypoint_0
#define baflamethrower_entrypoint_0 baflamethrower_entrypoint_0_shared
#undef _baflamethrower_entrypoint_1
#define baflamethrower_entrypoint_1 baflamethrower_entrypoint_1_shared
#undef _baflamethrower_entrypoint_2
#define baflamethrower_entrypoint_2 baflamethrower_entrypoint_2_shared
#undef _baflamethrower_entrypoint_3
#define baflamethrower_entrypoint_3 baflamethrower_entrypoint_3_shared
#undef _baflamethrower_entrypoint_4
#define baflamethrower_entrypoint_4 baflamethrower_entrypoint_4_shared
#undef _baflamethrower_entrypoint_5
#define baflamethrower_entrypoint_5 baflamethrower_entrypoint_5_shared

#include "../../../include/ba/flamethrower.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/ba/flameline.h"

static BaFlamethrower *baflamethrower_get(PlayerState *self) {
    return self->flamethrower;
}

s32 baflamethrower_entrypoint_0(void) {
    return sizeof(BaFlamethrower);
}

void func_80800008_baflamethrower(PlayerState *self) {
    f32 origin[3];
    f32 direction[3];

    baflamethrower_get(self)->getNozzle(self, origin, direction);
    _baflameline_entrypoint_4(self, origin);
    _baflameline_entrypoint_5(self, direction);
    _baflameline_entrypoint_6(self, baflamethrower_get(self)->length);
    baflamethrower_get(self)->length = func_800F15F8(baflamethrower_get(self)->length, baflamethrower_get(self)->targetLength, 20.0f);
}

void func_80800088_baflamethrower(PlayerState *self, u8 state) {
    u8 current_state = baflamethrower_get(self)->state;

    if ((current_state == 1 || current_state == 3) && state == 3) {
        return;
    }
    baflamethrower_get(self)->state = state;
    switch (state) {
        case 1:
            baflamethrower_get(self)->targetLength = 0.0f;
            baflamethrower_get(self)->length = baflamethrower_get(self)->targetLength;
            func_80800008_baflamethrower(self);
            break;

        case 2:
            baflamethrower_get(self)->length = 150.0f;
            baflamethrower_get(self)->targetLength = 300.0f;
            func_80800008_baflamethrower(self);
            break;

        case 3:
            baflamethrower_get(self)->targetLength = 150.0f;
            _baflameline_entrypoint_1(self);
            break;

        default:
            break;
    }
}

void baflamethrower_entrypoint_1(PlayerState *self) {
    func_80800088_baflamethrower(self, 0);
    _baflameline_entrypoint_2(self);
}

void baflamethrower_entrypoint_2(PlayerState *self, BaFlamethrowerNozzleFn get_nozzle) {
    _baflameline_entrypoint_3(self);
    baflamethrower_get(self)->getNozzle = get_nozzle;
    baflamethrower_get(self)->state = 0;
    func_80800088_baflamethrower(self, 1);
}

void baflamethrower_entrypoint_3(PlayerState *self) {
    func_80800088_baflamethrower(self, 2);
}

void baflamethrower_entrypoint_4(PlayerState *self) {
    func_80800088_baflamethrower(self, 3);
}

void baflamethrower_entrypoint_5(PlayerState *self) {
    switch (baflamethrower_get(self)->state) {
        case 2:
            func_80800008_baflamethrower(self);
            break;

        case 3:
            func_80800008_baflamethrower(self);
            if (baflamethrower_get(self)->targetLength == baflamethrower_get(self)->length) {
                func_80800088_baflamethrower(self, 1);
            }
            break;

        default:
            break;
    }
    _baflameline_entrypoint_7(self);
}
