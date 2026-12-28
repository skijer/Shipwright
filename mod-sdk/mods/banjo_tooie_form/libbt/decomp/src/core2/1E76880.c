#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E76880.h"
#include "../../include/ba/stick.h"
#include "../../include/ba/yaw.h"
#include "../../include/ba/roll.h"
#include "../../include/core1/1E2B200.h"
#include "../../include/core2/1ECA640.h"
#include "../../include/core2/1ECB0F0.h"
#include "../../include/core2/1ECB9F0.h"
#include "../../include/core2/1E6F080.h"
#include "../../include/core2/1E75710.h"

extern f32 D_80125350;

s32 func_8009CF90() 
{
    return 0x8;
}

#ifndef NONMATCHING
#else
void func_8009CF98(PlayerState *arg0) {
    yaw_init(arg0);
    arg0->unkFC->unk4 = 0.0f;
    arg0->unkFC->type = 0;
    func_8009D2D8(arg0, 1);
}
#endif

#ifndef NONMATCHING
#else
void func_8009CFD8(PlayerState *arg0, f32 arg1) {
    arg0->unkFC->unk4 = arg1;
}
#endif

#ifndef NONMATCHING
#else
void func_8009CFE8(PlayerState *arg0) {
    f32 stick_x;
    f32 var_f2;

    stick_x = bastick_getX(arg0);
    if (D_80125350 < mlAbsF(stick_x)) {
        var_f2 = func_800F1344(stick_x, 0.0f, 1.0f, 1.0f, 6.0f);
    } else {
        var_f2 = 0.0f;
    }
    yaw_setIdeal(arg0, yaw_getIdeal(arg0) + var_f2);
}
#endif

#ifndef NONMATCHING
#else
void func_8009D088(PlayerState *arg0) {
    f32 sp24;

    switch (arg0->unkFC->type) {
    case 1:
        if (bastick_distance(arg0) != 0.0f) {
            yaw_setIdeal(arg0, bastick_getAngleRelativeToBanjo(arg0));
        }
        yaw_update(arg0);
        return;
    case 5:
        if (bastick_distance(arg0) != 0.0f) {
            yaw_setIdeal(arg0, bastick_getAngleRelativeToBanjo(arg0) + 180.0f);
        }
        yaw_update(arg0);
        return;
    case 3:
        yaw_update(arg0);
        return;
    case 6:
        func_8009CFE8(arg0);
        yaw_update(arg0);
        return;
    case 4:
        if (bastick_distance(arg0) != 0.0f) {
            yaw_setIdeal(arg0, bastick_getAngleRelativeToBanjo(arg0));
            yaw_set(arg0, yaw_getIdeal(arg0));
        }
        yaw_update(arg0);
        return;
    case 7:
        if (bastick_distance(arg0) != 0.0f) {
            sp24 = bastick_getAngleRelativeToBanjo(arg0);
            if (arg0->unkFC->unk4 <= mlAbsF(func_800F1DCC(yaw_getIdeal(arg0), sp24))) {
                yaw_setIdeal(arg0, bastick_getAngleRelativeToBanjo(arg0));
            }
        }
        yaw_update(arg0);
        return;
    case 8:
        if (bastick_distance(arg0) != 0.0f) {
            yaw_setIdeal(arg0, bastick_getAngleRelativeToBanjo(arg0));
        } else {
            yaw_setIdeal(arg0, yaw_get(arg0));
        }
        yaw_update(arg0);
        return;
    case 9:
        yaw_update(arg0);
        /* fallthrough */
    default:
        break;
    }
}
#endif

#ifndef NONMATCHING
#else
void func_8009D2D8(PlayerState *arg0, s32 arg1) {
    arg0->unkFC->type = arg1;
}
#endif


#ifndef NONMATCHING
#else
void func_8009D2F0(PlayerState *arg0, s32 arg1, f32 arg2) {
    f32 normal[3];
    f32 angles[3];

    if (!(func_80096628(arg0) & 2)) {
        func_800963C0(arg0, normal);
        if (arg1 != 0) {
            func_800F1B78(angles, normal, ml_normalizeAngle_f(yaw_get(arg0) + 180.0f), arg2);
        } else {
            func_800F1B78(angles, normal, yaw_get(arg0), arg2);
        }
        func_8009BF5C(arg0, angles[0]);
        baroll_setIdeal(arg0, angles[2]);
    }
}
#endif

