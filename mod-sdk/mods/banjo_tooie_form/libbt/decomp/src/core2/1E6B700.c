#include "../../../port/generated/entrypoints.h"

#include "../../include/common.h"
#include "../../include/core2/1E6B700.h"

s32 func_800DB9B0(void);
s32 func_800F8B70(void);
void func_800F9104(s32);
s32 func_80101238(s32, s32);
void func_800A05DC(PlayerState *);
s32 func_80091FE4(void);

s32 func_80091E10(void)
{
	return 0x4;
}

void func_80091E18(PlayerState* arg0) 
{
}

void func_80091E20(PlayerState *arg0) {
    arg0->unk48->depth = 0;
    func_80091E48(arg0, 0x7F);
}

void func_80091E48(PlayerState *arg0, s32 arg1) {
    arg0->unk48->masks[arg0->unk48->depth] = arg1;
    arg0->unk48->depth++;
}

void func_80091E6C(PlayerState *arg0) {
    arg0->unk48->depth--;
}

s32 func_80091E80(PlayerState *arg0, s32 arg1) {
    return arg1 == (arg0->unk48->masks[arg0->unk48->depth - 1] & arg1);
}

s32 func_80091EA0(void)
{
	return 0x1;
}

void func_80091EA8(PlayerState* arg0)
{
    func_80091F74(arg0,0);
}

void func_80091EC8(PlayerState *arg0) {
    *arg0->unk4C = 0;
    func_80091F74(arg0, 1);
}

void func_80091EF0(PlayerState *arg0) {
    if (func_80091FE4() != 0) {
        func_80091F74(arg0, 3);
        return;
    }
    func_80091F74(arg0, 2);
}

void func_80091F30(PlayerState *arg0) {
    if ((*arg0->unk4C == 2) && (func_80091FE4() != 0)) {
        func_80091F74(arg0, 3);
    }
}

void func_80091F74(PlayerState *arg0, s32 arg1) {
    if (arg1 == 3) {
        if (func_800F8B70() == 0) {
            func_800F9104(1);
            if (func_80101238(0x96, arg0->unk184) == 0) {
                func_800A05DC(arg0);
            }
            *arg0->unk4C = arg1;
        }
    } else {
        *arg0->unk4C = arg1;
    }
}

s32 func_80091FE4(void) {
    return func_800DB9B0() == 0;
}
