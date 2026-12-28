#include "../../../port/generated/entrypoints.h"

#include "../../include/common.h"
#include "../../include/ba/playerstate.h"
#include "../../include/core2/1EB2130.h"

s32 func_80094E70(void)
{
	return 0x1C;
}

typedef struct ba_traction_s {
    u8 is_overridden[5];
    f32 value[5];
} BaTraction;

s32 func_800964D0(PlayerState*);


s32 func_80094E78(PlayerState* arg0)
{
    return func_800964D0(arg0);
}

#ifndef NONMATCHING
#else
f32 func_80094E98(PlayerState *self) {
    s32 surface = func_80094E78(self);

    if (self->unk74->is_overridden[surface] != 0) {
        return self->unk74->value[surface];
    }
    return func_800D8840(surface);
}
#endif

#ifndef NONMATCHING
#else
s32 func_80094EEC(PlayerState *self, s32 surface) {
    return func_800964D0(self) == surface;
}
#endif

#ifndef NONMATCHING
#else
void func_80094F14(PlayerState *self, s32 surface, s32 is_overridden, f32 value) {
    self->unk74->is_overridden[surface] = is_overridden;
    self->unk74->value[surface] = value;
}
#endif

#ifndef NONMATCHING
#else
void func_80094F38(PlayerState *self) {
    s32 i;

    for (i = 0; i < 5; i++) {
        self->unk74->is_overridden[i] = 0;
    }
}
#endif
