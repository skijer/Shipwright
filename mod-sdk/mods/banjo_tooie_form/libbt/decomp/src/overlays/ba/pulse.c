#include "../../../../port/generated/entrypoints.h"
#undef _bapulse_entrypoint_0
#define bapulse_entrypoint_0 bapulse_entrypoint_0_shared
#undef _bapulse_entrypoint_1
#define bapulse_entrypoint_1 bapulse_entrypoint_1_shared
#undef _bapulse_entrypoint_2
#define bapulse_entrypoint_2 bapulse_entrypoint_2_shared
#undef _bapulse_entrypoint_3
#define bapulse_entrypoint_3 bapulse_entrypoint_3_shared
#undef _bapulse_entrypoint_4
#define bapulse_entrypoint_4 bapulse_entrypoint_4_shared

#include "../../../include/ba/pulse.h"

s32 bapulse_entrypoint_0() 
{
	return sizeof(ba_unknown_E8_s);
}

f32 bapulse_entrypoint_1(PlayerState* self)
{
	return ml_map_f(self->unkE8->unk8, 0.0f, self->unkE8->unk4, 0.0f, 1.0f);
}

void bapulse_entrypoint_2(PlayerState* self) {}

void bapulse_entrypoint_3(PlayerState* self, f32 arg1, f32 arg2) {
	self->unkE8->unk0 = 0;
	self->unkE8->unk8 = arg1;
	self->unkE8->unk4 = arg2;
}

void bapulse_entrypoint_4(PlayerState* self) {
	f32 temp_f0;

	temp_f0 = time_getDelta();
	if (self->unkE8->unk0 == 0)
	{
		self->unkE8->unk8 = (f32)(self->unkE8->unk8 + temp_f0);
		if (self->unkE8->unk4 <= self->unkE8->unk8)
		{
			self->unkE8->unk8 = (f32)(self->unkE8->unk4 - ml_remainder_f(self->unkE8->unk8, self->unkE8->unk4));
			self->unkE8->unk0 = 1;
		}
	}
	else
	{
		self->unkE8->unk8 = (f32)(self->unkE8->unk8 - temp_f0);
		if (self->unkE8->unk8 < 0.0f)
		{
			self->unkE8->unk8 = ml_remainder_f(-self->unkE8->unk8, self->unkE8->unk4);
			self->unkE8->unk0 = 0;
		}
	}
}
