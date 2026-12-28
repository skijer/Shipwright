#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E71B00.h"

s32 func_80098210() 
{
    return 0x30;
}



void func_80098480(PlayerState* self, s32 arg1, s32 arg2) {
    self->unkAC->unk28 = arg1;
    self->unkAC->unk2A = arg2;
}




void func_80098520(PlayerState* self, f32 arg1) {
    self->unkAC->unk2C = arg1;
}
s32 func_80098530() 
{
    return 0x34;
}



f32 func_800985B8(PlayerState* self) {
    return self->unkE0->unk4;
}


f32 func_80098610(PlayerState* self) {
    return self->unkE0->unk30;
}

s32 func_8009861C(PlayerState* self) {
    return self->unkE0->unk2E;
}

f32 func_80098628(PlayerState* self) {
    return self->unkE0->unk18;
}

s32 func_80098634(PlayerState* self) {
    return self->unkE0->unk2F;
}

s32 func_80098640(PlayerState* self) {
    return self->unkE0->unk2D;
}

f32 func_8009864C(PlayerState* self) {
    return self->unkE0->unk10;
}




#ifndef NONMATCHING
#else
void func_800987CC(PlayerState *arg0) {
    arg0->unkE0->unk28 = ml_max_f(arg0->unkE0->unk28 - time_getDelta(), 0.0f);
    if ((arg0->unkE0->unk2C != 0) && (ability_getValue(ABILITY_05_BK_CLIMB_TREES) != 0)) {
        func_8009E7C8(arg0, 0xC);
    }
    arg0->unkE0->unk2C = 0;
}
#endif

#ifndef NONMATCHING
#else
extern f32 D_80124E20;

void func_80098840(PlayerState *arg0) {
    arg0->unkE0->unk2C = 0;
    ml_vec3f_copy(arg0->unkE0->unk1C, &arg0->unkE0->unk0);
    arg0->unkE0->unk28 = D_80124E20;
}
#endif
