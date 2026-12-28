#include "../../../../port/generated/entrypoints.h"
#undef _baalarm_get_size
#define baalarm_get_size baalarm_get_size_shared
#undef _baalarm_free
#define baalarm_free baalarm_free_shared
#undef _baalarm_new
#define baalarm_new baalarm_new_shared
#undef _baalarm_entrypoint_3
#define baalarm_entrypoint_3 baalarm_entrypoint_3_shared

#include "../../../include/common.h"

#include "../../../include/ba/alarm.h"
#include "../../../include/ba/playerstate.h"

#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E9A960.h"
#include "../../../include/core2/1ECA640.h"

s32 baalarm_get_size(void) {
    return sizeof(BaAlarm);
}

void baalarm_free(PlayerState *self) {
    if (self->alarm->id) {
        func_800C2FDC(self->alarm->id);
    }
    self->alarm->id = 0;
}

void baalarm_new(PlayerState *self) {
    self->alarm->id = func_800C2E04();
    func_800C3418(self->alarm->id, 0);
    func_800C330C(self->alarm->id, 2);
    func_800C431C(self->alarm->id, 0);
    self->alarm->active = 1;
}

void baalarm_entrypoint_3(PlayerState *self, f32 arg1, f32 arg2) {
    f32 f20;
    f32 f22;
    f32 sp64[3];
    s32 s0;

    if (self->alarm->active == 0) {
        return;
    }

    player_getCoords(self, sp64);
    if (arg2 < 1.0f) {
        if (arg1 != arg2) {
            func_80800294_baalarm(self->alarm->id, 2);
            func_800C35E8(self->alarm->id, sp64);
            func_800C301C(self->alarm->id, 0x414);
            func_800C3058(self->alarm->id, 0x7FFF);
            func_800C3BDC(self->alarm->id);
        }
    } else {
        f20 = 5.0f;
        s0 = 0;
        while(0.0f < f20){
            if(f20 <= arg1 && arg2 < f20){
            func_800C35E8(self->alarm->id, sp64);
                func_800C301C(self->alarm->id, (s0) ? 0x41C: 0x438);
                func_800C3058(self->alarm->id, 0x7FFF);
                func_80800294_baalarm(self->alarm->id, 3);
                func_800C3BDC(self->alarm->id);
                break;
            }
            s0 ^= 1;
            f20 -= ml_map_f(f20, 0.0f, 5.0f, 0.1f, 0.25f);
        }
    }
}

void func_80800294_baalarm(u8 id, s32 arg1) {
    if (func_800C39A0(id) != arg1){
        func_800C3CE8(id);
        func_800C330C(id, arg1);
    }
}
