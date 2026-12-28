#include "../../../../port/generated/entrypoints.h"
#undef _bashake_entrypoint_0
#define bashake_entrypoint_0 bashake_entrypoint_0_shared
#undef _bashake_entrypoint_1
#define bashake_entrypoint_1 bashake_entrypoint_1_shared

#include "../../../include/ba/shake.h"
#include "../../../include/ba/motor.h"
#include "../../../include/bs.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1EBAA10.h"

extern BaShakeStrength D_80800100_bashake[];
extern BaShakeDuration D_8080013C_bashake[];

void bashake_entrypoint_0(PlayerState *self, s32 strength_id, s32 duration_id) {
    f32 position[3];
    BaShakeStrength *strength;
    BaShakeDuration *duration;

    player_getCoords(self, position);
    duration = &D_8080013C_bashake[duration_id];
    strength = &D_80800100_bashake[strength_id];
    func_800E1610(0, strength->camera, duration->camera, position);
    _bamotor_entrypoint_1(self, strength->motorA, strength->motorB, duration->motor);
}

void bashake_entrypoint_1(PlayerState *self, s32 strength_id, s32 duration_id) {
    f32 position[3];

    player_getCoords(self, position);
    func_800E1610(0, D_80800100_bashake[strength_id].camera, D_8080013C_bashake[duration_id].camera, position);
}
