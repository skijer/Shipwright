#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E76360.h"

s32 func_8009CA70(PlayerState *self, BanjoStateId state, s32 flags) {
    if (D_80117F30[state].flags & flags) {
        return 1;
    }
    return 0;
}

static BsScript func_8009CA70_getScript(BanjoStateId state, BsScriptType type) {
    if (D_80117F30[state].getScript != NULL) {
        return D_80117F30[state].getScript(type);
    }
    return NULL;
}

void (*func_8009CAAC(PlayerState *self, BanjoStateId state))(PlayerState*) {
    return func_8009CA70_getScript(state, BS_SCRIPT_TYPE_0);
}

void (*func_8009CAF8(PlayerState *self, BanjoStateId state))(PlayerState*) {
    return func_8009CA70_getScript(state, BS_SCRIPT_TYPE_1_INIT);
}

void (*func_8009CB44(PlayerState *self, BanjoStateId state))(PlayerState*) {
    return func_8009CA70_getScript(state, BS_SCRIPT_TYPE_3);
}

void (*func_8009CB90(PlayerState *self, BanjoStateId state))(PlayerState*) {
    return func_8009CA70_getScript(state, BS_SCRIPT_TYPE_2_UPDATE);
}

s32 func_8009CBDC(PlayerState *self, s32 state) {
    return D_80117F30[state].unk2;
}

void func_8009CBFC(PlayerState *self) {
}
