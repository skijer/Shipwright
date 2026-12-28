#include "../../../../port/generated/entrypoints.h"
#undef _basnowball_entrypoint_0
#define basnowball_entrypoint_0 basnowball_entrypoint_0_shared
#undef _basnowball_entrypoint_1
#define basnowball_entrypoint_1 basnowball_entrypoint_1_shared
#undef _basnowball_entrypoint_2
#define basnowball_entrypoint_2 basnowball_entrypoint_2_shared
#undef _basnowball_entrypoint_3
#define basnowball_entrypoint_3 basnowball_entrypoint_3_shared
#undef _basnowball_entrypoint_4
#define basnowball_entrypoint_4 basnowball_entrypoint_4_shared
#undef _basnowball_entrypoint_5
#define basnowball_entrypoint_5 basnowball_entrypoint_5_shared
#undef _basnowball_entrypoint_6
#define basnowball_entrypoint_6 basnowball_entrypoint_6_shared
#undef _basnowball_entrypoint_7
#define basnowball_entrypoint_7 basnowball_entrypoint_7_shared
#undef _basnowball_entrypoint_8
#define basnowball_entrypoint_8 basnowball_entrypoint_8_shared
#undef _basnowball_entrypoint_9
#define basnowball_entrypoint_9 basnowball_entrypoint_9_shared
#undef _basnowball_entrypoint_10
#define basnowball_entrypoint_10 basnowball_entrypoint_10_shared
#define basnowball_entrypoint_11 basnowball_entrypoint_11_shared
#undef _basnowball_entrypoint_12
#define basnowball_entrypoint_12 basnowball_entrypoint_12_shared

#include "../../../include/ba/snowll.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E72180.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78BF0.h"
#include "../../../include/core2/1E7AB30.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1E8F430.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1ED4E30.h"
#include "../../../include/player.h"

void func_800BA730(unkStruct800BA198*, s16, s16, s16, s16);

extern f32 D_80801020_basnowball[];
extern f32 D_80801038_basnowball[][2];
extern f32 D_80801068_basnowball[][2];
extern s32 D_80801098_basnowball[];
extern BaSnowballParticle D_808010C0_basnowball[4];
extern s32 D_808010F0_basnowball[];
extern s32 D_8080110C_basnowball[];

static BaSnowball* basnowball_getMem(PlayerState* self) {
    return self->snowball;
}

s32 basnowball_entrypoint_0(void) {
    return sizeof(BaSnowball);
}

void func_80800008_basnowball(PlayerState* self, s32 next_state) {
    if (basnowball_getMem(self)->unk2D == 2) {
        baflag_clear(self, 0x3C);
        func_800FC74C(0x1C);
    }
    basnowball_getMem(self)->unk2D = next_state;
    if (next_state == 2) {
        baflag_set(self, 0x3C);
        func_800FC660(0x1C);
    }
}

f32 func_80800084_basnowball(s32 health) {
    return D_80801020_basnowball[health];
}

void func_80800098_basnowball(PlayerState* self, s32 health, f32* height, f32* radius) {
    *height = D_80801038_basnowball[health][0];
    *radius = D_80801038_basnowball[health][1];
}

void func_808000C0_basnowball(PlayerState* self) {
    f32 height;
    f32 radius;

    func_80800098_basnowball(self, player_getCurrentHealth(self), &height, &radius);
    func_800959C8(self, height, radius);
    func_8009590C(self, height);
}

void func_80800110_basnowball(PlayerState* self) {
    s32 health = player_getCurrentHealth(self);

    func_800A4D6C(self, D_80801068_basnowball[health][0], D_80801068_basnowball[health][1]);
}

void func_80800150_basnowball(PlayerState* self, s32 roll_mode) {
    BaSnowball* snowball = basnowball_getMem(self);

    if (roll_mode == snowball->unk14) {
        return;
    }
    if (roll_mode == 2) {
        snowball->unk10 = ml_max_f(snowball->unkC, 300.0f);
    }
    snowball->unk14 = roll_mode;
}

void func_808001B8_basnowball(PlayerState* self, s32 size_state) {
    BaSnowball* snowball = basnowball_getMem(self);
    f32 sfx_pitch;

    switch (snowball->unk28) {
        case 0:
            snowball->unk24 = func_80800084_basnowball(player_getCurrentHealth(self));
            break;
        case 2:
            _bawobble_entrypoint_7(self);
            func_8009E55C(self, 0, snowball->unk1C * 50.0f);
            snowball->unk0 = 0.0f;
            snowball->unk4 = 7.5f;
            break;
        default:
            break;
    }
    snowball->unk28 = size_state;
    switch (size_state) {
        case 1:
            snowball->unk1C = snowball->unk24;
            break;
        case 2:
            snowball->unk18 = 1.0f;
            snowball->unk20 = snowball->unk1C;
            snowball->unk24 = func_80800084_basnowball(player_getCurrentHealth(self));
            _bawobble_entrypoint_1(self);
            _bawobble_entrypoint_4(self, 0.2f, 0.2f);
            sfx_pitch = ml_map_f(snowball->unk24, 1.0f, 3.0f, 0.0f, -0.5f) + 1.2f;
            if (snowball->unk20 < snowball->unk24) {
                _bawobble_entrypoint_5(self, 1.0f, 1.2f);
                func_8009DB04(self, 0x65A, sfx_pitch, 14000);
            } else {
                _bawobble_entrypoint_5(self, 1.0f, 0.8f);
                func_8009DB04(self, 0x65B, sfx_pitch, 14000);
            }
            _bawobble_entrypoint_6(self);
            func_808000C0_basnowball(self);
            func_80800110_basnowball(self);
            break;
        default:
            break;
    }
}

void basnowball_entrypoint_1(PlayerState* self) {
    func_80800008_basnowball(self, 0);
    func_8009E474(self);
    baflag_clear(self, 0x3C);
    func_80093230(self, 1.0f);
    func_80095A40(self);
    func_8009590C(self, 0.0f);
    _bawobble_entrypoint_2(self);
    func_800A4D6C(self, 1.0f, 1.0f);
}

void basnowball_entrypoint_2(PlayerState* self) {
    BaSnowball* snowball = basnowball_getMem(self);

    _bawobble_entrypoint_3(self);
    snowball->unk0 = 0.0f;
    snowball->unk4 = 7.5f;
    snowball->unk2D = 0;
    snowball->unk2C = 0;
    func_80800008_basnowball(self, 1);
    snowball->unkC = 0.0f;
    snowball->unk8 = 0.0f;
    snowball->unk14 = 0;
    func_80800150_basnowball(self, 2);
    snowball->unk28 = 0;
    func_808001B8_basnowball(self, 1);
    func_80093230(self, snowball->unk1C);
    func_8009E4AC(self);
    func_8009E55C(self, 0, snowball->unk1C * 50.0f);
    func_8009E55C(self, 1, 0.0f);
    func_808000C0_basnowball(self);
    func_80800110_basnowball(self);
}

f32 basnowball_entrypoint_3(PlayerState* self) {
    return basnowball_getMem(self)->unk8;
}

f32 basnowball_entrypoint_4(PlayerState* self) {
    return basnowball_getMem(self)->unk1C;
}

f32 basnowball_entrypoint_5(PlayerState* self) {
    return ml_map_f((f32)player_getCurrentHealth(self), 1.0f, 5.0f, 0.0f, 1.0f);
}

s32 basnowball_entrypoint_6(PlayerState* self) {
    return player_getCurrentHealth(self) >= 5;
}

void basnowball_entrypoint_7(PlayerState* self) {
    basnowball_getMem(self)->unk2C = 1;
}

void basnowball_entrypoint_8(PlayerState* self, s32 is_fast) {
    if (is_fast != 0) {
        func_80800150_basnowball(self, 2);
        return;
    }
    func_80800150_basnowball(self, 1);
}

void basnowball_entrypoint_9(PlayerState* self, f32 speed) {
    basnowball_getMem(self)->unkC = speed;
}

void basnowball_entrypoint_10(PlayerState* self) {
    f32 size;
    f32 position[3];
    f32 particle_position[3];
    f32 scale;
    s32 i;
    unkStruct800BA198 *sprite;

    sprite = func_800B5BE4(7);
    size = basnowball_getMem(self)->unk1C;
    player_getCoords(self, position);
    position[1] += 50.0f * size;
    sprite = func_800BABB8(sprite, position, NULL, 1.0f, D_80801098_basnowball);
    scale = 0.5f * size;
    func_800BA7C4((unkStruct800BA198*)sprite, scale, scale);
    scale = 1.1f * size;
    func_800BA7FC((unkStruct800BA198*)sprite, scale, scale);
    scale = (0.175f * size) + 0.6f;
    func_800BA8F8((unkStruct800BA198*)sprite, scale, scale);
    for (i = 0; i < ARRLEN(D_808010C0_basnowball); i++) {
        ml_vec3f_copy(particle_position, position);
        particle_position[0] += D_808010C0_basnowball[i].x * size;
        particle_position[2] += D_808010C0_basnowball[i].z * size;
        func_800BA75C(sprite, particle_position);
        func_800BA77C(sprite, 0, 0, (s16)D_808010C0_basnowball[i].angle);
        func_800BA22C(sprite, 1);
    }
}

void func_808007CC_basnowball(PlayerState* self) {
    unkStruct800BA198 *sprite;
    f32 position[3];
    f32 particle_position[3];
    f32 distance;
    f32 scale;
    f32 yaw;
    f32 count;
    s32 i;

    sprite = func_800B5BE4(9);
    player_getCoords(self, position);
    distance = basnowball_getMem(self)->unk1C * 58.0f;
    position[1] += distance;
    scale = (basnowball_getMem(self)->unk1C * 0.15f) + 0.3f;
    func_800BA7C4((unkStruct800BA198*)sprite, scale, scale);
    yaw = yaw_get(self) + 90.0f;
    count = (f32)(player_getCurrentHealth(self) + 1);
    for (i = 0; (f32)i < count; i++) {
        f32 pitch;

        ml_vec3f_copy(particle_position, position);
        pitch = rand_fBounded(0.0f, 90.0f);
        ml_translateAngleDist_3D(particle_position, pitch, ml_normalizeAngle_f(rand_fBounded(0.0f, 180.0f) + yaw), distance);
        func_800BABB8(sprite, particle_position, NULL, 1.0f, D_808010F0_basnowball);
    }
}

void func_8080099C_basnowball(PlayerState* self) {
    unkStruct800BA198 *sprite;
    f32 position[3];
    f32 size;
    f32 min_speed;
    f32 max_speed;
    f32 scale;

    sprite = func_800B5BE4(7);
    player_getCoords(self, position);
    size = basnowball_getMem(self)->unk1C;
    min_speed = (size * 30.0f) + 5.0f;
    max_speed = (size * 100.0f) + 200.0f;
    scale = (size * 0.5f) + 0.6f;
    func_800BA730((unkStruct800BA198*)sprite, (s16)min_speed, (s16)(min_speed + 10.0f), 0x41, 0x3C);
    func_800BA930((unkStruct800BA198*)sprite, -10, (s16)max_speed, -10, 10, (s16)(max_speed + 50.0f), 10);
    func_800BA7FC((unkStruct800BA198*)sprite, scale, scale);
    func_800BA77C(sprite, 0, 0, (s16)rand_fBounded(0.0f, 359.0f));
    func_800BABB8(sprite, position, NULL, 1.0f, D_8080110C_basnowball);
}

void basnowball_entrypoint_11(s32 arg0) {
    func_800F796C(arg0, 3);
}

void basnowball_entrypoint_12(PlayerState* self) {
    BaSnowball* snowball = basnowball_getMem(self);
    f32 delta;
    Unkfunc_800E0960_1* model;
    s32 health;

    delta = time_getDelta();
    if ((func_800EA068(1) != 0) && (func_8009E674(self, 0x10) == 0)) {
        health = player_getCurrentHealth(self);
        if ((health > 0) && (snowball->unk28 == 1)) {
            snowball->unk4 -= delta;
            if (snowball->unk4 < 0.0f) {
                if (health == 1) {
                    func_8009919C(self, _basnowball_entrypoint_11, self->unk184);
                } else {
                    snowball->unk4 = 7.5f;
                    player_affectCurrentHealth(self, -1);
                }
            }
        }
    } else if ((func_8008DE50(self) != 0) && (player_isStable(self) != 0) && (snowball->unkC > 100.0f)) {
        func_8080099C_basnowball(self);
        health = player_getCurrentHealth(self);
        if ((health < player_getMaxHealth(self)) && (snowball->unk28 == 1)) {
            f32 velocity[3];

            func_80096394(self, velocity);
            snowball->unk0 += ml_vec3f_magnitude(velocity);
            if (snowball->unk0 > 1000.0f) {
                snowball->unk0 = 0.0f;
                player_affectCurrentHealth(self, 1);
                func_800FC660(8);
            }
        }
    }
    switch (snowball->unk28) {
        case 1: {
            f32 target_size;

            health = player_getCurrentHealth(self);
            target_size = func_80800084_basnowball(health);
            if (target_size != snowball->unk1C) {
                f32 height;
                f32 radius;

                func_80800098_basnowball(self, health, &height, &radius);
                if ((target_size < snowball->unk1C) || (func_800958A4(self, height, radius) == 0)) {
                    func_808001B8_basnowball(self, 2);
                }
            }
            break;
        }
        case 2:
            snowball->unk1C = ml_map_f(snowball->unk18, 0.0f, 1.0f, snowball->unk24, snowball->unk20);
            func_8009E55C(self, 0, snowball->unk1C * 50.0f);
            if (timer_reachedZero(&snowball->unk18) != 0) {
                func_808001B8_basnowball(self, 1);
            }
            break;
        default:
            break;
    }
    switch (snowball->unk14) {
        case 1:
            snowball->unk8 = ml_normalizeAngle_f(snowball->unk8 + ((snowball->unkC / snowball->unk1C) * delta));
            break;
        case 2: {
            f32 previous_angle = snowball->unk8;

            if (previous_angle != 0.0f) {
                f32 step = ml_min_f(snowball->unk10 / snowball->unk1C, (360.0f - previous_angle) * 7.0f);

                snowball->unk8 = ml_normalizeAngle_f(snowball->unk8 + ml_max_f(step * delta, 1.5f));
                if (snowball->unk8 < previous_angle) {
                    snowball->unk8 = 0.0f;
                }
            }
            break;
        }
        default:
            break;
    }
    model = func_80092AD8(self);
    func_800E0AF0(model, 1.0f);
    func_800E0AFC(model, 0x43, 1.0f, snowball->unk8, 0.0f, 0.0f);
    func_80093230(self, snowball->unk1C);
    _bawobble_entrypoint_8(self);
    if (snowball->unk2D == 2) {
        if (snowball->unk2C == 0) {
            func_80800008_basnowball(self, 1);
            return;
        }
        func_808007CC_basnowball(self);
        snowball->unk2C = 0;
        return;
    }
    if (snowball->unk2C != 0) {
        func_80800008_basnowball(self, 2);
        snowball->unk2C = 0;
    }
}
