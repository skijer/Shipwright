#include "../../../../port/generated/entrypoints.h"
#undef _basub_entrypoint_0
#define basub_entrypoint_0 basub_entrypoint_0_shared
#undef _basub_entrypoint_1
#define basub_entrypoint_1 basub_entrypoint_1_shared
#undef _basub_entrypoint_2
#define basub_entrypoint_2 basub_entrypoint_2_shared
#undef _basub_entrypoint_3
#define basub_entrypoint_3 basub_entrypoint_3_shared
#define basub_entrypoint_4 basub_entrypoint_4_shared
#undef _basub_entrypoint_5
#define basub_entrypoint_5 basub_entrypoint_5_shared
#define basub_entrypoint_6 basub_entrypoint_6_shared
#define basub_entrypoint_7 basub_entrypoint_7_shared
#undef _basub_entrypoint_8
#define basub_entrypoint_8 basub_entrypoint_8_shared
#undef _basub_entrypoint_9
#define basub_entrypoint_9 basub_entrypoint_9_shared
#undef _basub_entrypoint_10
#define basub_entrypoint_10 basub_entrypoint_10_shared
#undef _basub_entrypoint_11
#define basub_entrypoint_11 basub_entrypoint_11_shared
#undef _basub_entrypoint_12
#define basub_entrypoint_12 basub_entrypoint_12_shared
#undef _basub_entrypoint_13
#define basub_entrypoint_13 basub_entrypoint_13_shared
#undef _basub_entrypoint_14
#define basub_entrypoint_14 basub_entrypoint_14_shared
#undef _basub_entrypoint_15
#define basub_entrypoint_15 basub_entrypoint_15_shared

#include "../../../include/ba/sub.h"
#include "../../../include/ba/egg/cursor.h"
#include "../../../include/ba/egg/fire.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/ch/baddiesetup.h"
#include "../../../include/core2/1E68670.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1E9A960.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECD170.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1EDA900.h"
#include "../../../include/core2/1EE7080.h"
#include "../../../include/player.h"

extern s32 D_80800C10_basub[];
extern s32 D_80800C24_basub[];
extern s32 D_80800C30_basub[];

static BaSub* basub_getMem(PlayerState* self) {
    return self->sub;
}

s32 basub_entrypoint_0(void) {
    return sizeof(BaSub);
}

void func_80800008_basub(PlayerState* self, s32 next_state) {
    BaSub* sub = basub_getMem(self);

    switch (next_state) {
        case 1:
            if (sub->unk5D == 2) {
                sub->unk5E = 0;
                sub->unk54 = sub->unk60 - sub->unk64;
            }
            break;
        case 2:
            if (sub->unk5D == 1) {
                sub->unk5C = sub->unk5F - 1;
            } else {
                sub->unk5C--;
            }
            sub->unk54 += sub->unk64;
            func_80800834_basub(self);
            break;
        default:
            break;
    }
    sub->unk5D = next_state;
}

void func_808000CC_basub(PlayerState* self) {
    BaSub* sub = basub_getMem(self);

    sub->unk58 = 0.0f;
    sub->unk5E = 0;
    sub->unk54 = 0.0f;
    sub->unk5D = 0;
    func_80800008_basub(self, 1);
}

void func_80800110_basub(PlayerState* self) {
    BaSub* sub = basub_getMem(self);
    f32 delta;

    delta = time_getDelta();
    if (sub->unk58 > 0.0f) {
        sub->unk58 -= delta;
        if (sub->unk58 <= 0.0f) {
            sub->unk5E = 0;
        }
    }
    switch (sub->unk5D) {
        case 1:
            if (sub->unk54 > 0.0f) {
                sub->unk54 -= delta;
            }
            if ((sub->unk54 <= 0.0f) && (sub->unk5E != 0)) {
                func_80800008_basub(self, 2);
            }
            break;
        case 2:
            sub->unk54 -= delta;
            if (sub->unk54 <= 0.0f) {
                if ((sub->unk5C != 0) && (sub->unk5E != 0)) {
                    func_80800008_basub(self, 2);
                } else {
                    func_80800008_basub(self, 1);
                }
            }
            break;
        default:
            break;
    }
}

void func_80800254_basub(PlayerState* self, Unk80132ED0* torpedo) {
    BaSub* sub = basub_getMem(self);
    s32 i;

    for (i = 0; i < BA_SUB_TORPEDO_MAX; i++) {
        if (sub->unk2C[i] == NULL) {
            sub->unk2C[i] = torpedo;
            sub->unk28++;
            return;
        }
    }
}

void func_80800358_basub(PlayerState* self, Unk80132ED0* torpedo) {
    BaSub* sub = basub_getMem(self);
    s32 i;

    for (i = 0; i < BA_SUB_TORPEDO_MAX; i++) {
        if (sub->unk2C[i] == torpedo) {
            sub->unk2C[i] = NULL;
            sub->unk28--;
            return;
        }
    }
}

void func_80800458_basub(PlayerState* self, ActorEventId event) {
    s32 i;

    for (i = 0; i < BA_SUB_TORPEDO_MAX; i++) {
        Unk80132ED0* torpedo = basub_getMem(self)->unk2C[i];

        if (torpedo != NULL) {
            func_8010114C(torpedo, event, self->unk184);
        }
    }
}

void func_808004C8_basub(PlayerState* self) {
    BaSub* sub = basub_getMem(self);
    s32 i;

    for (i = 0; i < BA_SUB_TORPEDO_MAX; i++) {
        sub->unk2C[i] = NULL;
    }
    sub->unk28 = 0;
}

void basub_entrypoint_1(PlayerState* self) {
    func_80800458_basub(self, 5);
}

f32 basub_entrypoint_2(PlayerState* self) {
    BaSub* sub = basub_getMem(self);

    if (sub->unk4 > 0.0f) {
        return sub->unk0;
    }
    return 0.0f;
}

void basub_entrypoint_3(PlayerState* self, f32 value, f32 duration) {
    BaSub* sub = basub_getMem(self);

    if (sub->unk4 > 0.0f) {
        return;
    }
    sub->unk0 = value;
    sub->unk4 = duration;
    sub->unk8 = sub->unk4;
}

void basub_entrypoint_4(s32 player_id) {
    _chping_entrypoint_0(character_getPlayerState(player_id)->unk184);
}

void basub_entrypoint_5(PlayerState* self) {
    BaSub* sub = basub_getMem(self);

    if (sub->unk1C == 0.0f) {
        sub->unk1C = 3.0f;
        func_8009DB04(self, 0x52A, 1.0f, 0x7FFF);
        _chbaddiesetup_entrypoint_1(_basub_entrypoint_4, self->unk184);
    }
}

void basub_entrypoint_6(Unk80132ED0* torpedo, s32 event, s32 player_id) {
    f32 position[3];
    PlayerState* player;

    player = character_getPlayerState(player_id);
    if (event == 5) {
        func_8008F880(torpedo, position);
        func_8010D930(6, -1, position, D_80800C10_basub);
    }
    func_80800358_basub(player, torpedo);
}

void basub_entrypoint_7(s32 player_id, s32 arg1) {
    PlayerState* player;
    f32 target[3];
    f32 origin[3];
    f32 velocity[3];
    s32 has_target;
    s32 is_aiming;
    f32 pitch;

    player = character_getPlayerState(player_id);
    has_target = func_80092CDC(player, target, 5);
    is_aiming = func_80092EB0(player);
    if ((has_target != 0) && (is_aiming != 0)) {
        func_800F3BD0(player, 5, origin);
        pitch = func_8009BFCC(player);
        func_800EEC30(velocity, -pitch, yaw_get(player), basub_getMem(player)->unk68);
    } else {
        _baeggfire_entrypoint_3(player, origin, velocity);
        ml_vec3f_set_length(velocity, 100.0f);
        ml_vec3f_sum(target, origin, velocity);
        ml_vec3f_set_length(velocity, basub_getMem(player)->unk68);
        _baeggcursor_entrypoint_8(player);
    }
    basub_getMem(player)->unk5E--;
    func_80800254_basub(player, _chtorpedo_entrypoint_0(target, origin, velocity, _basub_entrypoint_6, player->unk184, player_getWaterHeight(player)));
}

void basub_entrypoint_8(PlayerState* self, f32 arg1) {
    BaSub* sub = basub_getMem(self);

    if ((sub->unk28 + sub->unk5E) < 10) {
        sub->unk5E++;
        sub->unk58 = 0.35f;
    }
}

void func_80800834_basub(PlayerState* self) {
    f32 position[3];

    player_getCoords(self, position);
    func_8010D930(0xB, -1, position, D_80800C24_basub);
    _chbaddiesetup_entrypoint_2(_basub_entrypoint_7, (Unk80132ED0*)self->unk184, 0);
}

void basub_entrypoint_9(PlayerState* self) {
    func_80800458_basub(self, 0x2C);
    func_800C2FDC(basub_getMem(self)->unkC);
    basub_getMem(self)->unkC = 0;
    _bawobble_entrypoint_2(self);
}

void basub_entrypoint_10(PlayerState* self) {
    BaSub* sub = basub_getMem(self);

    _bawobble_entrypoint_3(self);
    func_808000CC_basub(self);
    sub->unk0 = 0.0f;
    sub->unk8 = 0.0f;
    sub->unk4 = sub->unk8;
    sub->unkC = func_8009D454(self, 0, D_80800C30_basub);
    sub->unk10 = 1.0f;
    sub->unk18 = 0.0f;
    sub->unk14 = sub->unk18;
    sub->unk1C = 0.0f;
    sub->unk20 = 0.0f;
    sub->unk24 = 0.0f;
    func_808004C8_basub(self);
    basub_entrypoint_15(self, 0);
}

void basub_entrypoint_11(PlayerState* self, f32 arg1) {
    basub_getMem(self)->unk10 = arg1;
}

void basub_entrypoint_12(PlayerState* self, f32 arg1) {
    basub_getMem(self)->unk18 = arg1;
}

void basub_entrypoint_13(PlayerState* self, f32 arg1) {
    basub_getMem(self)->unk24 = arg1;
}

void basub_entrypoint_14(PlayerState* self) {
    BaSub* sub = basub_getMem(self);
    f32 delta;
    Unkfunc_800E0960_1* model;
    f32 position[3];

    delta = time_getDelta();
    model = func_80092AD8(self);
    func_800E0AF0(model, 1.0f);
    ml_timer_update(&sub->unk4, delta);
    sub->unk1C -= (delta < sub->unk1C) ? delta : sub->unk1C;
    sub->unk20 += sub->unk24 * delta;
    func_800E0AFC(model, 0x2A, 1.0f, 0.0f, 0.0f, sub->unk20);
    sub->unk14 = func_800F15F8(sub->unk14, sub->unk18, 450.0f * delta);
    func_800E0AFC(model, 0x41, 1.0f, sub->unk14, 0.0f, 0.0f);
    func_800E0AFC(model, 0x43, 1.0f, sub->unk14, 0.0f, 0.0f);
    player_getCoords(self, position);
    func_800C35E8(sub->unkC, position);
    func_800C33DC(sub->unkC, 0);
    func_800C368C(sub->unkC, 0);
    func_800C31DC(sub->unkC, sub->unk10);
    func_800C3BDC(sub->unkC);
    func_80800110_basub(self);
}

void basub_entrypoint_15(PlayerState* self, s32 is_upgraded) {
    BaSub* sub = basub_getMem(self);

    if (is_upgraded != 0) {
        sub->unk68 = 3000.0f;
        sub->unk5F = 6;
        sub->unk60 = 0.8f;
        sub->unk64 = 0.28f;
        return;
    }
    sub->unk68 = 1500.0f;
    sub->unk5F = 3;
    sub->unk60 = 0.8f;
    sub->unk64 = 0.28f;
}
