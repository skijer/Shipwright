#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E72EA0.h"
#include "../../include/core2/1E77A20.h"
#include "../../include/core2/1EC8070.h"

#ifdef NONMATCHING
#include "../../include/ba/flag.h"
#include "../../include/ba/physics.h"
#include "../../include/ba/statetimer.h"
#include "../../include/ba/yaw.h"
#include "../../include/bs.h"
#include "../../include/bs/state.h"
#include "../../include/core2/1E66990.h"
#include "../../include/core2/1E75710.h"
#include "../../include/core2/1E75920.h"
#include "../../include/core2/1E78170.h"
#include "../../include/core2/1E7BFA0.h"
#include "../../include/core2/1EAAD80.h"
#include "../../include/core2/1ECE0B0.h"
#include "../../include/core2/1EDA900.h"
#include "../../include/core2/1EDFED0.h"

typedef struct ba_message_queue_entry_s BaMessageQueueEntry;

s32 _badata_entrypoint_20(PlayerState *self);
s32 _badata_entrypoint_24(PlayerState *self);
s32 _badata_entrypoint_26(PlayerState *self);
s32 _badata_entrypoint_27(PlayerState *self);
s32 _badata_entrypoint_29(PlayerState *self);
s32 _badata_entrypoint_31(PlayerState *self);
s32 _badata_entrypoint_32(PlayerState *self);
s32 _badata_entrypoint_33(PlayerState *self);
s32 _badata_entrypoint_34(PlayerState *self);
BanjoStateId _badrone_entrypoint_17(PlayerState *self);
BanjoStateId _badrone_entrypoint_21(PlayerState *self);
BanjoStateId _badrone_entrypoint_26(PlayerState *self);
void _baduo_entrypoint_7(PlayerState *self, s32 arg1);
void _baduo_entrypoint_8(PlayerState *self, f32 position[3]);
void _baduo_entrypoint_9(PlayerState *self, f32 yaw);
void _baduo_entrypoint_10(PlayerState *self, s32 arg1);
void _baduo_entrypoint_11(PlayerState *self, s32 arg1);
void _baduo_entrypoint_15(PlayerState *self, f32 position[3]);
void _baduo_entrypoint_17(PlayerState *self, f32 position[3]);
void _baduo_entrypoint_18(PlayerState *self, f32 position[3]);
void _baduo_entrypoint_19(PlayerState *self);
void _baduo_entrypoint_20(PlayerState *self, f32 position[3], f32 arg2);
void _bafpctrl_entrypoint_11(PlayerState *self, s32 flags, s32 set);
void _bafpctrl_entrypoint_13(PlayerState *self, s32 enabled);
void _bafpctrl_entrypoint_19(PlayerState *self);
s32 _bafpctrl_entrypoint_4(PlayerState *self);
void _bababykaz_entrypoint_14(PlayerState *self);
void _babounce_entrypoint_7(PlayerState *self, Unk80132ED0 *collider);
void _bacough_entrypoint_4(PlayerState *self, s32 arg1);
s32 _badeathmatch_entrypoint_4(s32 arg0);
void _badeathmatch_entrypoint_5(PlayerState *self, s32 arg1, s32 arg2);
void _bahold_entrypoint_4(PlayerState *self);
void _bainvisible_entrypoint_5(PlayerState *self, f32 duration);
void _bashoes_entrypoint_12(PlayerState *self, f32 duration);
void _basquash_entrypoint_3(PlayerState *self, s32 arg1);
void _basudie_entrypoint_0(PlayerState *self);
void _basudie_entrypoint_1(PlayerState *self);
void _bsfirstp_entrypoint_26(PlayerState *self);
s32 _gcegg_entrypoint_7(s32 eggType);
void _suegg_entrypoint_6(Unk80132ED0 *collider, s32 *arg1, s32 *eggType);
void activePlayer_getCoords(f32 position[3]);
f32 func_80090010(void);
void func_8008ED88(PlayerState *self, f32 position[3], Unk80132ED0 *collider);
void func_8008F6B8(PlayerState *self, s32 arg1);
s32 func_8008E9AC(PlayerState *self);
s32 func_8008E974(PlayerState *self);
void func_8009337C(PlayerState *self, s32 arg1);
void func_80094430(PlayerState *self, f32 duration);
void func_80094574(PlayerState *self, s32 eggType);
void func_800956B8(PlayerState *self);
s32 func_8009BD44(PlayerState *self);
s32 func_8009CBDC(PlayerState *self, s32 state);
s32 func_8009CC68(PlayerState *self);
void func_8009EAE8(s32 arg0);
void func_8009EB24(s16 arg0, s16 arg1);
void func_8009EBD0(void);
s32 func_8009EC08(s16 *arg0, s16 *arg1);
s32 func_8009F354(PlayerState *self);
void func_800A05DC(PlayerState *self);
void func_800A0CF4(PlayerState *self, s32 arg1);
void func_800A34AC(PlayerState *self, f32 position[3]);
void func_800A34CC(PlayerState *self, s32 arg1);
void func_800A3544(PlayerState *self, s32 arg1);
void func_800A3904(PlayerState *self, s32 arg1);
void func_800A391C(PlayerState *self, f32 arg1);
s32 func_800A3970(PlayerState *self, s32 arg1);
s32 func_800A9420(s32 playerId);
void func_800EC398(Unk80132ED0 *collider, f32 position[3]);
void func_800EFCD8(f32 out[3], f32 yaw, f32 length);
s32 func_800F40EC(PlayerState *self);
u8 func_800A3404(PlayerState *self);
void func_800F911C(s32 status);
s32 func_80099730(PlayerState *self, s32 isGentle);
s32 func_80099840(PlayerState *self, s32 isFatal);
s32 func_80099B54(PlayerState *self);
void func_8009989C(PlayerState *self, s32 message);
#endif

s32 func_800995B0(void) {
    return sizeof(BaUnknownC0) * BA_UNKNOWN_C0_COUNT;
}

#ifndef NONMATCHING
#else
//Where the knockback comes from: 0 the touching prop, 1 and 3 the message position, 2 a point beside the active player
void func_800995B8(PlayerState *arg0, s32 arg1) {
    f32 position[3];
    f32 offset[3];

    func_800A34CC(arg0, 1);
    switch (arg1) {
        case 0:
            func_800EC398(arg0->unkC0->unk14, position);
            func_800A34AC(arg0, position);
            break;
        case 1:
            func_800A34AC(arg0, arg0->unkC0->unk8);
            break;
        case 2:
            activePlayer_getCoords(position);
            func_800EFCD8(offset, func_80090010(), 100.0f);
            offset[1] = 0.0f;
            position[0] += offset[0];
            position[1] += offset[1];
            position[2] += offset[2];
            func_800A34AC(arg0, position);
            func_800A34CC(arg0, arg0->unkC0->unk1C);
            break;
        case 3:
            func_800A34AC(arg0, arg0->unkC0->unk8);
            break;
        default:
            break;
    }
}
#endif

#ifndef NONMATCHING
#else
s32 func_800996E0(PlayerState *arg0) {
    s32 health = player_getCurrentHealth(arg0);

    if (health < 2) {
        player_affectCurrentHealth(arg0, -health);
        return 0;
    }
    player_affectCurrentHealth(arg0, 1 - health);
    return 1;
}
#endif

#ifndef NONMATCHING
#else
s32 func_80099730(PlayerState *arg0, s32 arg1) {
    func_8009AD20(arg0, 0xD);
    func_800995B8(arg0, 2);
    if (arg1 != 0) {
        func_800996E0(arg0);
    } else {
        player_affectCurrentHealth(arg0, -1);
    }
    if (player_getCurrentHealth(arg0) != 0) {
        return _badata_entrypoint_26(arg0);
    }
    return _badata_entrypoint_20(arg0);
}
#endif

#ifndef NONMATCHING
#else
void func_800997BC(PlayerState *arg0) {
    f32 position[3];
    f32 offset[3];

    player_getCoords(arg0, position);
    ml_vec3f_getVecFromYaw(offset, yaw_get(arg0), 100.0f);
    position[0] += offset[0];
    position[1] += offset[1];
    position[2] += offset[2];
    func_800A34AC(arg0, position);
    player_affectCurrentHealth(arg0, -1);
}
#endif

#ifndef NONMATCHING
#else
s32 func_80099840(PlayerState *arg0, s32 arg1) {
    s32 health = player_getCurrentHealth(arg0);

    if (arg1 == 0 && health != 0) {
        return _badata_entrypoint_26(arg0);
    }
    return _badata_entrypoint_20(arg0);
}
#endif

#ifndef NONMATCHING
#else
//Queues the current message for later unless it is already queued
void func_8009989C(PlayerState *arg0, s32 arg1) {
    BaUnknownC0 *current = arg0->unkC0;
    s32 i;

    for (i = 1; i < BA_UNKNOWN_C0_COUNT; i++) {
        if (current[i].unk24 == arg1) {
            return;
        }
    }
    for (i = 1; i < BA_UNKNOWN_C0_COUNT; i++) {
        if (current[i].unk24 == 0) {
            current[i].unk24 = arg1;
            current[i].unk18 = current->unk18;
            current[i].unk0 = current->unk0;
            current[i].unk4 = current->unk4;
            current[i].unk14 = current->unk14;
            ml_vec3f_copy(current[i].unk8, current->unk8);
            return;
        }
    }
}
#endif

#ifndef NONMATCHING
#else
void func_80099970(PlayerState *arg0) {
    BaUnknownC0 *queued;
    s32 state;
    s32 i;

    for (i = 1; i < BA_UNKNOWN_C0_COUNT; i++) {
        queued = &arg0->unkC0[i];
        if (queued->unk24 != 0) {
            func_8009ACF4(arg0, queued->unk0);
            func_8009AD04(arg0, queued->unk4);
            func_8009AD14(arg0, queued->unk14);
            func_8009AD20(arg0, queued->unk18);
            func_8009AD44(arg0, queued->unk8);
            state = queued->unk24;
            queued->unk24 = 0;
            func_8009E7C8(arg0, state);
            return;
        }
    }
}
#endif

f32 func_80099A34(PlayerState *self) {
    return self->unkC0->unk0;
}

f32 func_80099A40(PlayerState *self) {
    return self->unkC0->unk4;
}

Unk80132ED0* func_80099A4C(PlayerState *self) {
    return self->unkC0->unk14;
}

s32 func_80099A58(PlayerState *self) {
    return self->unkC0->unk18;
}

s32 func_80099A64(PlayerState *self) {
    return self->unkC0->unk1C;
}

s32 func_80099A70(PlayerState *self) {
    return self->unkC0->unk20;
}


#ifndef NONMATCHING
#else
void func_80099A7C(PlayerState *arg0, f32 arg1[3]) {
    ml_vec3f_copy(arg1, arg0->unkC0->unk8);
}
#endif

#ifndef NONMATCHING
#else
void func_80099AA8(PlayerState *arg0) {
    s32 message = func_8009E6EC(arg0);

    switch (message) {
        case 0xF:
        case 0x13:
        case 0x26:
        case 0x2A:
        case 0x30:
            func_8009989C(arg0, message);
            break;
        case 0x27:
        case 0x31:
        case 0x32:
        case 0x33:
        case 0x4D:
        case 0x62:
        case 0x63:
        case 0x6B:
        case 0x6C:
        case 0x7C:
        case 0x7D:
        case 0x81:
        case 0x89:
        case 0x91:
        case 0x98:
        case 0x9A:
            func_80099B94(arg0);
            return;
        default:
            break;
    }
    func_8009E830(arg0, 1);
    bs_setState(arg0, 0);
}
#endif

#ifndef NONMATCHING
#else
s32 func_80099B54(PlayerState *arg0) {
    u8 *actor = (u8 *)func_80106790(func_80099A4C(arg0));

    if (actor != NULL) {
        func_8009EAE8((*(u32 *)(actor + 0x6C) << 0xB) >> 0x14);
    }
    return _badata_entrypoint_33(arg0);
}
#endif

#ifndef NONMATCHING
#else
//The reactions every state shares: damage, pickups, pads, the split-up and first-person messages
void func_80099B94(PlayerState *arg0) {
    BanjoStateId currentState;
    BanjoStateId nextState;
    s32 result;
    s32 message;
    s32 damage;
    s32 helperIndex;
    s32 transformation;
    s32 isNotBanjo;
    Unk80132ED0 *egg;
    s32 eggCategory;
    s32 eggType;
    s16 savedHealth;
    s16 savedMaxHealth;
    s16 newHealth;
    s16 newMaxHealth;

    result = 1;
    nextState = BS_STATE_0_INVALID;
    currentState = bs_getCurrentState(arg0);
    message = func_8009E6EC(arg0);
    switch (message) {
        case 0x39:
            baflag_set(arg0, 0x25);
            baflag_set(arg0, 0x2E);
            baflag_set(arg0, 0x24);
            nextState = _badrone_entrypoint_24(arg0);
            result = 2;
            break;
        case 0x5E:
            baflag_set(arg0, 0x25);
            baflag_set(arg0, 0x3A);
            baflag_set(arg0, 0x24);
            _bafpctrl_entrypoint_11(arg0, 6, 1);
            nextState = _badrone_entrypoint_24(arg0);
            result = 2;
            break;
        case 0x69:
            baflag_set(arg0, 0x24);
            if (func_8009E71C(arg0, 9) != 0) {
                baflag_set(arg0, 0x2F);
                baflag_set(arg0, 0x30);
                _bafpctrl_entrypoint_11(arg0, 0xE, 1);
            } else {
                nextState = _badrone_entrypoint_24(arg0);
            }
            result = 2;
            break;
        case 0xA:
            result = 2;
            nextState = _badrone_entrypoint_28(arg0);
            break;
        case 0x51:
            if (func_8008DD90(arg0) != 0) {
                break;
            }
            func_8009AD20(arg0, 1);
            // fallthrough
        case 0x6A:
            damage = func_80099A58(arg0);
            if (damage != 0) {
                player_affectCurrentHealth(arg0, -damage);
            }
            nextState = (player_getCurrentHealth(arg0) == 0) ? func_80099840(arg0, 1) : _badrone_entrypoint_17(arg0);
            result = 2;
            break;
        case 0x52:
            damage = func_80099A58(arg0);
            if (damage != 0) {
                player_affectCurrentHealth(arg0, -damage);
            }
            nextState = (player_getCurrentHealth(arg0) == 0) ? func_80099840(arg0, 1) : _badrone_entrypoint_20(arg0, arg0->unkC0->unk8, 2);
            result = 2;
            break;
        case 0x6F:
            nextState = _badrone_entrypoint_18(arg0, arg0->unkC0->unk14);
            result = 2;
            break;
        case 0x6B:
            _bafpctrl_entrypoint_13(arg0, 0);
            if (func_800A3404(arg0) != 0) {
                func_8009337C(arg0, 1);
            }
            if ((func_8008DAA8(arg0) != 0) && (player_getTransformation(arg0) != TRANSFORM_11_CLOCKWORK)
                && (func_8008DD70(arg0) == 0) && (func_800A9420(arg0->unk184) == 0)) {
                helperIndex = _character_findCharOfTransform(TRANSFORM_11_CLOCKWORK);
                if (helperIndex != -1) {
                    func_800F7B9C(helperIndex, 0x94);
                }
            }
            result = 2;
            break;
        case 0x6C:
            _bafpctrl_entrypoint_13(arg0, 1);
            if (func_800A3404(arg0) != 0) {
                func_8009337C(arg0, 0);
            }
            if ((func_8008E124(arg0) == 0) && (func_8009E674(arg0, 0x10) == 0) && (func_8009E674(arg0, 8) == 0)
                && (_bafpctrl_entrypoint_4(arg0) == 3)) {
                _bafpctrl_entrypoint_19(arg0);
            }
            result = 2;
            break;
        case 0x5D:
            if (arg0->unkC0->unk18 != 0) {
                baflag_set(arg0, 0x39);
            } else {
                baflag_clear(arg0, 0x39);
            }
            result = 2;
            break;
        case 0x2F:
            nextState = _badrone_entrypoint_20(arg0, arg0->unkC0->unk8, 1);
            result = 2;
            break;
        case 0x92:
            player_affectCurrentHealth(arg0, -1);
            nextState = _badrone_entrypoint_20(arg0, arg0->unkC0->unk8, 1);
            result = 2;
            break;
        case 0x24:
            if (func_8008DD90(arg0) == 0) {
                func_800995B8(arg0, 0);
                nextState = _badata_entrypoint_27(arg0);
                result = 2;
            }
            break;
        case 0x23:
            if (func_8008DD90(arg0) == 0) {
                func_800995B8(arg0, 1);
                nextState = _badata_entrypoint_27(arg0);
                result = 2;
            }
            break;
        case 0x2D:
        case 0x98:
            func_800995B8(arg0, 3);
            if (player_inWater(arg0) != 0) {
                nextState = 0xA2;
                if (func_8009E71C(arg0, 0xB) == 0) {
                    nextState = _badata_entrypoint_27(arg0);
                }
            } else {
                nextState = _badata_entrypoint_27(arg0);
            }
            result = 2;
            break;
        case 0x89:
            _babounce_entrypoint_7(arg0, arg0->unkC0->unk14);
            result = 2;
            break;
        case 0x68:
            func_800995B8(arg0, 3);
            nextState = _badrone_entrypoint_22(arg0, arg0->unkC0->unk8);
            result = 2;
            break;
        case 0x45:
            nextState = (character_includedInTransformMask(arg0->unk184, 0x201) != 0) ? 0x120 : func_80099840(arg0, 1);
            result = 2;
            break;
        case 0x57:
            _bacough_entrypoint_4(arg0, 1);
            result = 2;
            break;
        case 0x56:
            _bacough_entrypoint_4(arg0, 2);
            result = 2;
            break;
        case 0x44:
            nextState = 0x11F;
            result = 2;
            break;
        case 0x13:
            player_affectCurrentHealth(arg0, -999);
            // fallthrough
        case 0xB:
            func_800997BC(arg0);
            nextState = func_80099840(arg0, 0);
            result = 2;
            break;
        case 0x26:
            player_affectCurrentHealth(arg0, -999);
            _basudie_entrypoint_1(arg0);
            _basudie_entrypoint_0(arg0);
            result = 2;
            break;
        case 0x19:
            nextState = func_8009F354(arg0);
            result = 2;
            break;
        case 0x11:
            nextState = 0x54;
            result = 2;
            break;
        case 0x4D:
            _bababykaz_entrypoint_14(arg0);
            result = 2;
            break;
        case 0x7C:
            nextState = _badrone_entrypoint_19(arg0);
            result = 2;
            break;
        case 0x4C:
            _baduo_entrypoint_15(arg0, arg0->unkC0->unk8);
            result = 2;
            break;
        case 0x3E:
            _baduo_entrypoint_17(arg0, arg0->unkC0->unk8);
            result = 2;
            break;
        case 0x3C:
            _baduo_entrypoint_18(arg0, arg0->unkC0->unk8);
            result = 2;
            break;
        case 0x3F:
            _baduo_entrypoint_20(arg0, arg0->unkC0->unk8, arg0->unkC0->unk0);
            result = 2;
            break;
        case 0x5F:
            func_80094430(arg0, arg0->unkC0->unk0);
            result = 2;
            break;
        case 0x2B:
            baflag_set(arg0, 0x38);
            _bashoes_entrypoint_12(arg0, arg0->unkC0->unk0);
            if (func_8009CA70(arg0, currentState, 0x40) == 0) {
                nextState = func_8009F354(arg0);
            }
            result = 2;
            break;
        case 0x29:
            baflag_set(arg0, 0x37);
            _bashoes_entrypoint_12(arg0, arg0->unkC0->unk0);
            if (func_8009CA70(arg0, currentState, 0x40) == 0) {
                nextState = func_8009F354(arg0);
            }
            result = 2;
            break;
        case 0x1A:
            baflag_set(arg0, BA_FLAG_10_TOUCHING_TURBO_TRAINERS);
            _bashoes_entrypoint_12(arg0, arg0->unkC0->unk0);
            if (func_8009CA70(arg0, currentState, 0x40) == 0) {
                nextState = func_8009F354(arg0);
            }
            result = 2;
            break;
        case 0x1B:
            baflag_set(arg0, BA_FLAG_E_TOUCHING_WADING_BOOTS);
            func_800A391C(arg0, arg0->unkC0->unk0);
            nextState = func_8009F354(arg0);
            result = 2;
            break;
        case 0x47:
            egg = func_80099A4C(arg0);
            _suegg_entrypoint_6(egg, &eggCategory, &eggType);
            func_8009AD20(arg0, _gcegg_entrypoint_7(eggType) + 2);
            if ((func_8009BD44(arg0) != 3) && (func_8008DD90(arg0) == 0)) {
                func_800995B8(arg0, 0);
                if (func_8010114C(egg, 0x1C, arg0->unk184) != 1) {
                    player_affectCurrentHealth(arg0, -1);
                }
                nextState = func_80099840(arg0, 0);
                result = 2;
            }
            break;
        case 0x1F:
            if ((func_8009BD44(arg0) == 3) || (func_8008DD90(arg0) != 0) || (func_8008E974(arg0) == 0)) {
                break;
            }
            // fallthrough
        case 0x31:
            func_800995B8(arg0, 2);
            player_affectCurrentHealth(arg0, -1);
            nextState = func_80099840(arg0, 0);
            result = 2;
            break;
        case 0x21:
            if ((func_8009BD44(arg0) == 3) || (func_8008DD90(arg0) != 0)) {
                break;
            }
            // fallthrough
        case 0x33:
            func_800995B8(arg0, 0);
            if (func_8010114C(arg0->unkC0->unk14, 0x1C, arg0->unk184) != 1) {
                player_affectCurrentHealth(arg0, -1);
            }
            nextState = func_80099840(arg0, 0);
            result = 2;
            break;
        case 0x4E:
            if (func_8009BD44(arg0) == 3) {
                break;
            }
            func_800995B8(arg0, 1);
            player_affectCurrentHealth(arg0, -func_80099A58(arg0));
            if (arg0->deathmatch != NULL) {
                if (player_getCurrentHealth(arg0) == 0) {
                    event_sendToActorsOfType(0x2C4, 0x70, func_80099A70(arg0) | (arg0->unk184 * 0x10));
                }
                nextState = (player_getTransformation(arg0) == TRANSFORM_6_BEE) ? _badata_entrypoint_26(arg0) : func_80099840(arg0, 0);
            } else {
                nextState = func_80099840(arg0, 0);
            }
            result = 2;
            break;
        case 0x20:
            if (func_8009BD44(arg0) != 3) {
                func_800995B8(arg0, 1);
                player_affectCurrentHealth(arg0, -1);
                nextState = func_80099840(arg0, 0);
                result = 2;
            }
            break;
        case 0x2E:
            func_800995B8(arg0, 3);
            player_affectCurrentHealth(arg0, -1);
            nextState = func_80099840(arg0, 0);
            result = 2;
            break;
        case 0x91:
            nextState = _badrone_entrypoint_21(arg0);
            result = 2;
            break;
        case 0x40:
            _baduo_entrypoint_11(arg0, 1);
            result = 2;
            break;
        case 0x84:
            if (func_800A3970(arg0, arg0->unkC0->unk18) != 0) {
                result = 2;
            }
            break;
        case 0x14:
            nextState = BS_STATE_5_JUMP;
            result = 2;
            break;
        case 0x60:
            func_800F911C(1);
            _baduo_entrypoint_7(arg0, 1);
            func_800A0CF4(arg0, 1);
            player_setTransformation(arg0, TRANSFORM_1_BK);
            func_800A3904(arg0, 1);
            break;
        case 0x35:
            baflag_set(arg0, 0x1A);
            nextState = func_8009F354(arg0);
            result = 2;
            break;
        case 0x4:
        case 0x5:
            _baduo_entrypoint_10(arg0, 0);
            _baduo_entrypoint_11(arg0, 0);
            result = 2;
            break;
        case 0x3A:
            if (player_isSplitUp(arg0) != 0) {
                _baduo_entrypoint_11(arg0, 1);
            } else {
                _baduo_entrypoint_8(arg0, arg0->unkC0->unk8);
                _baduo_entrypoint_9(arg0, arg0->unkC0->unk0 + 180.0f);
                _baduo_entrypoint_10(arg0, 1);
            }
            result = 2;
            break;
        case 0x3B:
            if (player_isSplitUp(arg0) != 0) {
                _baduo_entrypoint_11(arg0, 1);
                _baduo_entrypoint_8(arg0, arg0->unkC0->unk8);
                result = 2;
            }
            break;
        case 0x41:
            _baduo_entrypoint_11(arg0, 0);
            result = 2;
            break;
        case 0x95:
            func_8009EC08(&savedHealth, &savedMaxHealth);
            newHealth = func_80099A58(arg0);
            newMaxHealth = func_80099A64(arg0);
            if ((savedHealth != newHealth) || (savedMaxHealth != newMaxHealth)) {
                func_8009EB24(newHealth, newMaxHealth);
            }
            result = 2;
            break;
        case 0x96:
            func_8009EBD0();
            result = 2;
            break;
        case 0x97:
            func_800A05DC(arg0);
            result = 2;
            break;
        case 0x27:
            nextState = func_80099B54(arg0);
            result = 2;
            break;
        case 0x34:
            nextState = _badrone_entrypoint_26(arg0);
            result = 2;
            break;
        case 0xC:
            transformation = activePlayer_getTransformation();
            isNotBanjo = (transformation != TRANSFORM_1_BK) && (transformation != TRANSFORM_A_BANJO);
            if ((func_8009CC68(arg0) == 0) && !isNotBanjo && (baflag_isTrue(arg0, BA_FLAG_F) == 0)
                && (player_isStable(arg0) == 0)) {
                nextState = 0x4F;
                result = 2;
            }
            break;
        case 0x3D:
            _baduo_entrypoint_19(arg0);
            result = 2;
            break;
        case 0x1E:
            if (func_8008D630(arg0) != 0) {
                result = 2;
                nextState = _badata_entrypoint_29(arg0);
            }
            break;
        case 0x1D:
            if (func_8008D630(arg0) != 0) {
                result = 2;
                nextState = _badata_entrypoint_31(arg0);
            }
            break;
        case 0x1C:
            if (func_8008D630(arg0) != 0) {
                result = 2;
                nextState = _badata_entrypoint_32(arg0);
            }
            break;
        case 0x15:
            result = 2;
            if (func_8009CBDC(arg0, currentState) == 9) {
                nextState = BS_STATE_24_FLYING;
            } else {
                switch (func_800F40EC(arg0)) {
                    case 1:
                        nextState = BS_STATE_2D_SWIM_IDLE;
                        break;
                    case 2:
                        nextState = 0x2B;
                        break;
                    case 0:
                        nextState = player_isStable(arg0) ? _badata_entrypoint_34(arg0) : _badata_entrypoint_24(arg0);
                        break;
                    default:
                        break;
                }
            }
            baphysics_set_target_horizontal_velocity(arg0, 0.0f);
            func_8009BA9C(arg0, NULL);
            break;
        case 0x25:
            result = 2;
            nextState = _badata_entrypoint_32(arg0);
            break;
        case 0x93:
            _bafpctrl_entrypoint_19(arg0);
            result = 2;
            break;
        case 0x8A:
            func_80094574(arg0, arg0->unkC0->unk18);
            result = 2;
            break;
        case 0x38:
            result = 2;
            nextState = 0xB5;
            break;
        case 0x59:
            _basquash_entrypoint_3(arg0, 1);
            nextState = func_80099730(arg0, 0);
            break;
        case 0x5A:
            _basquash_entrypoint_3(arg0, 1);
            nextState = func_80099730(arg0, 1);
            break;
        case 0x9A:
            _basquash_entrypoint_3(arg0, 1);
            break;
        case 0x5B:
            _basquash_entrypoint_3(arg0, 2);
            nextState = func_80099730(arg0, 0);
            break;
        case 0x5C:
            _basquash_entrypoint_3(arg0, 2);
            nextState = func_80099730(arg0, 1);
            break;
        case 0xF:
            baflag_set(arg0, 6);
            nextState = func_8009F354(arg0);
            result = 2;
            break;
        case 0x30:
            player_affectCurrentHealth(arg0, -999);
            baflag_set(arg0, 6);
            nextState = func_8009F354(arg0);
            result = 2;
            break;
        case 0x37:
            nextState = _badrone_entrypoint_27(arg0);
            result = 2;
            break;
        case 0x2A:
            result = 2;
            nextState = func_8009F354(arg0);
            baflag_set(arg0, 0x14);
            break;
        case 0x49:
            baflag_set(arg0, 2);
            result = 2;
            break;
        case 0x4A:
            baflag_set(arg0, 1);
            result = 2;
            break;
        case 0x61:
            _bsfirstp_entrypoint_26(arg0);
            return;
        case 0x8B:
            nextState = 0x42;
            result = 2;
            break;
        case 0x62:
            func_800A3544(arg0, 1);
            func_8009337C(arg0, 0);
            result = 2;
            break;
        case 0x63:
            func_800A3544(arg0, 0);
            func_8009337C(arg0, 1);
            result = 2;
            break;
        case 0x66:
            func_8008ED88(arg0, arg0->unkC0->unk8, arg0->unkC0->unk14);
            result = 2;
            break;
        case 0x67:
            _bainvisible_entrypoint_5(arg0, arg0->unkC0->unk0);
            result = 2;
            break;
        case 0x7D:
            if (arg0->deathmatch != NULL) {
                _badeathmatch_entrypoint_5(arg0, _badeathmatch_entrypoint_4(arg0->unkC0->unk18), arg0->unkC0->unk1C);
            } else {
                inventory_addValue(arg0->unkC0->unk18, arg0->unkC0->unk1C);
            }
            result = 2;
            break;
        case 0x8C:
            func_800956B8(arg0);
            break;
        default:
            break;
    }
    func_8009E830(arg0, result);
    bs_setState(arg0, nextState);
}
#endif

#ifndef NONMATCHING
#else
void func_8009AB78(PlayerState *arg0) {
    s32 transformation = player_getTransformation(arg0);
    s32 result = 1;
    BanjoStateId nextState = BS_STATE_0_INVALID;

    switch (func_8009E6EC(arg0)) {
        case 8:
            nextState = 0x3C;
            result = 2;
            break;
        case 0x12:
            if ((baflag_isFalse(arg0, BA_FLAG_F) != 0) && (bastatetimer_isDone(arg0, 0) != 0)
                && ((transformation == TRANSFORM_1_BK) || (transformation == TRANSFORM_A_BANJO))) {
                result = 2;
                func_8008F6B8(arg0, func_8008E9AC(arg0));
            }
            break;
        default:
            _bahold_entrypoint_4(arg0);
            func_80099B94(arg0);
            return;
    }
    bs_setState(arg0, nextState);
    func_8009E830(arg0, result);
}
#endif

#ifndef NONMATCHING
#else
void func_8009AC6C(PlayerState *arg0) {
    s32 i;

    arg0->unkC0->unk18 = 0;
    arg0->unkC0->unk14 = NULL;
    ml_vec3f_clear(arg0->unkC0->unk8);
    for (i = 1; i < BA_UNKNOWN_C0_COUNT; i++) {
        arg0->unkC0[i].unk24 = 0;
    }
}
#endif

void func_8009ACF4(PlayerState* arg0, f32 arg1) {
    arg0->unkC0->unk0 = arg1;
}
void func_8009AD04(PlayerState* arg0, f32 arg1) {
    arg0->unkC0->unk4 = arg1;
}

void func_8009AD14(PlayerState* arg0, Unk80132ED0* arg1) {
    arg0->unkC0->unk14 = arg1;
}

void func_8009AD20(PlayerState* arg0, s32 arg1) {
    arg0->unkC0->unk18 = arg1;
}

void func_8009AD2C(PlayerState* arg0, s32 arg1) {
    arg0->unkC0->unk1C = arg1;
}

void func_8009AD38(PlayerState* arg0, s32 arg1) {
    arg0->unkC0->unk20 = arg1;
}

#ifndef NONMATCHING
#else
void func_8009AD44(PlayerState *arg0, f32 *arg1) {
    ml_vec3f_copy(arg0->unkC0->unk8, arg1);
}
#endif
