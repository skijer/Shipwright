#include "../../../../port/generated/entrypoints.h"
#undef _bashoes_entrypoint_0
#define bashoes_entrypoint_0 bashoes_entrypoint_0_shared
#undef _bashoes_entrypoint_1
#define bashoes_entrypoint_1 bashoes_entrypoint_1_shared
#undef _bashoes_entrypoint_2
#define bashoes_entrypoint_2 bashoes_entrypoint_2_shared
#undef _bashoes_entrypoint_3
#define bashoes_entrypoint_3 bashoes_entrypoint_3_shared
#undef _bashoes_entrypoint_4
#define bashoes_entrypoint_4 bashoes_entrypoint_4_shared
#undef _bashoes_entrypoint_5
#define bashoes_entrypoint_5 bashoes_entrypoint_5_shared
#undef _bashoes_entrypoint_6
#define bashoes_entrypoint_6 bashoes_entrypoint_6_shared
#undef _bashoes_entrypoint_7
#define bashoes_entrypoint_7 bashoes_entrypoint_7_shared
#undef _bashoes_entrypoint_8
#define bashoes_entrypoint_8 bashoes_entrypoint_8_shared
#undef _bashoes_entrypoint_9
#define bashoes_entrypoint_9 bashoes_entrypoint_9_shared
#undef _bashoes_entrypoint_10
#define bashoes_entrypoint_10 bashoes_entrypoint_10_shared
#undef _bashoes_entrypoint_11
#define bashoes_entrypoint_11 bashoes_entrypoint_11_shared
#undef _bashoes_entrypoint_12
#define bashoes_entrypoint_12 bashoes_entrypoint_12_shared
#undef _bashoes_entrypoint_13
#define bashoes_entrypoint_13 bashoes_entrypoint_13_shared
#undef _bashoes_entrypoint_14
#define bashoes_entrypoint_14 bashoes_entrypoint_14_shared
#undef _bashoes_entrypoint_15
#define bashoes_entrypoint_15 bashoes_entrypoint_15_shared
#undef _bashoes_entrypoint_16
#define bashoes_entrypoint_16 bashoes_entrypoint_16_shared
#undef _bashoes_entrypoint_17
#define bashoes_entrypoint_17 bashoes_entrypoint_17_shared
#undef _bashoes_entrypoint_18
#define bashoes_entrypoint_18 bashoes_entrypoint_18_shared
#undef _bashoes_entrypoint_19
#define bashoes_entrypoint_19 bashoes_entrypoint_19_shared
#undef _bashoes_entrypoint_20
#define bashoes_entrypoint_20 bashoes_entrypoint_20_shared

#include "../../../include/ba/shoes.h"
#include "../../../include/ba/alarm.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/statetimer.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E691A0.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E79FD0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1E8DFA0.h"
#include "../../../include/core2/1E93440.h"
#include "../../../include/core2/1EA0AA0.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EC3810.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ED4E30.h"
#include "../../../include/transformations.h"

extern s32 D_80800AD0_bashoes[];
extern s32 D_80800B4C_bashoes[];
extern s32 D_80800B90_bashoes[];
extern s32 D_80800BD4_bashoes[];

s32 func_800F6B34(void);
void func_80092E08(PlayerState *self, f32 position[3]);
void func_80092E2C(PlayerState *self, f32 position[3]);

// The shared ba_shoes_s declaration is incomplete; this overlay owns the real layout.
static BaShoes *bashoes_get(PlayerState *self) {
    return (BaShoes *)self->shoes;
}

s32 bashoes_entrypoint_0(void) {
    return sizeof(BaShoes);
}

u8 bashoes_entrypoint_1(PlayerState *self) {
    return bashoes_get(self)->type;
}

u8 bashoes_entrypoint_2(PlayerState *self) {
    return bashoes_get(self)->unk10;
}

void func_80800020_bashoes(PlayerState *self) {
    bastatetimer_set(self, BA_STATE_TIMER_ID_3_TURBO_TALON, bashoes_get(self)->duration);
    if (func_800EA068(0x800)) {
        if (bashoes_get(self)->type == SHOETYPE_TURBO_TRAINER) {
            func_800FC660(0x2B);
        }
        return;
    }
    switch (bashoes_get(self)->type) {
        case SHOETYPE_TURBO_TRAINER:
            func_800C77DC(3);
            break;

        case SHOETYPE_CLAW_CLAMBER:
            func_800C77DC(6);
            break;

        case SHOETYPE_SPRINGY_STEP:
            func_800C77DC(5);
            break;

        default:
            break;
    }
}

void func_808000D4_bashoes(PlayerState *self, s32 next_type) {
    _baalarm_free(self);
    func_800A0DB8(self, 1);
    if (next_type != 0) {
        func_800C77DC(1);
        bastatetimer_set(self, BA_STATE_TIMER_ID_3_TURBO_TALON, 0.0f);
    }
}

void func_80800128_bashoes(PlayerState *self, s32 touching_flag, s32 arg2, s32 previous_type) {
    _baalarm_new(self);
    baflag_clear(self, touching_flag);
    func_800A0DB8(self, arg2);
    if (previous_type != 0) {
        func_80800020_bashoes(self);
    }
}

void func_80800180_bashoes(PlayerState *self, s32 touching_flag) {
    f32 previous_time = bastatetimer_getPrevious(self, BA_STATE_TIMER_ID_3_TURBO_TALON);
    f32 time = bastatetimer_get(self, BA_STATE_TIMER_ID_3_TURBO_TALON);

    if (bashoes_get(self)->unk5 == 0) {
        _baalarm_entrypoint_3(self, previous_time, time);
        if (time == 0.0f && previous_time != time && baflag_isFalse(self, BA_FLAG_14_LOSE_BOGGY_RACE)) {
            func_8009DE38(self, (player_getTransformation(self) == TRANSFORM_B_KAZOOIE) ? 0x459D : 0x3EB, 1.0f);
        }
    }
    if (baflag_isTrue(self, touching_flag)) {
        baflag_clear(self, touching_flag);
        func_80800020_bashoes(self);
        bastatetimer_set(self, BA_STATE_TIMER_ID_3_TURBO_TALON, bashoes_get(self)->duration);
    }
    if (bastatetimer_isDone(self, BA_STATE_TIMER_ID_3_TURBO_TALON) && bashoes_get(self)->unk5 == 0) {
        bashoes_entrypoint_6(self, SHOETYPE_NO_SHOES);
    }
}

void bashoes_entrypoint_3(PlayerState *self) {
    bashoes_entrypoint_6(self, 0);
}

void bashoes_entrypoint_4(PlayerState *self) {
    BaShoes *shoes = bashoes_get(self);
    u8 saved_type;

    shoes->unk10 = 0;
    shoes->unk14 = 0.0f;
    shoes->unk5 = 0;
    shoes->onTypeChange = NULL;
    shoes->type = 0;
    if (func_8008DAA8(self) && func_8009EA4C() == 2) {
        saved_type = func_8009EA70();
        if (saved_type != 0) {
            bashoes_entrypoint_6(self, saved_type);
            return;
        }
    }
    bashoes_entrypoint_6(self, 1);
}

void bashoes_entrypoint_5(PlayerState *self, s8 arg1) {
    bashoes_get(self)->unk5 = arg1;
}

void bashoes_entrypoint_6(PlayerState *self, s32 next_type) {
    u8 previous_type = bashoes_get(self)->type;
    BaShoesTypeChangeCallback on_type_change;

    switch (previous_type) {
        case SHOETYPE_TURBO_TRAINER:
        case SHOETYPE_CLAW_CLAMBER:
        case SHOETYPE_SPRINGY_STEP:
            func_808000D4_bashoes(self, next_type);
            break;

        default:
            break;
    }
    bashoes_get(self)->type = next_type;
    switch (next_type) {
        case 1:
            func_8009ADF0(self, 0xD, 0);
            break;

        case SHOETYPE_NO_SHOES:
            func_8009ADF0(self, 0xD, 1);
            break;

        case SHOETYPE_TURBO_TRAINER:
            func_8009ADF0(self, 0xD, 1);
            func_80800128_bashoes(self, BA_FLAG_10_TOUCHING_TURBO_TRAINERS, 2, previous_type);
            break;

        case SHOETYPE_CLAW_CLAMBER:
            func_8009ADF0(self, 0xD, 1);
            func_80800128_bashoes(self, 0x37, 3, previous_type);
            break;

        case SHOETYPE_SPRINGY_STEP:
            func_8009ADF0(self, 0xD, 1);
            func_80800128_bashoes(self, 0x38, 4, previous_type);
            break;

        default:
            break;
    }
    on_type_change = bashoes_get(self)->onTypeChange;
    if (on_type_change != NULL) {
        on_type_change(self, previous_type, next_type);
    }
}

void bashoes_entrypoint_7(PlayerState *self, BaShoesTypeChangeCallback callback) {
    bashoes_get(self)->onTypeChange = callback;
}

void bashoes_entrypoint_8(PlayerState *self, BaShoesUpdateCallback callback) {
    bashoes_get(self)->onUpdate = callback;
}

s32 bashoes_entrypoint_9(PlayerState *self) {
    return bashoes_get(self)->unk14 > 0.0f;
}

void bashoes_entrypoint_10(PlayerState *self, f32 arg1) {
    bashoes_get(self)->unk14 = arg1;
}

void bashoes_entrypoint_11(PlayerState *self, s8 arg1) {
    bashoes_get(self)->unk10 = arg1;
}

void bashoes_entrypoint_12(PlayerState *self, f32 duration) {
    bashoes_get(self)->duration = duration;
}

static void bashoes_switchToTouchedShoes(PlayerState *self, s32 current_type) {
    if (current_type != SHOETYPE_TURBO_TRAINER && baflag_isTrue(self, BA_FLAG_10_TOUCHING_TURBO_TRAINERS)) {
        bashoes_entrypoint_6(self, SHOETYPE_TURBO_TRAINER);
        return;
    }
    if (current_type != SHOETYPE_CLAW_CLAMBER && baflag_isTrue(self, 0x37)) {
        bashoes_entrypoint_6(self, SHOETYPE_CLAW_CLAMBER);
        return;
    }
    if (current_type != SHOETYPE_SPRINGY_STEP && baflag_isTrue(self, 0x38)) {
        bashoes_entrypoint_6(self, SHOETYPE_SPRINGY_STEP);
    }
}

void bashoes_entrypoint_13(PlayerState *self) {
    BaShoes *shoes = bashoes_get(self);

    if (shoes->onUpdate != NULL) {
        shoes->onUpdate(self, shoes->type);
    }
    switch (bashoes_get(self)->type) {
        case SHOETYPE_NO_SHOES:
            bashoes_switchToTouchedShoes(self, SHOETYPE_NO_SHOES);
            break;

        case SHOETYPE_TURBO_TRAINER:
            func_80800180_bashoes(self, BA_FLAG_10_TOUCHING_TURBO_TRAINERS);
            bashoes_switchToTouchedShoes(self, SHOETYPE_TURBO_TRAINER);
            break;

        case SHOETYPE_CLAW_CLAMBER:
            timer_reachedZero(&bashoes_get(self)->unk14);
            func_80800180_bashoes(self, 0x37);
            bashoes_switchToTouchedShoes(self, SHOETYPE_CLAW_CLAMBER);
            break;

        case SHOETYPE_SPRINGY_STEP:
            func_80800180_bashoes(self, 0x38);
            bashoes_switchToTouchedShoes(self, SHOETYPE_SPRINGY_STEP);
            break;

        default:
            break;
    }
}

void bashoes_entrypoint_14(PlayerState *self) {
    s32 is_blocked = func_8009E69C(self, 0x80);
    s32 is_kept = func_800F6B34();

    if (!is_blocked && !is_kept) {
        bashoes_entrypoint_6(self, 1);
    }
}

void bashoes_entrypoint_15(PlayerState *self) {
    if (func_8009E6C4(self, 0x80)) {
        return;
    }
    bashoes_get(self)->onTypeChange = NULL;
    bashoes_get(self)->onUpdate = NULL;
    if (bashoes_entrypoint_1(self) != 1) {
        return;
    }
    if (baflag_isTrue(self, BA_FLAG_10_TOUCHING_TURBO_TRAINERS)) {
        bashoes_entrypoint_6(self, SHOETYPE_TURBO_TRAINER);
    } else if (baflag_isTrue(self, 0x37)) {
        bashoes_entrypoint_6(self, SHOETYPE_CLAW_CLAMBER);
    } else if (baflag_isTrue(self, 0x38)) {
        bashoes_entrypoint_6(self, SHOETYPE_SPRINGY_STEP);
    } else {
        bashoes_entrypoint_6(self, SHOETYPE_NO_SHOES);
    }
}

void bashoes_entrypoint_16(PlayerState *self) {
    unkStruct800BA198 *particle_emitter = func_800B53A4(6);
    f32 position[3];

    player_getCoords(self, position);
    func_800BABB8(particle_emitter, position, position, 1.0f, D_80800AD0_bashoes);
}

void bashoes_entrypoint_17(PlayerState *self) {
    unkStruct800BA198 *particle_emitter = func_800B53A4(0x1E);
    f32 position[3];

    player_getCoords(self, position);
    func_800BABB8(particle_emitter, position, position, 1.0f, D_80800B4C_bashoes);
}

void bashoes_entrypoint_18(PlayerState *self) {
    unkStruct800BA198 *particle_emitter = func_800B53A4(0xA);
    f32 position[3];

    func_80092E08(self, position);
    position[1] -= 30.0f;
    func_800BABB8(particle_emitter, position, position, 1.0f, D_80800B90_bashoes);
}

void bashoes_entrypoint_19(PlayerState *self) {
    unkStruct800BA198 *particle_emitter = func_800B53A4(0xA);
    f32 position[3];

    func_80092E2C(self, position);
    position[1] -= 30.0f;
    func_800BABB8(particle_emitter, position, position, 1.0f, D_80800B90_bashoes);
}

void bashoes_entrypoint_20(PlayerState *self) {
    f32 position[3];
    f32 offset[3];
    f32 radius;

    player_getCoords(self, position);
    radius = ml_map_f(baphysics_get_horizontal_velocity(self), 0.0f, 1000.0f, 10.0f, 50.0f);
    func_800EFCD8(offset, func_80090010(), radius);
    offset[1] = 0.0f;
    position[0] += offset[0];
    position[1] += offset[1] + 6.0f;
    position[2] += offset[2];
    func_800BBCB8(position, NULL, 1.0f, 1, D_80800BD4_bashoes);
}
