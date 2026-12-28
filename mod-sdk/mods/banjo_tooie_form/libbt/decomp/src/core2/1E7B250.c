#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E7B250.h"

s32 func_800A1960() 
{
    return 0x10;
}




#ifndef NONMATCHING
#else
void func_800A2018(PlayerState *arg0, s32 arg1) {
    if (arg1 == -1) {
        arg0->unk108[0] = arg0->unk108[1];
        return;
    }
    if (arg1 != arg0->unk108[0]) {
        arg0->unk108[1] = arg0->unk108[0];
        arg0->unk108[0] = arg1;
    }
}
#endif

void func_800A2058(PlayerState* self)
{
}
