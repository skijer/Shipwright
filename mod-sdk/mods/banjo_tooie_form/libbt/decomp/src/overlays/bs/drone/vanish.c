#include "../../../../../port/generated/entrypoints.h"
#undef _bsdronevanish_entrypoint_0
#define bsdronevanish_entrypoint_0 bsdronevanish_entrypoint_0_shared
#undef _bsdronevanish_entrypoint_1
#define bsdronevanish_entrypoint_1 bsdronevanish_entrypoint_1_shared
#undef _bsdronevanish_entrypoint_2
#define bsdronevanish_entrypoint_2 bsdronevanish_entrypoint_2_shared

#include "../../../../include/bs/drone/vanish.h"
#include "../../../../include/ba/anim.h"
#include "../../../../include/ba/data.h"
#include "../../../../include/ba/playerstate.h"
#include "../../../../include/ba/statemem.h"
#include "../../../../include/ba/timer.h"
#include "../../../../include/ba/yaw.h"
#include "../../../../include/bs.h"
#include "../../../../include/bs/state.h"
#include "../../../../include/ch/clockworkmouse.h"
#include "../../../../include/core2/1E6B900.h"
#include "../../../../include/core2/1E6F080.h"
#include "../../../../include/core2/1E77A20.h"
#include "../../../../include/core2/1E78BF0.h"
#include "../../../../include/core2/1E8DFA0.h"
#include "../../../../include/core2/1E93440.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/core2/1ECD170.h"
#include "../../../../include/core2/1ED4E30.h"
#include "../../../../include/physicstypes.h"

extern s32 D_80800560_bsdronevanish[];
extern s32 D_8080056C_bsdronevanish[];
extern s32 D_80800578_bsdronevanish[];

void func_800FC618(s32 arg0, s32 arg1);
void func_80092EBC(PlayerState *self, s32 alpha);

static BsDroneVanish *bsdronevanish_get(PlayerState *self) {
    return self->stateMemory;
}

void func_80800000_bsdronevanish(PlayerState *self, s32 substate) {
    switch (substate) {
        case 1:
            _batimer_set(self, 0, 0.3f);
            break;

        case 2:
            func_800FC618(0x1C, -1);
            func_800FCA90(0x1C);
            _batimer_set(self, 0, 0.4f);
            break;

        case 3:
            func_80093370(self, 0);
            func_800FCAE0(0x1C, 0, 0x7D0);
            _batimer_set(self, 0, 2.0f);
            break;

        default:
            break;
    }
    bsdronevanish_get(self)->substate = substate;
}

void func_808000CC_bsdronevanish(PlayerState *self) {
    f32 position[3];

    player_getCoords_Dupe(self, position);
    func_800BABB8(bsdronevanish_get(self)->sparkleEmitter, position, NULL, 1.0f, D_80800560_bsdronevanish);
    func_800BABB8(bsdronevanish_get(self)->smokeEmitter, position, NULL, 1.0f, D_80800560_bsdronevanish);
    position[1] += 130.0f;
    func_800BABB8(bsdronevanish_get(self)->sparkleEmitter, position, NULL, 1.0f, D_8080056C_bsdronevanish);
    func_800BABB8(bsdronevanish_get(self)->smokeEmitter, position, NULL, 1.0f, D_8080056C_bsdronevanish);
}

void func_8080019C_bsdronevanish(unkStruct800BA198 *emitter, enum asset_e sprite_id) {
    func_800BABB8(emitter, NULL, NULL, 1.0f, D_80800578_bsdronevanish);
    func_800BA3FC(emitter, sprite_id);
}

void func_808001E4_bsdronevanish(PlayerState *self) {
    func_800B5450(bsdronevanish_get(self)->sparkleEmitter);
    func_800B5450(bsdronevanish_get(self)->smokeEmitter);
}

void func_8080021C_bsdronevanish(PlayerState *self) {
    bsdronevanish_get(self)->spawnTimer = 0.0f;
    bsdronevanish_get(self)->unk8 = 0.0f;
    bsdronevanish_get(self)->unkC = 1.0f;
    bsdronevanish_get(self)->smokeEmitter = func_800B53A4(0x3C);
    func_8080019C_bsdronevanish(bsdronevanish_get(self)->smokeEmitter, 0x9E5);
    bsdronevanish_get(self)->sparkleEmitter = func_800B53A4(0x3C);
    func_8080019C_bsdronevanish(bsdronevanish_get(self)->sparkleEmitter, 0x9E2);
}

void func_808002A4_bsdronevanish(PlayerState *self) {
    bsdronevanish_get(self)->spawnTimer -= time_getDelta();
    while (bsdronevanish_get(self)->spawnTimer < 0.0f) {
        func_808000CC_bsdronevanish(self);
        bsdronevanish_get(self)->unk8 += 0.02f * bsdronevanish_get(self)->unkC;
        bsdronevanish_get(self)->spawnTimer += 0.02f;
    }
}

void bsdronevanish_entrypoint_0(PlayerState *self) {
    enum asset_e anim_id;
    f32 duration;

    _bastatemem_entrypoint_0(self, sizeof(BsDroneVanish));
    _badata_entrypoint_3(self, &anim_id, &duration);
    baanim_playForDuration_loopSmooth(self, anim_id, duration);
    func_8009FFD8(self, BAANIM_UPDATE_1_NORMAL, YAW_TYPE_1_DEFAULT, 3, BA_PHYSICS_7_FREEZE);
    func_800961AC(self, 6);
    func_8080021C_bsdronevanish(self);
    bsdronevanish_get(self)->substate = 0;
    func_80800000_bsdronevanish(self, 1);
}

void bsdronevanish_entrypoint_1(PlayerState *self) {
    BanjoStateId next_state = BS_STATE_0_INVALID;
    s32 is_timer_done;

    switch (bsdronevanish_get(self)->substate) {
        case 1:
            func_808002A4_bsdronevanish(self);
            if (_batimer_decrement(self, 0)) {
                func_80800000_bsdronevanish(self, 2);
            }
            break;

        case 2:
            func_808002A4_bsdronevanish(self);
            is_timer_done = _batimer_decrement(self, 0);
            func_80092EBC(self, ml_map_f(_batimer_get(self, 0), 0.0f, 0.4f, 0.0f, 255.0f));
            if (is_timer_done) {
                func_80800000_bsdronevanish(self, 3);
            }
            break;

        case 3:
            if (_batimer_decrement(self, 0)) {
                next_state = _badata_entrypoint_34(self);
            }
            break;

        default:
            break;
    }
    bs_setState(self, next_state);
}

void bsdronevanish_entrypoint_2(PlayerState *self) {
    func_808001E4_bsdronevanish(self);
    func_800961AC(self, 1);
    func_80092778(self);
    _bastatemem_entrypoint_1(self);
}
