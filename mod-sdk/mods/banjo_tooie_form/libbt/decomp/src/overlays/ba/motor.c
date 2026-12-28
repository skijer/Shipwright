#include "../../../../port/generated/entrypoints.h"
#undef _bamotor_entrypoint_0
#define bamotor_entrypoint_0 bamotor_entrypoint_0_shared
#undef _bamotor_entrypoint_1
#define bamotor_entrypoint_1 bamotor_entrypoint_1_shared
#undef _bamotor_entrypoint_2
#define bamotor_entrypoint_2 bamotor_entrypoint_2_shared
#undef _bamotor_entrypoint_3
#define bamotor_entrypoint_3 bamotor_entrypoint_3_shared

#include "../../../include/ba/motor.h"

void bamotor_entrypoint_0(PlayerState* self, f32 arg1, f32 arg2) {
	func_80018820(bakey_getControllerIndex(self), arg1, arg2);
}

void bamotor_entrypoint_1(PlayerState* self, f32 arg1, f32 arg2, f32 arg3) {
	func_800187B4(bakey_getControllerIndex(self), arg1, arg2, arg3);
}

void bamotor_entrypoint_2(PlayerState* self, f32 arg1, f32 arg2, f32 arg3) {
	func_800187E8(bakey_getControllerIndex(self), arg1, arg2, arg3);
}

void bamotor_entrypoint_3(PlayerState* self, f32 arg1, f32 arg2, f32 arg3, f32 arg4, f32 arg5, f32 arg6) {
	func_80018854(bakey_getControllerIndex(self), arg1, arg2, arg3, arg4, arg5, arg6);
}


