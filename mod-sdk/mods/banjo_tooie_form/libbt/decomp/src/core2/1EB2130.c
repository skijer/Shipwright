#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1EB2130.h"

extern FreeList* D_8012C020;
extern SurfaceTraction D_8011B960[5];

#ifndef NONMATCHING
#else
f32 func_800D8840(s32 surface) {
    return D_8011B960[surface].traction;
}
#endif




void func_800D88C0(void) {
    if (D_8012C020 != 0) {
        D_8012C020 = freelist_defrag(D_8012C020);
    }
}






