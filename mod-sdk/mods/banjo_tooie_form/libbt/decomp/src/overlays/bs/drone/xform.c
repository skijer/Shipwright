#include "../../../../../port/generated/entrypoints.h"
#define bsdronexform_entrypoint_0 bsdronexform_entrypoint_0_shared
#undef _bsdronexform_entrypoint_1
#define bsdronexform_entrypoint_1 bsdronexform_entrypoint_1_shared
#undef _bsdronexform_entrypoint_2
#define bsdronexform_entrypoint_2 bsdronexform_entrypoint_2_shared
#undef _bsdronexform_entrypoint_3
#define bsdronexform_entrypoint_3 bsdronexform_entrypoint_3_shared

#include "../../../../include/bs/drone/xform.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/dronemem.h"
#include "../../../../include/ba/flag.h"
#include "../../../../include/ba/physics.h"
#include "../../../../include/ba/roll.h"
#include "../../../../include/ba/timer.h"
#include "../../../../include/bs/state.h"
#include "../../../../include/core1/1E2B200.h"
#include "../../../../include/core2/1E691A0.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E76500.h"
#include "../../../../include/core2/1E76CC0.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E7D460.h"
#include "../../../../include/core2/1E8DFA0.h"
#include "../../../../include/core2/1E93440.h"
#include "../../../../include/core2/1EA3AA0.h"
#include "../../../../include/core2/1EAE6C0.h"
#include "../../../../include/core2/1EBAA10.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/core2/1ECE0B0.h"
#include "../../../../include/player.h"

extern s32 D_808011F0_bsdronexform[];
extern s32 D_8080121C_bsdronexform[];
extern s32 D_80801248_bsdronexform[];
extern s32 D_80801274_bsdronexform[];
extern s32 D_808012B8_bsdronexform[];
extern s32 D_808012D0_bsdronexform[];
extern s32 D_808012F0_bsdronexform[];
extern s32 D_80801334_bsdronexform[];
extern s32 D_8080134C_bsdronexform[];

// Assumes the drone memory was allocated by _badronemem_entrypoint_0 into PlayerState 0x18C.
static BsDroneXform* bsdronexform_getMem(PlayerState* self) {
    return self->unk18C.droneMemory;
}

void func_80800000_bsdronexform(PlayerState* self, unkStruct800BA198 *sprite, AssetId asset_id) {
    func_800BABB8(sprite, NULL, NULL, 1.0f, D_808011F0_bsdronexform);
    func_800BA3FC(sprite, asset_id);
}

void func_80800050_bsdronexform(PlayerState* self, unkStruct800BA198 *sprite, f32 sin_angle, f32 cos_angle) {
    s16 x;
    s16 z;
    f32 scale;

    x = (s16)(sin_angle * 30.0f);
    z = (s16)(cos_angle * 30.0f);
    func_800BA930((unkStruct800BA198*)sprite, x, 10, z, x, 10, z);
    scale = bsdronexform_getMem(self)->unk14;
    func_800BA7C4((unkStruct800BA198*)sprite, scale, scale);
}

void func_808000E4_bsdronexform(PlayerState* self) {
    f32 position[3];
    f32 phase;
    f32 sin_angle;
    f32 cos_angle;
    f32 orbit;
    f32 opposite_angle;

    activePlayer_getCoords(position);
    phase = bsdronexform_getMem(self)->unk8;
    orbit = func_800F0F9C(phase, 0.38f);
    sin_angle = ml_sin2f(360.0f * orbit);
    cos_angle = ml_cos2f();
    position[0] += sin_angle * bsdronexform_getMem(self)->unk18;
    position[1] += ml_mapNormal_f(func_800F0F9C(phase, 1.14f), 0.0f, 130.0f);
    position[2] += cos_angle * bsdronexform_getMem(self)->unk18;
    func_80800050_bsdronexform(self, bsdronexform_getMem(self)->unk4, sin_angle, cos_angle);
    func_800BA75C(bsdronexform_getMem(self)->unk4, position);
    func_800BA22C(bsdronexform_getMem(self)->unk4, 1);

    activePlayer_getCoords(position);
    opposite_angle = (1.0f - ml_remainder_f(orbit + 0.5f, 1.0f)) * 360.0f;
    position[0] -= func_80013970(opposite_angle) * bsdronexform_getMem(self)->unk18;
    position[1] += ml_mapNormal_f(func_800F0F9C(phase, 1.14f), 130.0f, 0.0f);
    position[2] -= func_800138D0(opposite_angle) * bsdronexform_getMem(self)->unk18;
    func_80800050_bsdronexform(self, bsdronexform_getMem(self)->unk0, sin_angle, cos_angle);
    func_800BA75C(bsdronexform_getMem(self)->unk0, position);
    func_800BA22C(bsdronexform_getMem(self)->unk0, 1);
}

void func_808002CC_bsdronexform(PlayerState* self) {
    func_800B5450(bsdronexform_getMem(self)->unk4);
    func_800B5450(bsdronexform_getMem(self)->unk0);
}

void func_80800304_bsdronexform(PlayerState* self) {
    bsdronexform_getMem(self)->unk0 = func_800B53A4(0x32);
    func_80800000_bsdronexform(self, bsdronexform_getMem(self)->unk0, 0x6F7);
    bsdronexform_getMem(self)->unk4 = func_800B53A4(0x32);
    func_80800000_bsdronexform(self, bsdronexform_getMem(self)->unk4, 0x6F8);
    bsdronexform_getMem(self)->unk10 = 0.0f;
    bsdronexform_getMem(self)->unk8 = 0.0f;
    bsdronexform_getMem(self)->unkC = 1.0f;
    bsdronexform_getMem(self)->unk18 = 55.0f;
    bsdronexform_getMem(self)->unk14 = 0.35f;
    bsdronexform_getMem(self)->unk1C = 0;
}

void func_808003BC_bsdronexform(PlayerState* self, f32 speed) {
    bsdronexform_getMem(self)->unkC = speed;
}

void func_808003CC_bsdronexform(PlayerState* self, f32 radius) {
    bsdronexform_getMem(self)->unk18 = radius;
}

void func_808003DC_bsdronexform(PlayerState* self, f32 scale) {
    bsdronexform_getMem(self)->unk14 = scale;
}

void func_808003EC_bsdronexform(PlayerState* self, f32* position) {
    unkStruct800BA198 *sprite;

    func_800BABB8(0, position, NULL, 1.0f, D_8080121C_bsdronexform);
    func_800BABB8(0, position, NULL, 1.0f, D_80801248_bsdronexform);
    sprite = func_800BABB8(0, position, NULL, 1.0f, D_80801274_bsdronexform);
    sprite = func_800BABB8(sprite, position, NULL, 1.0f, D_808012B8_bsdronexform);
    func_800BABB8(sprite, position, NULL, 1.0f, D_808012D0_bsdronexform);
    sprite = func_800BABB8(0, position, NULL, 1.0f, D_808012F0_bsdronexform);
    sprite = func_800BABB8(sprite, position, NULL, 1.0f, D_80801334_bsdronexform);
    func_800BABB8(sprite, position, NULL, 1.0f, D_8080134C_bsdronexform);
}

void func_8080051C_bsdronexform(PlayerState* self) {
    bsdronexform_getMem(self)->unk10 -= time_getDelta();
    while (bsdronexform_getMem(self)->unk10 < 0.0f) {
        func_808000E4_bsdronexform(self);
        bsdronexform_getMem(self)->unk8 += 0.017f * bsdronexform_getMem(self)->unkC;
        bsdronexform_getMem(self)->unk10 += 0.017f;
    }
}

void bsdronexform_entrypoint_0(s32 model, s32 player_id) {
    PlayerState* player;
    BsDroneXform* mem;
    f32 scales[3];
    s32 i;

    player = character_getPlayerState(player_id);
    mem = bsdronexform_getMem(player);
    for (i = 0; i < 3; i++) {
        f32 wave = func_800F1074(mem->unk20 + (((f32)i / 3.0f) * 0.5f), 0.5f);

        scales[i] = (wave * (mem->unk24 * mem->unk28)) + mem->unk24;
    }
    func_800DFF64(model, 3, scales);
}

void func_8080069C_bsdronexform(PlayerState* self) {
    func_8008C9D8(self, NULL);
}

void func_808006BC_bsdronexform(PlayerState* self) {
    bsdronexform_getMem(self)->unk20 = 0.0f;
    bsdronexform_getMem(self)->unk24 = 1.0f;
    bsdronexform_getMem(self)->unk28 = 0.0f;
    func_8008C9D8(self, _bsdronexform_entrypoint_0);
}

void func_80800704_bsdronexform(PlayerState* self, f32 amplitude) {
    bsdronexform_getMem(self)->unk28 = amplitude;
}

void func_80800714_bsdronexform(PlayerState* self, f32 base_scale) {
    bsdronexform_getMem(self)->unk24 = base_scale;
}

void func_80800724_bsdronexform(PlayerState* self) {
    bsdronexform_getMem(self)->unk20 += time_getDelta();
}

void func_80800758_bsdronexform(PlayerState* self, s32 phase) {
    AssetId anim_id;
    f32 anim_duration;
    f32 position[3];

    bsdronexform_getMem(self)->unk32 = phase;
    switch (phase) {
        case 1:
            bsdronexform_getMem(self)->unk1C = 1;
            bsdronexform_getMem(self)->unk2C = player_getCoordVertical(self);
            func_808003BC_bsdronexform(self, 0.28f);
            func_808003CC_bsdronexform(self, 180.0f);
            func_808003DC_bsdronexform(self, 0.04f);
            func_80800704_bsdronexform(self, 0.05f);
            baphysics_set_type(self, BA_PHYSICS_7_FREEZE);
            _batimer_set(self, 0, 2.8f);
            func_8009DF18(self, 0x5D2, 1.0f, 20000);
            break;
        case 2:
            _batimer_set(self, 0, 0.5f);
            baphysics_set_type(self, BA_PHYSICS_B_TRANSFORM);
            break;
        case 3:
            _batimer_set(self, 0, 0.05f);
            break;
        case 4:
            _batimer_set(self, 0, 0.8f);
            break;
        case 5:
            player_getCoords(self, position);
            position[1] += 30.0f;
            func_800CA3F4(func_800A4C48(self), position, 80.0f);
            func_808003EC_bsdronexform(self, position);
            _batimer_set(self, 0, 0.1f);
            break;
        case 6:
            player_getCoords(self, position);
            func_800E1610(2, 80.0f, 0.85f, position);
            func_8009DE38(self, 0x490, 1.0f);
            func_800D5034(player_getTransformation(self), func_800A33F8(self));
            player_setTransformation(self, func_800A33F8(self));
            func_80092778(self);
            _badata_entrypoint_5(self, &anim_id, &anim_duration);
            baanim_playForDuration_loopSmooth(self, anim_id, anim_duration);
            _batimer_set(self, 0, 0.1f);
            break;
        case 7:
            _batimer_set(self, 0, 0.8f);
            break;
        case 8:
            _batimer_set(self, 0, 1.0f);
            break;
        case 9:
            bsdronexform_getMem(self)->unk1C = 0;
            _batimer_set(self, 0, 0.7f);
            baphysics_set_type(self, BA_PHYSICS_7_FREEZE);
            break;
        default:
            break;
    }
}

void bsdronexform_entrypoint_1(PlayerState* self) {
    func_800961AC(self, 1);
    func_800C59F0(0xFF, 0xFF, 0xFF);
    func_808002CC_bsdronexform(self);
    func_8080069C_bsdronexform(self);
    func_8009CEE8(self);
    baflag_clear(self, BA_FLAG_1B_TRANSFORMING);
    _badronemem_entrypoint_1(self);
}

void bsdronexform_entrypoint_2(PlayerState* self) {
    f32 anim_duration;
    AssetId anim_id;

    _badronemem_entrypoint_0(self, 0x34);
    _badata_entrypoint_2(self, &anim_id, &anim_duration);
    baanim_playForDuration_loopSmooth(self, anim_id, anim_duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_7_FREEZE);
    func_8009BA9C(self, NULL);
    func_8009B94C(self, NULL);
    func_8009BF5C(self, 0.0f);
    baroll_setIdeal(self, 0.0f);
    func_800961AC(self, 6);
    func_80800304_bsdronexform(self);
    func_808006BC_bsdronexform(self);
    bsdronexform_getMem(self)->unk31 = player_getTransformation(self);
    bsdronexform_getMem(self)->unk30 = func_800A33F8(self);
    baflag_set(self, BA_FLAG_1B_TRANSFORMING);
    bsdronexform_getMem(self)->unk32 = 0;
    func_80800758_bsdronexform(self, 1);
}

f32 func_80800B5C_bsdronexform(PlayerState* self, s32 timer_id, f32 duration, f32 start_value, f32 end_value) {
    return ml_map_f(_batimer_get(self, timer_id), duration, 0.0f, start_value, end_value);
}

void bsdronexform_entrypoint_3(PlayerState* self) {
    s32 timer_expired;
    f32 red;
    f32 green;

    if (bsdronexform_getMem(self)->unk1C != 0) {
        func_8080051C_bsdronexform(self);
    }
    func_80800724_bsdronexform(self);
    switch (bsdronexform_getMem(self)->unk32) {
        case 1:
            timer_expired = _batimer_decrement(self, 0);
            player_setCoordVertical(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 0.0f, 90.0f) + bsdronexform_getMem(self)->unk2C);
            func_808003BC_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 0.28f, 1.0f));
            func_808003CC_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 180.0f, 55.0f));
            func_808003DC_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 0.04f, 0.35f));
            func_80800714_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 1.0f, 0.8f));
            func_80800704_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 2.8f, 0.05f, 0.4f));
            red = func_80800B5C_bsdronexform(self, 0, 2.8f, 255.0f, 200.0f);
            green = func_80800B5C_bsdronexform(self, 0, 2.8f, 255.0f, 80.0f);
            func_800C59F0((s32)red, (s32)green, (s32)func_80800B5C_bsdronexform(self, 0, 2.8f, 255.0f, 80.0f));
            if (timer_expired != 0) {
                func_80800758_bsdronexform(self, 2);
            }
            break;
        case 2:
            timer_expired = _batimer_decrement(self, 0);
            func_80800704_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 0.5f, 0.4f, 0.6f));
            if (timer_expired != 0) {
                func_80800758_bsdronexform(self, 3);
            }
            break;
        case 3:
            timer_expired = _batimer_decrement(self, 0);
            func_80800714_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 0.05f, 0.8f, 1.2f));
            if (timer_expired != 0) {
                func_80800758_bsdronexform(self, 4);
            }
            break;
        case 4:
            timer_expired = _batimer_decrement(self, 0);
            func_80800714_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 0.8f, 1.2f, 0.09f));
            if (timer_expired != 0) {
                func_80800758_bsdronexform(self, 5);
            }
            break;
        case 5:
            if (_batimer_decrement(self, 0) != 0) {
                func_80800758_bsdronexform(self, 6);
            }
            break;
        case 6:
            if (_batimer_decrement(self, 0) != 0) {
                func_80800758_bsdronexform(self, 7);
            }
            break;
        case 7:
            timer_expired = _batimer_decrement(self, 0);
            func_80800714_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 0.8f, 0.09f, 1.0f));
            if (timer_expired != 0) {
                func_80800758_bsdronexform(self, 8);
            }
            break;
        case 8:
            func_808003DC_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 1.0f, 0.35f, 0.03f));
            func_80800704_bsdronexform(self, func_80800B5C_bsdronexform(self, 0, 1.0f, 0.6f, 0.05f));
            red = func_80800B5C_bsdronexform(self, 0, 1.0f, 200.0f, 255.0f);
            green = func_80800B5C_bsdronexform(self, 0, 1.0f, 80.0f, 255.0f);
            func_800C59F0((s32)red, (s32)green, (s32)func_80800B5C_bsdronexform(self, 0, 1.0f, 80.0f, 255.0f));
            if (_batimer_decrement(self, 0) != 0) {
                func_80800758_bsdronexform(self, 9);
            }
            break;
        case 9:
            timer_expired = _batimer_decrement(self, 0);
            player_setCoordVertical(self, func_80800B5C_bsdronexform(self, 0, 0.7f, 90.0f, 0.0f) + bsdronexform_getMem(self)->unk2C);
            if (timer_expired != 0) {
                bs_setState(self, _badata_entrypoint_34(self));
            }
            break;
        default:
            break;
    }
}
