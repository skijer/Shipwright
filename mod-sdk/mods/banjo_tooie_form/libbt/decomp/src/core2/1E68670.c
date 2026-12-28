#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E68670.h"

s32 func_8008ED80(void)
{
	return 0x1;
}


s32 func_8008EE04(s32 arg0, s32 arg1) {
	if (arg0 != 0)
	{
		return arg1;
	}
	return 0;
}










void func_8008F788(s32 arg0, s32 arg1) {
	inventory_incrementValue(func_800D1B34(arg1));
}


void func_8008F828(s32 arg0, s32 arg1) {
	inventory_getValue(func_800D1B34(arg1));
}

void func_8008F854(s32 arg0, s32 arg1)
{
	inventory_showValue(func_800D1B34(arg1));
}

void func_8008F880(Unk80132ED0* arg0, f32* arg1)
{
	ml_vec3f_copy(arg1, func_80106790(arg0)->position);
}
