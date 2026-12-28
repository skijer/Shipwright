#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E76CC0.h"
#include "../../include/core2/1E77A20.h"
#include "../../include/core2/1EB5980.h"
#include "../../include/core2/1E78170.h"
#include "../../include/core2/1E75920.h"
#include "../../include/core2/1E9F060.h"

extern s16 D_80119208[];
extern f32 D_8012538C;
extern f32 D_80125390;
extern f32 D_80125394;
extern f32 D_80125398;
extern f32 D_8012539C;
void func_800C431C(u8, s32);

s32 func_8009D3D0() 
{
    return 0x20;
}

s32 func_8009D3D8(PlayerState* arg0)
{
    return func_8009E674(arg0,0x2);
}







#ifndef NONMATCHING
#else
void func_8009D7A4(PlayerState *arg0, f32 arg1, f32 arg2) {
    func_8009DF18(arg0, D_80119208[arg0->unk104->unk18], rand_fBounded(arg1, arg2), 0x61A8);
    arg0->unk104->unk18++;
    if (arg0->unk104->unk18 >= 3) {
        arg0->unk104->unk18 = 0;
    }
}
#endif


#ifndef NONMATCHING
#else
void func_8009D874(PlayerState *arg0) {
    func_8009DE38(arg0, 0x442E, 1.117f);
}
#endif





#ifndef NONMATCHING
#else
void func_8009DAAC(s32 *arg0, f32 *arg1) {
    s32 temp_v0 = *arg0;

    *arg0 = temp_v0 & 0xFFF;
    if (((temp_v0 & ~0xFFF) == 0x4000) && (bs_getDragonKazooieState() != 0)) {
        *arg1 -= D_8012538C;
    }
}
#endif

#ifndef NONMATCHING
#else
void func_8009DB04(PlayerState *arg0, s32 arg1, f32 arg2, s32 arg3) {
    f32 sp24[3];

    func_8009DAAC(&arg1, &arg2);
    player_getCoords(arg0, sp24);
    if (func_8009D3D8(arg0) != 0) {
        func_800C4208(arg1, arg2, arg3, sp24, 250.0f, D_80125390);
        return;
    }
    func_800C4244(arg1, arg2, arg3, sp24, 250.0f, D_80125394);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DBB0(PlayerState *arg0, s32 arg1, f32 arg2, f32 arg3, s32 arg4) {
    func_8009DB04(arg0, arg1, rand_fBounded(arg2, arg3), arg4);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DBF0(PlayerState *arg0, s32 arg1, f32 arg2) {
    f32 sp24[3];

    func_8009DAAC(&arg1, &arg2);
    player_getCoords(arg0, sp24);
    if (func_8009D3D8(arg0) != 0) {
        func_800C4208(arg1, arg2, 0x55F0, sp24, 250.0f, D_80125398);
        return;
    }
    func_800C4244(arg1, arg2, 0x55F0, sp24, 250.0f, D_8012539C);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DC98(PlayerState *arg0, s32 arg1, f32 arg2, f32 arg3) {
    func_8009DBB0(arg0, arg1, arg2, arg3, 0x55F0);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DCCC(PlayerState *arg0, u8 channel, s32 arg2, f32 arg3, s32 arg4) {
    f32 sp24[3];

    func_8009DAAC(&arg2, &arg3);
    player_getCoords(arg0, sp24);
    func_800C2E40(channel);
    func_800C431C(channel, 0);
    func_800C3418(channel, func_8009D3D8(arg0) != 0);
    if (arg0->unk104->unk1C != 0) {
        func_800C35E8(channel, sp24);
    } else {
        func_800C368C(channel, 0);
    }
    func_800C33DC(channel, 0);
    func_800C330C(channel, 3);
    func_800C301C(channel, arg2);
    func_800C31DC(channel, arg3);
    func_800C3058(channel, arg4);
    func_800C3BDC(channel);
}
#endif


#ifndef NONMATCHING
#else
void func_8009DDDC(PlayerState *arg0) {
    f32 sp1C[3];

    player_getCoords(arg0, sp1C);
    func_800C35E8(arg0->unk104->unk3, sp1C);
}
#endif


#ifndef NONMATCHING
#else
void func_8009DE38(PlayerState *arg0, s32 arg1, f32 arg2) {
    func_8009DCCC(arg0, arg0->unk104->unk2, arg1, arg2, 0x55F0);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DE74(PlayerState *arg0, s32 arg1, f32 arg2, f32 arg3) {
    func_8009DCCC(arg0, arg0->unk104->unk2, arg1, rand_fBounded(arg2, arg3), 0x55F0);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DEC0(PlayerState *arg0, s32 arg1, f32 arg2, f32 arg3, s32 arg4, s32 arg5) {
    f32 volume = rand_fBounded(arg2, arg3);

    func_8009DCCC(arg0, arg0->unk104->unk2, arg1, volume, rand_iBounded(arg4, arg5));
}
#endif

#ifndef NONMATCHING
#else
void func_8009DF18(PlayerState *arg0, s32 arg1, f32 arg2, s32 arg3) {
    func_8009DCCC(arg0, arg0->unk104->unk2, arg1, arg2, arg3);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DF58(PlayerState *arg0, s32 arg1, f32 arg2) {
    func_8009DCCC(arg0, arg0->unk104->unk3, arg1, arg2, 0x55F0);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DF94(PlayerState *arg0, s16 arg1, f32 arg2, s32 arg3) {
    func_8009DCCC(arg0, arg0->unk104->unk3, arg1, arg2, arg3);
}
#endif

#ifndef NONMATCHING
#else
void func_8009DFD4(PlayerState *arg0, s32 arg1, f32 arg2, f32 arg3, s32 arg4, s32 arg5) {
    f32 volume = rand_fBounded(arg2, arg3);

    func_8009DCCC(arg0, arg0->unk104->unk3, arg1, volume, rand_iBounded(arg4, arg5));
}
#endif


#ifndef NONMATCHING
#else
void func_8009E058(PlayerState *arg0) {
    func_8009DF18(arg0, 0x417, 0.8f, 0x4650);
}
#endif

#ifndef NONMATCHING
#else
void func_8009E084(PlayerState *arg0) {
    func_8009DF18(arg0, 0x417, 1.0f, 0x36B0);
}
#endif

#ifndef NONMATCHING
#else
void func_8009E0AC(PlayerState *arg0, s32 arg1) {
    arg0->unk104->unk1C = arg1;
}
#endif


#ifndef NONMATCHING
#else
void func_8009E0DC(PlayerState *arg0) {
    func_800C3CE8(arg0->unk104->unk2);
}
#endif

#ifndef NONMATCHING
#else
void func_8009E100(PlayerState *arg0) {
    func_800C3CE8(arg0->unk104->unk3);
}
#endif
