#include "../../../../port/generated/entrypoints.h"
#undef _baflameline_entrypoint_0
#define baflameline_entrypoint_0 baflameline_entrypoint_0_shared
#undef _baflameline_entrypoint_1
#define baflameline_entrypoint_1 baflameline_entrypoint_1_shared
#undef _baflameline_entrypoint_2
#define baflameline_entrypoint_2 baflameline_entrypoint_2_shared
#undef _baflameline_entrypoint_3
#define baflameline_entrypoint_3 baflameline_entrypoint_3_shared
#undef _baflameline_entrypoint_4
#define baflameline_entrypoint_4 baflameline_entrypoint_4_shared
#undef _baflameline_entrypoint_5
#define baflameline_entrypoint_5 baflameline_entrypoint_5_shared
#undef _baflameline_entrypoint_6
#define baflameline_entrypoint_6 baflameline_entrypoint_6_shared
#undef _baflameline_entrypoint_7
#define baflameline_entrypoint_7 baflameline_entrypoint_7_shared

#include "../../../include/ba/flameline.h"
#include "../../../include/bs.h"
#include "../../../include/core1/1E29B60.h"
#include "../../../include/core2/1E8DFA0.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1E97EF0.h"
#include "../../../include/core2/1E9A960.h"
#include "../../../include/core2/1EA1DA0.h"
#include "../../../include/core2/1EB5980.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1EC9740.h"
#include "../../../include/core2/1ECA640.h"

extern s32 D_808006F0_baflameline[];
extern s32 D_80800738_baflameline[];
extern s32 D_80800784_baflameline[];
extern u32 D_80800798_baflameline[][3];

void func_8008EEC4(PlayerState *self, f32 position[3], f32 radius, s32 arg3);

static BaFlameLine *baflameline_get(PlayerState *self) {
    return self->flameline;
}

static void baflameline_getTip(PlayerState *self, f32 tip[3]) {
    ml_getScaledVec3f(tip, baflameline_get(self)->direction, baflameline_get(self)->length);
    ml_vec3f_add(tip, baflameline_get(self)->origin);
}

s32 baflameline_entrypoint_0(void) {
    return sizeof(BaFlameLine);
}

void baflameline_entrypoint_1(PlayerState *self) {
    BaFlameLine *flameline = baflameline_get(self);
    unkStruct800BA198 *emitter = func_800B53A4(0xE);
    f32 tip[3];
    f32 position[3];
    s32 i;

    ml_getScaledVec3f(tip, flameline->direction, flameline->length);
    ml_vec3f_add(tip, baflameline_get(self)->origin);
    for (i = 0; i < 7; i++) {
        func_800EFE50(position, baflameline_get(self)->origin, tip, ml_map_f((i + 0.5f) / 7.0f, 0.0f, 1.0f, 0.2f, 1.0f));
        func_800BA77C(emitter, 0, 0, (s32)rand_fBounded(0.0f, 359.0f));
        func_800BABB8(emitter, position, NULL, 1.0f, D_808006F0_baflameline);
    }
}

void func_80800184_baflameline(PlayerState *self, f32 position[3]) {
    f32 velocity[3];
    s16 x;
    s16 y;
    s16 z;

    ml_getScaledVec3f(velocity, baflameline_get(self)->direction, baflameline_get(self)->length / 0.3f);
    velocity[1] -= (baflameline_get(self)->length / 0.3f) * 0.1f;
    func_800BA77C(baflameline_get(self)->particleEmitter, 0, 0, (s32)rand_fBounded(0.0f, 359.0f));
    x = (s32)velocity[0];
    y = (s32)velocity[1];
    z = (s32)velocity[2];
    func_800BA930((unkStruct800BA198 *)baflameline_get(self)->particleEmitter, x, y, z, x, y, z);
    func_800BABB8(baflameline_get(self)->particleEmitter, position, NULL, 1.0f, D_80800738_baflameline);
}

void baflameline_entrypoint_2(PlayerState *self) {
    func_800C2FDC(baflameline_get(self)->sfxHandle);
    if (baflameline_get(self)->light != 0) {
        func_800C8B84(baflameline_get(self)->light);
        baflameline_get(self)->light = 0;
    }
    func_800B5450(baflameline_get(self)->particleEmitter);
}

void baflameline_entrypoint_3(PlayerState *self) {
    ml_vec3f_clear(baflameline_get(self)->origin);
    ml_vec3f_clear(baflameline_get(self)->direction);
    baflameline_get(self)->length = 1.0f;
    baflameline_get(self)->particleEmitter = func_800B53A4(0x28);
    func_800B5534(baflameline_get(self)->particleEmitter);
    if (func_800BF8E4() > 0) {
        baflameline_get(self)->light = func_800C8A98();
        func_800C8F64(baflameline_get(self)->light, 0xB);
        func_800C8FE0(baflameline_get(self)->light, 0);
    } else {
        baflameline_get(self)->light = 0;
    }
    baflameline_get(self)->sfxHandle = func_800C4350(0, NULL, (s16*)D_80800784_baflameline);
}

void baflameline_entrypoint_4(PlayerState *self, f32 origin[3]) {
    ml_vec3f_copy(baflameline_get(self)->origin, origin);
}

void baflameline_entrypoint_5(PlayerState *self, f32 direction[3]) {
    ml_vec3f_copy(baflameline_get(self)->direction, direction);
    ml_vec3f_normalizeMagnitude(baflameline_get(self)->direction);
}

void baflameline_entrypoint_6(PlayerState *self, f32 length) {
    baflameline_get(self)->length = length;
}

void baflameline_entrypoint_7(PlayerState *self) {
    f32 tip[3];
    f32 position[3];
    f32 light_radius;
    s32 i;

    if (baflameline_get(self)->length == 0.0f) {
        if (baflameline_get(self)->light != 0) {
            func_800C8FE0(baflameline_get(self)->light, 0);
        }
        return;
    }
    baflameline_getTip(self, tip);
    func_800C3058(baflameline_get(self)->sfxHandle, ml_map_f(baflameline_get(self)->length, 0.0f, 300.0f, 5000.0f, 32000.0f));
    // func_800C35E8 is declared with an s32 position parameter; it reads a vec3 from it.
    func_800C35E8(baflameline_get(self)->sfxHandle, tip);
    func_800C3BDC(baflameline_get(self)->sfxHandle);
    if (baflameline_get(self)->light != 0) {
        light_radius = baflameline_get(self)->length * 0.5f;
        func_800EFE50(position, baflameline_get(self)->origin, tip, 0.5f);
        func_800C8FE0(baflameline_get(self)->light, 1);
        func_800C8CB8(baflameline_get(self)->light, position);
        func_800C8E54(baflameline_get(self)->light, light_radius, baflameline_get(self)->length);
        func_800C8E84(baflameline_get(self)->light, D_80800798_baflameline[func_8001210C(1)]);
    }
    for (i = 0; i < 2; i++) {
        func_800EFE50(position, baflameline_get(self)->origin, tip, rand_fBounded(0.0f, 0.1f));
        func_80800184_baflameline(self, position);
        func_800EFE50(position, baflameline_get(self)->origin, tip, rand_fBounded(0.0f, 0.1f));
        func_80800184_baflameline(self, position);
    }
    for (i = 0; i < 3; i++) {
        func_800EFE50(position, baflameline_get(self)->origin, tip, (i + 0.5f) / 3.0f);
        func_8008EEC4(self, position, 45.0f, 0x26D);
    }
}
