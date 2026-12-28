#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E6EC70.h"
#include "../../include/core2/1E75920.h"
#include "../../include/core2/1E77A20.h"
#include "../../include/core2/1E7BFA0.h"
#include "../../include/core2/1ECD170.h"
#include "../../include/cheats.h"
#include "../../include/player.h"

typedef struct {
    s16 min_drop;
    u8 damage;
    u8 type;
} BaFallDamage;

typedef struct {
    s16 unk0[6];
    BaFallDamage entries[9];
} BaFallDamageTable;

extern BaFallDamageTable D_80117E60;

s32 func_80095380(void)
{
	return 0x18;
}

#ifndef NONMATCHING
#else
u8 func_80095388(s32 *damage, s32 drop, BaFallDamageTable *table, s32 bonus) {
    BaFallDamage *entry;

    for (entry = table->entries; entry->min_drop >= 0; entry++) {
        if ((entry->min_drop + (bonus + 1000)) < drop) {
            *damage = entry->damage;
            return entry->type;
        }
    }
    return 0;
}
#endif

#ifndef NONMATCHING
#else
s32 func_800953E0(PlayerState *self, s32 *damage, s32 drop) {
    *damage = 0;
    if (drop < 0) {
        return 0;
    }
    if ((player_getTransformation(self) == 10) && (func_8009E71C(self, 0x13) != 0)) {
        return func_80095388(damage, drop, &D_80117E60, 1000);
    }
    return func_80095388(damage, drop, &D_80117E60, 0);
}
#endif

#ifndef NONMATCHING
#else
void func_80095490(PlayerState *self) {
    f32 position[3];

    player_getCoords(self, position);
    self->unk7C->unk14 = func_800953E0(self, &self->unk7C->unk10, (s32) (self->unk7C->unk0[1] - position[1]));
}
#endif

#ifndef NONMATCHING
#else
s32 func_800954E8(PlayerState *arg0, s32 *arg1) {
    if (cheat_isActive(3) != 0) {
        *arg1 = 0;
    } else {
        *arg1 = arg0->unk7C->unk10;
    }
    return arg0->unk7C->unk14;
}
#endif

#ifndef NONMATCHING
#else
f32 func_80095534(PlayerState *self) {
    f32 position[3];

    player_getCoords(self, position);
    return (f32) (s32) (self->unk7C->unk0[1] - position[1]);
}
#endif

#ifndef NONMATCHING
#else
s32 func_8009557C(PlayerState *self) {
    return self->unk7C->unkC;
}
#endif

#ifndef NONMATCHING
#else
void func_80095588(PlayerState *arg0, s32 arg1) {
    u8 temp_v0;

    arg0->unk7C->unkC = (u8) arg1;
    temp_v0 = arg0->unk7C->unkC;
    if ((temp_v0 == 2) || (temp_v0 == 3)) {
        func_800956B8(arg0);
    }
}
#endif

#ifndef NONMATCHING
#else
void func_800955CC(PlayerState *self) {
    player_getCoords(self, self->unk7C->unk0);
    self->unk7C->unkC = 0;
    func_80095588(self, 1);
    self->unk7C->unk10 = 0;
    self->unk7C->unk14 = self->unk7C->unk10;
}
#endif

#ifndef NONMATCHING
#else
void func_8009561C(PlayerState *self) {
    s32 sp2C;
    s32 state;

    sp2C = func_800F3ED0(self);
    state = bs_getCurrentState(self);
    if ((player_isStable(self) != 0) || (func_800F40EC(self) != 0) || (state == 0xBE) || (state == 0x15C) || (sp2C == 0xA)) {
        func_800956B8(self);
        func_80095588(self, 1);
    }
    func_80095490(self);
}
#endif

#ifndef NONMATCHING
#else
void func_800956B8(PlayerState *self) {
    player_getCoords(self, self->unk7C->unk0);
}
#endif
