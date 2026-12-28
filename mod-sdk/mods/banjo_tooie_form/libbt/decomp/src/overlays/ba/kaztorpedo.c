#include "../../../../port/generated/entrypoints.h"
#undef _bakaztorpedo_entrypoint_0
#define bakaztorpedo_entrypoint_0 bakaztorpedo_entrypoint_0_shared
#undef _bakaztorpedo_entrypoint_1
#define bakaztorpedo_entrypoint_1 bakaztorpedo_entrypoint_1_shared
#undef _bakaztorpedo_entrypoint_2
#define bakaztorpedo_entrypoint_2 bakaztorpedo_entrypoint_2_shared
#undef _bakaztorpedo_entrypoint_3
#define bakaztorpedo_entrypoint_3 bakaztorpedo_entrypoint_3_shared
#undef _bakaztorpedo_entrypoint_4
#define bakaztorpedo_entrypoint_4 bakaztorpedo_entrypoint_4_shared
#undef _bakaztorpedo_entrypoint_5
#define bakaztorpedo_entrypoint_5 bakaztorpedo_entrypoint_5_shared
#undef _bakaztorpedo_entrypoint_6
#define bakaztorpedo_entrypoint_6 bakaztorpedo_entrypoint_6_shared
#undef _bakaztorpedo_entrypoint_7
#define bakaztorpedo_entrypoint_7 bakaztorpedo_entrypoint_7_shared
#undef _bakaztorpedo_entrypoint_8
#define bakaztorpedo_entrypoint_8 bakaztorpedo_entrypoint_8_shared

#include "../../../include/common.h"
#include "../../../include/ba/kaztorpedo.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E9A960.h"
#include "../../../include/core2/1EA1DA0.h"
#include "../../../include/core2/1EABAC0.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EBA250.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1ED4E30.h"

extern s32 D_80800420_bakaztorpedo[];

static BaKazTorpedo *bakaztorpedo_get(PlayerState *self) {
    return self->kaztorpedo;
}

s32 bakaztorpedo_entrypoint_0(void) {
    return sizeof(BaKazTorpedo);
}

f32 bakaztorpedo_entrypoint_1(PlayerState *self) {
    return bakaztorpedo_get(self)->airTimer;
}

void bakaztorpedo_entrypoint_2(PlayerState *self) {
    func_8009EA08(bakaztorpedo_get(self)->airTimer);
    func_800C2FDC(bakaztorpedo_get(self)->sfxHandle);
}

void bakaztorpedo_entrypoint_3(PlayerState *self) {
    bakaztorpedo_get(self)->airTimer = 20.0f;
}

void bakaztorpedo_entrypoint_4(PlayerState *self) {
    BaKazTorpedo *torpedo = bakaztorpedo_get(self);

    torpedo->unk8 = 0.0f;
    torpedo->unk4 = torpedo->unk8;
    torpedo->unk0 = torpedo->unk8;
    torpedo->airTimer = func_8009EA88();
    torpedo->airDrainType = 1;
    torpedo->spinSpeed = 0.0f;
    torpedo->spinAngle = torpedo->spinSpeed;
    torpedo->sfxHandle = func_8009D454(self, 0, D_80800420_bakaztorpedo);
}

void bakaztorpedo_entrypoint_5(PlayerState *self, f32 arg1, f32 arg2) {
    bakaztorpedo_get(self)->unk4 = arg1;
    bakaztorpedo_get(self)->unk8 = arg2;
}

void bakaztorpedo_entrypoint_6(PlayerState *self, s8 air_drain_type) {
    bakaztorpedo_get(self)->airDrainType = air_drain_type;
}

void bakaztorpedo_entrypoint_7(PlayerState *self, f32 spin_speed) {
    bakaztorpedo_get(self)->spinSpeed = spin_speed;
}

static f32 bakaztorpedo_getAirDrainRate(u8 air_drain_type) {
    switch (air_drain_type) {
        case 2:
        case 3:
            return 1.0f;

        case 4:
            return 3.0f;

        default:
            return 0.0f;
    }
}

void bakaztorpedo_entrypoint_8(PlayerState *self) {
    f32 delta = time_getDelta();
    f32 drain_rate = bakaztorpedo_getAirDrainRate(bakaztorpedo_get(self)->airDrainType);
    f32 previous_air = bakaztorpedo_get(self)->airTimer;
    s32 is_paused = func_8008E124(self);
    s32 is_cutscene = func_800C954C();
    s32 is_frozen = func_800F8004(self->unk184);
    s32 displayed_air;
    Unkfunc_800E0960_1 *model;
    f32 position[3];
    f32 pitch;

    if (!is_paused && !is_cutscene && !is_frozen) {
        ml_timer_update(&bakaztorpedo_get(self)->airTimer, delta * drain_rate);
    }
    if (previous_air > 0.1f && bakaztorpedo_get(self)->airTimer <= 0.1f) {
        func_800FC660(0x19);
    }
    if (bakaztorpedo_get(self)->airTimer > 0.0f) {
        displayed_air = ml_map_f(bakaztorpedo_get(self)->airTimer, 0.0f, 20.0f, 1.0f, 20.99f);
    } else {
        displayed_air = 0;
    }
    func_800D2498(0xCB, displayed_air, 0);
    bakaztorpedo_get(self)->spinAngle = ml_normalizeAngle_f(bakaztorpedo_get(self)->spinAngle + bakaztorpedo_get(self)->spinSpeed * delta);
    model = func_80092AD8(self);
    func_800E0AF0(model, 1.0f);
    func_800E0AFC(model, 0x5D, 1.0f, 0.0f, 0.0f, bakaztorpedo_get(self)->spinAngle);
    if (player_inWater(self)) {
        player_getCoords(self, position);
        pitch = ml_map_f(bakaztorpedo_get(self)->spinSpeed, 300.0f, 1200.0f, 0.7f, 1.5f);
        // func_800C35E8 is declared with an s32 position parameter; it reads a vec3 from it.
        func_800C35E8(bakaztorpedo_get(self)->sfxHandle, position);
        func_800C31DC(bakaztorpedo_get(self)->sfxHandle, pitch);
        func_800C3BDC(bakaztorpedo_get(self)->sfxHandle);
    }
    bakaztorpedo_get(self)->unk0 = func_800F15F8(bakaztorpedo_get(self)->unk0, bakaztorpedo_get(self)->unk4, delta * 100.0f);
    func_800E0AFC(model, 0x6C, 1.0f, bakaztorpedo_get(self)->unk0, 0.0f, 0.0f);
    func_800E0AFC(model, 0x6C, 1.0f, 0.0f, bakaztorpedo_get(self)->unk8, 0.0f);
}
