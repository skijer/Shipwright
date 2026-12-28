#include "../../../../port/generated/entrypoints.h"
#undef _bawandglow_entrypoint_0
#define bawandglow_entrypoint_0 bawandglow_entrypoint_0_shared
#define bawandglow_entrypoint_1 bawandglow_entrypoint_1_shared
#define bawandglow_entrypoint_2 bawandglow_entrypoint_2_shared
#undef _bawandglow_entrypoint_3
#define bawandglow_entrypoint_3 bawandglow_entrypoint_3_shared
#undef _bawandglow_entrypoint_4
#define bawandglow_entrypoint_4 bawandglow_entrypoint_4_shared
#undef _bawandglow_entrypoint_5
#define bawandglow_entrypoint_5 bawandglow_entrypoint_5_shared
#undef _bawandglow_entrypoint_6
#define bawandglow_entrypoint_6 bawandglow_entrypoint_6_shared
#undef _bawandglow_entrypoint_7
#define bawandglow_entrypoint_7 bawandglow_entrypoint_7_shared

#include "../../../include/ba/wandglow.h"
#include "../../../include/bs.h"
#include "../../../include/ch/baddiesetup.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core2/1E68670.h"

Unk80132ED0 *_chwandglow_entrypoint_0(s32 character_index, void (*on_free)(s32, s32));
void _chwandglow_entrypoint_1(Unk80132ED0 *glow, PlayerState *self);
void _chwandglow_entrypoint_2(Unk80132ED0 *glow);
void func_8008EEC4(PlayerState *self, f32 position[3], f32 radius, s32 arg3);

s32 bawandglow_entrypoint_0(void) {
    return sizeof(BaWandGlow);
}

void bawandglow_entrypoint_1(s32 arg0, s32 arg1) {
    PlayerState *self = character_getPlayerStateBounded(arg1);
    if (self != NULL) {
        self->wandglow->unkC = NULL;
    }
}


void bawandglow_entrypoint_2(s32 arg0) {
    PlayerState *self = character_getPlayerState(arg0);
    if (self->wandglow->unk10) {
        self->wandglow->unkC = _chwandglow_entrypoint_0(arg0, _bawandglow_entrypoint_1);
    }
}

void bawandglow_entrypoint_3(PlayerState *self, f32 radius) {
    if (self->wandglow->unkC != NULL) {
        func_8008F880(self->wandglow->unkC, self->wandglow->unk0);
    }
    func_8008EEC4(self, self->wandglow->unk0, radius, 0x27D);
}

void bawandglow_entrypoint_4(PlayerState *self) {
    self->wandglow->unk10 = 1;
    _chbaddiesetup_entrypoint_1(_bawandglow_entrypoint_2, self->unk184);
}

void bawandglow_entrypoint_5(PlayerState *self) {
    if (self->wandglow->unkC != NULL) {
        _chwandglow_entrypoint_1(self->wandglow->unkC, self);
    }
    self->wandglow->unk10 = 0;
    self->wandglow->unkC = NULL;
}

void bawandglow_entrypoint_6(PlayerState *self) {
    self->wandglow->unk10 = 0;
    self->wandglow->unkC = NULL;
    ml_vec3f_clear(self->wandglow->unk0);
}

void bawandglow_entrypoint_7(PlayerState *self) {
    if (self->wandglow->unkC != NULL) {
        _chwandglow_entrypoint_2(self->wandglow->unkC);
    }
}
