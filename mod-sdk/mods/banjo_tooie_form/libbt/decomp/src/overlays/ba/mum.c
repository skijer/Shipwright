#include "../../../../port/generated/entrypoints.h"
#undef _bamum_entrypoint_0
#define bamum_entrypoint_0 bamum_entrypoint_0_shared
#undef _bamum_entrypoint_1
#define bamum_entrypoint_1 bamum_entrypoint_1_shared
#undef _bamum_entrypoint_2
#define bamum_entrypoint_2 bamum_entrypoint_2_shared
#undef _bamum_entrypoint_3
#define bamum_entrypoint_3 bamum_entrypoint_3_shared
#undef _bamum_entrypoint_4
#define bamum_entrypoint_4 bamum_entrypoint_4_shared
#undef _bamum_entrypoint_5
#define bamum_entrypoint_5 bamum_entrypoint_5_shared

#include "../../../include/common.h"
#include "../../../include/ba/physics.h"
#include "../../../include/bs.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E8F430.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECB0F0.h"
#include "../../../include/ba/mum.h"

extern s32 D_80800280_bamum[];

void func_80092C6C(PlayerState *self, f32 position[3]);

static BaMum *bamum_get(PlayerState *self) {
    return self->mum;
}

s32 bamum_entrypoint_0(void) {
    return sizeof(BaMum);
}

void func_80800008_bamum(PlayerState *self) {
    bamum_get(self)->glowIntensity = 0.0f;
}

void func_80800018_bamum(PlayerState *self) {
    unkStruct800BA198 *emitter = func_800B5BE4(0xD);
    f32 player_position[3];
    f32 model_position[3];
    f32 model_offset[3];
    f32 wand_base[3];
    f32 wand_tip[3];
    f32 rotation[2];
    f32 zero_offset[3];
    f32 spawn_position[3];

    if (bamum_get(self)->glowIntensity == 0.0f) {
        return;
    }
    player_getCoords(self, player_position);
    func_8009C15C(self, model_position);
    ml_getdiff_vec3f(model_offset, player_position, model_position);
    func_80092C6C(self, wand_base);
    func_80092C48(self, wand_tip);
    ml_vec3f_add(wand_base, model_offset);
    ml_vec3f_add(wand_tip, model_offset);
    ml_getdiff_vec3f(model_offset, wand_tip, wand_base);
    func_800F1A88(model_offset, rotation);
    rotation[0] = -rotation[0];
    ml_vec3f_clear(zero_offset);
    ml_vec3f_sum(spawn_position, wand_tip, zero_offset);
    func_800BA994((unkStruct800BA198 *)emitter, (s32)(rotation[0] - 20.0f), (s32)(rotation[1] - 40.0f), 0x190, (s32)(rotation[0] + 20.0f), (s32)(rotation[1] + 40.0f), 0x190);
    func_800BABB8(emitter, spawn_position, NULL, 1.0f, D_80800280_bamum);
    func_800BA22C((void *)(uintptr_t)emitter, (bamum_get(self)->glowIntensity * 3.0f) + 0.5f);
}

void bamum_entrypoint_1(PlayerState *self) {}

void bamum_entrypoint_2(PlayerState *self) {
    func_80800008_bamum(self);
    func_8009ADF0(self, 5, 0);
}

void bamum_entrypoint_3(PlayerState *self) {
    func_80800018_bamum(self);
}

void bamum_entrypoint_4(PlayerState *self, s32 is_casting) {
    if (!is_casting) {
        func_8009ADF0(self, 5, 0);
        return;
    }
    func_8009ADF0(self, 5, 1);
    func_80800008_bamum(self);
}

void bamum_entrypoint_5(PlayerState *self, f32 glow_intensity) {
    bamum_get(self)->glowIntensity = glow_intensity;
}
