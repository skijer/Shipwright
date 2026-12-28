#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E75620.h"
#include "../../include/ba/statetimer.h"

s32 func_8009BD30() 
{
    return 0x1;
}

#ifndef NONMATCHING
#else
void func_8009BD38(PlayerState *arg0, s32 arg1) {
    *arg0->unkD4 = arg1;
}
#endif

#ifndef NONMATCHING
#else
s32 func_8009BD44(PlayerState *arg0) {
    return *arg0->unkD4;
}
#endif

#ifndef NONMATCHING
#else
void func_8009BD50(PlayerState *arg0) {
    *arg0->unkD4 = 0;
    func_8009BD38(arg0, 1);
    bastatetimer_clear(arg0, 4);
}
#endif

#ifndef NONMATCHING
#else
void func_8009BD88(PlayerState *arg0) {
    func_8009BDAC(arg0, 0.6f);
}
#endif

#ifndef NONMATCHING
#else
void func_8009BDAC(PlayerState *arg0, f32 arg1) {
    bastatetimer_set(arg0, 4, arg1);
    func_8009BD38(arg0, 3);
}
#endif

#ifndef NONMATCHING
#else
void func_8009BDE4(PlayerState *arg0) {
    if (bastatetimer_isDone(arg0, 4) != 0) {
        func_8009BD38(arg0, 1);
    }
}
#endif
