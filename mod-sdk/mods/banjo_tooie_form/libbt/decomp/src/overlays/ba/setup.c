#include "../../../../port/generated/entrypoints.h"
#undef _basetup_entrypoint_0
#define basetup_entrypoint_0 basetup_entrypoint_0_shared
#define basetup_entrypoint_1 basetup_entrypoint_1_shared
#undef _basetup_entrypoint_2
#define basetup_entrypoint_2 basetup_entrypoint_2_shared
#undef _basetup_entrypoint_3
#define basetup_entrypoint_3 basetup_entrypoint_3_shared
#undef _basetup_entrypoint_4
#define basetup_entrypoint_4 basetup_entrypoint_4_shared

#include "../../../include/ba/setup.h"
#include "../../../include/abilities.h"
#include "../../../include/ba/data.h"
#include "../../../include/ba/drone.h"
#include "../../../include/ba/shoes.h"
#include "../../../include/ba/statetimer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/bs/state.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E78170.h"
#include "../../../include/core2/1E79FD0.h"
#include "../../../include/core2/1E7BFA0.h"
#include "../../../include/core2/1E831D0.h"
#include "../../../include/core2/1EA0210.h"
#include "../../../include/core2/1EA0690.h"
#include "../../../include/core2/1EB3750.h"
#include "../../../include/core2/1EB45C0.h"
#include "../../../include/core2/1EC3810.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECD170.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/gameflags.h"
#include "../../../include/gc/level.h"
#include "../../../include/gl/cutDll.h"
#include "../../../include/gs/propctrl.h"
#include "../../../include/maps.h"
#include "../../../include/transformations.h"

extern u8 D_8012762C;

void func_800A3544(PlayerState *self, s32 arg1);
void func_800F8D50(s32 player_index, enum transform_e transformation);
s32 func_800F8DA8(enum transform_e transformation);
void func_800F89E4(enum transform_e transformation, f32 position[3]);
f32 func_800F8A50(void);
s32 func_800F8B7C(void);
s32 func_800F99FC(void);
void func_800F44DC(PlayerState *self, s32 arg1);
void func_800F4A8C(s32 player_index, f32 position[3], f32 scale);
void _plcamera_entrypoint_13(s32 player_index, f32 yaw);
Prop *_gccubesearch_entrypoint_14(s32 marker_id, s32 arg1);
s32 _gemarkersDll_entrypoint_1(void);
s32 _gspropctrl_entrypoint_12(Prop *prop);
s32 _gspropctrl_entrypoint_13(Prop *prop);
s32 _sudeathmatch_entrypoint_0(s32 player_index, f32 position[3], f32 rotation[3]);
void _basetup_entrypoint_1(s32 arg0, s32 player_index);

s32 basetup_entrypoint_0(void) {
    return 0x4;
}

void func_80800008_basetup(PlayerState *self) {
    enum map_e map = map_getCurrent();
    s32 entrance = func_800EA090();

    if (func_800DB9B0()) {
        return;
    }
    if (!((map == MAP_13A_CCL_CENTRAL_CAVERN && entrance == 0xE) || (map == MAP_136_CCL_CLOUD_CUCKOOLAND && entrance == 0x1B))) {
        return;
    }
    if (flag_getValue(FLAG_327_UNK)) {
        func_800A0FF0(self);
    }
}

void func_80800080_basetup(PlayerState *self) {
    ShoeType shoe_type = _bashoes_entrypoint_1(self);

    if (!func_800F40EC(self)) {
        return;
    }
    switch (player_getTransformation(self)) {
        case TRANSFORM_1_BK:
            if (shoe_type == SHOETYPE_NO_SHOES || shoe_type == SHOETYPE_TURBO_TRAINER || shoe_type == SHOETYPE_CLAW_CLAMBER || shoe_type == SHOETYPE_SPRINGY_STEP) {
                _bashoes_entrypoint_6(self, 1);
            }
            break;

        case TRANSFORM_B_KAZOOIE:
            if (shoe_type == SHOETYPE_TURBO_TRAINER || shoe_type == SHOETYPE_CLAW_CLAMBER || shoe_type == SHOETYPE_SPRINGY_STEP) {
                _bashoes_entrypoint_6(self, SHOETYPE_NO_SHOES);
            }
            break;

        default:
            break;
    }
}

void func_80800140_basetup(f32 position[3]) {
    f32 start[3];
    f32 normal[3];

    ml_vec3f_copy(start, position);
    position[1] -= 1000.0f;
    func_800C6A7C(start, position, normal, 0x420025);
}

void func_80800194_basetup(PlayerState *self, f32 spawn_position[3], f32 marker_position[3]) {
    enum transform_e transformation = player_getTransformation(self);
    enum map_e map = map_getCurrent();
    s32 entrance = func_800EA090();

    if (func_800DB9B0()) {
        return;
    }
    if (!((map == MAP_112_TDL_TERRYDACTYLAND && entrance == 0xF) || (map == MAP_116_TDL_INSIDE_MOUNTAIN && entrance == 2))) {
        return;
    }
    if (transformation == TRANSFORM_12_TREXSMALL) {
        func_80800140_basetup(spawn_position);
        func_80800140_basetup(marker_position);
    }
}

void basetup_entrypoint_1(s32 arg0, s32 player_index) {
    PlayerState *self = character_getPlayerState(player_index);
    BanjoStateId next_state = _badata_entrypoint_35(self);
    s32 has_fast_entry = func_800EA068(8);

    switch (func_8009E958()) {
        case 1:
            if (has_fast_entry && ability_getValue(ABILITY_15_BREEGULL_BLASTER)) {
                next_state = BS_STATE_C8_FP_ENTER_SLOW;
            }
            break;

        case 9:
            next_state = has_fast_entry ? BS_STATE_CB_FP_ENTER_FAST : BS_STATE_C9_PUTTING_AWAY_FP_KAZOOIE;
            break;

        default:
            break;
    }
    func_800A3544(self, 0);
    bs_setState(self, next_state);
}

void func_808002D4_basetup(PlayerState *self) {
    bastatetimer_set(self, BA_STATE_TIMER_ID_2_LONGLEG, func_8009E97C());
    bastatetimer_set(self, BA_STATE_TIMER_ID_3_TURBO_TALON, func_8009E988());
    if (func_8009EA64()) {
        bs_setState(self, _badata_entrypoint_33(self));
    } else if (func_8009EA20()) {
        bs_setState(self, BS_STATE_11E);
    } else {
        func_80800008_basetup(self);
        bs_setState(self, _badata_entrypoint_35(self));
    }
    func_80800080_basetup(self);
}

static s32 basetup_isPossessingTransformation(enum transform_e transformation, s32 is_talon_torpedo_split) {
    switch (transformation) {
        case TRANSFORM_B_KAZOOIE:
            return is_talon_torpedo_split;

        case TRANSFORM_E_GOLDENGOLIATH:
        case TRANSFORM_11_CLOCKWORK:
            return TRUE;

        default:
            return FALSE;
    }
}

void func_80800394_basetup(PlayerState *self) {
    s32 is_talon_torpedo_split = bs_getSplitStatus() == SPLIT_STATE_TALON_TORPEDO;
    s32 is_restoring = func_8008DAA8(self);
    enum transform_e transformation = player_getTransformation(self);
    enum transform_e current_transformation;

    if (bs_getCurrentState(self) == BS_STATE_0_INVALID) {
        func_808002D4_basetup(self);
    }
    if (is_restoring) {
        if (basetup_isPossessingTransformation(transformation, is_talon_torpedo_split)) {
            func_800F8128(self->unk184);
        }
        return;
    }
    current_transformation = player_getTransformation(self);
    if (character_includedInTransformMask(character_getActiveIndex(), 0x10000)) {
        if (player_isSplitUp(self) && current_transformation == TRANSFORM_A_BANJO) {
            func_800F457C(self, 2);
        } else {
            bs_setState(self, _badrone_entrypoint_29(self));
        }
    } else if (is_talon_torpedo_split) {
        bs_setState(self, 0xED);
    } else {
        func_800F457C(self, 2);
    }
    if (func_800F8DA8(current_transformation)) {
        func_800F8D50(self->unk184, current_transformation);
    }
}

s32 func_80800534_basetup(PlayerState *self) {
    f32 position[3];

    if (func_800DB9B0() || _glcutDll_entrypoint_1()) {
        func_80800394_basetup(self);
        return TRUE;
    }
    if (!func_8008DAA8(self)) {
        func_80800394_basetup(self);
        if (!func_800F99FC() && !func_800F99E8() && func_800F8B7C() && player_isSplitUp(self)) {
            _plcamera_entrypoint_13(self->unk184, func_800F8A50());
        }
        return TRUE;
    }
    if (func_800F99FC()) {
        if (player_getTransformation(self) == TRANSFORM_A_BANJO) {
            func_808002D4_basetup(self);
        }
        return TRUE;
    }
    if (func_800F99E8()) {
        func_80800394_basetup(self);
        return TRUE;
    }
    if (func_800F8B7C() && player_isSplitUp(self)) {
        func_800F89E4(player_getTransformation(self), position);
        func_800F452C(self, position);
        yaw_setIdeal(self, func_800F8A50());
        yaw_applyIdeal(self);
        _plcamera_entrypoint_13(self->unk184, func_800F8A50());
        func_80800394_basetup(self);
        return TRUE;
    }
    if (func_8009EA64()) {
        func_80800394_basetup(self);
        return TRUE;
    }
    return FALSE;
}

Prop *func_808006F0_basetup(void) {
    return _gccubesearch_entrypoint_14(_gemarkersDll_entrypoint_1(), 0);
}

Prop *func_8080071C_basetup(s32 entrance) {
    s32 marker_id = 0x52;

    if (func_800A9C98(0x52)) {
        return NULL;
    }
    if (entrance > 0 && entrance < 0x29) {
        marker_id = entrance + 0x52;
    }
    return _gccubesearch_entrypoint_14(marker_id, 0);
}

enum transform_e func_80800778_basetup(PlayerState *self) {
    u8 transformation = func_8009E958();
    enum map_e map;

    if (transformation == 1) {
        if (func_800EA068(8) && ability_getValue(ABILITY_15_BREEGULL_BLASTER)) {
            transformation = 9;
        }
    } else if (transformation == 9 && map_getCurrent() == MAP_116_TDL_INSIDE_MOUNTAIN) {
        transformation = 1;
        func_8009EB18(0);
    }
    if (func_800EA068(0x40)) {
        map = map_getCurrent();
        if (map == MAP_182_MP_SUBMARINE) {
            transformation = 0xC;
        } else if (map == MAP_188_MP_BEE_HIVE) {
            transformation = 6;
        } else {
            transformation = 9;
        }
        func_8009E9D8(transformation);
    }
    return transformation;
}

static void basetup_clearUnk100(PlayerState *self) {
    self->setup[0] = -1;
}

void basetup_entrypoint_2(PlayerState *self) {
    Prop *marker;
    Prop *spawn_point;
    s32 entrance;
    f32 position[3];
    f32 rotation[3];
    f32 yaw;
    enum transform_e transformation;
    f32 spawn_position[3];
    f32 scale;

    if (player_getTransformation(self) == 4 || _gclevel_entrypoint_4(1)) {
        func_800F44DC(self, 0);
        return;
    }
    if (func_80800534_basetup(self)) {
        return;
    }
    entrance = func_800EA090();
    marker = func_808006F0_basetup();
    if (marker != NULL) {
        spawn_point = func_8080071C_basetup(entrance);
    } else if (_sudeathmatch_entrypoint_0(self->unk184, position, rotation)) {
        yaw = rotation[1];
        spawn_point = NULL;
    } else {
        func_800F44DC(self, 0);
        return;
    }
    transformation = func_80800778_basetup(self);
    if (transformation == TRANSFORM_9_FIRSTPERSON) {
        _bashoes_entrypoint_6(self, 1);
        func_8009EB0C(0.0f);
        if (spawn_point != NULL && !func_8009E994()) {
            transformation = func_8009E958();
        } else {
            func_800A3544(self, D_8012762C == 0x1B);
        }
    }
    player_setTransformation(self, transformation);
    func_80092778(self);
    func_800F44DC(self, 0);
    if (marker != NULL) {
        _gspropctrl_entrypoint_11(marker, position);
        yaw = _gspropctrl_entrypoint_12(marker);
    }
    func_800F44DC(self, 1);
    basetup_clearUnk100(self);
    if (func_8009EA4C() == 2) {
        if (func_800EA068(8) && ability_getValue(ABILITY_15_BREEGULL_BLASTER)) {
            func_8009EAD0(1);
        } else {
            yaw += 180.0f;
        }
    }
    yaw_setIdeal(self, yaw);
    yaw_applyIdeal(self);
    if (spawn_point == NULL) {
        func_800F452C(self, position);
        func_808002D4_basetup(self);
        return;
    }
    scale = 1.0f;
    if (func_800EA068(4)) {
        scale = _gspropctrl_entrypoint_13(spawn_point) * 0.1f;
    }
    _gspropctrl_entrypoint_11(spawn_point, spawn_position);
    func_80800194_basetup(self, spawn_position, position);
    func_800F452C(self, spawn_position);
    func_808002D4_basetup(self);
    func_800F497C(self->unk184);
    func_800F49D4(self->unk184, (BaDroneCallback)_basetup_entrypoint_1, self->unk184);
    func_800F4A8C(self->unk184, position, scale);
}

void basetup_entrypoint_3(PlayerState *self) {}

void basetup_entrypoint_4(PlayerState *self) {}
