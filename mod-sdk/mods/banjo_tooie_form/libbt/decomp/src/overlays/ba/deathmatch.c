#include "../../../../port/generated/entrypoints.h"
#undef _badeathmatch_entrypoint_0
#define badeathmatch_entrypoint_0 badeathmatch_entrypoint_0_shared
#undef _badeathmatch_entrypoint_1
#define badeathmatch_entrypoint_1 badeathmatch_entrypoint_1_shared
#undef _badeathmatch_entrypoint_2
#define badeathmatch_entrypoint_2 badeathmatch_entrypoint_2_shared
#undef _badeathmatch_entrypoint_3
#define badeathmatch_entrypoint_3 badeathmatch_entrypoint_3_shared
#undef _badeathmatch_entrypoint_4
#define badeathmatch_entrypoint_4 badeathmatch_entrypoint_4_shared
#undef _badeathmatch_entrypoint_5
#define badeathmatch_entrypoint_5 badeathmatch_entrypoint_5_shared
#undef _badeathmatch_entrypoint_6
#define badeathmatch_entrypoint_6 badeathmatch_entrypoint_6_shared
#undef _badeathmatch_entrypoint_7
#define badeathmatch_entrypoint_7 badeathmatch_entrypoint_7_shared
#undef _badeathmatch_entrypoint_8
#define badeathmatch_entrypoint_8 badeathmatch_entrypoint_8_shared
#undef _badeathmatch_entrypoint_9
#define badeathmatch_entrypoint_9 badeathmatch_entrypoint_9_shared
#undef _badeathmatch_entrypoint_10
#define badeathmatch_entrypoint_10 badeathmatch_entrypoint_10_shared
#undef _badeathmatch_entrypoint_11
#define badeathmatch_entrypoint_11 badeathmatch_entrypoint_11_shared

#include "../../../include/ba/deathmatch.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/transformations.h"

void badeathmatch_entrypoint_8(PlayerState* self, f32 arg1);
extern u8 D_80800550_badeathmatch[];

void func_80800000_badeathmatch(PlayerState* self)
{
    self->deathmatch->unk20 = 1;
    self->deathmatch->unk21 = 0;
    self->deathmatch->unk22 = 0;
    self->deathmatch->unk23 = 0;
}

u8 func_80800028_badeathmatch(s32 arg0) {
    return D_80800550_badeathmatch[arg0 - 1];
}

// The egg counts are stored as s16 pairs inside BaDeathmatch: maximum at 0x00, current at 0x10.
static s16 *badeathmatch_getMaxAmmo(PlayerState *self) {
    return (s16 *)self->deathmatch;
}

static s16 *badeathmatch_getAmmo(PlayerState *self) {
    return (s16 *)self->deathmatch + 8;
}

u8 badeathmatch_entrypoint_0(PlayerState *self) {
    u8 egg_type = self->deathmatch->unk20;
    s32 attempts = 1;

    do {
        egg_type = func_80800028_badeathmatch(egg_type);
        attempts++;
    } while (badeathmatch_getAmmo(self)[egg_type] == 0 && attempts != 8);
    while (badeathmatch_getMaxAmmo(self)[egg_type] == 0) {
        egg_type = func_80800028_badeathmatch(egg_type);
    }
    self->deathmatch->unk20 = egg_type;
    func_800FC6B0(_gcegg_entrypoint_2(egg_type));
    return egg_type;
}

void badeathmatch_entrypoint_1(PlayerState* self)
{
    BaDeathmatch* temp_v0;

    if (func_800EA068(0x40) != 0)
    {
        temp_v0 = heap_alloc(0x30);
        self->deathmatch = temp_v0;
        aligned8_memset(temp_v0, 0U, 0x30);
        func_80800000_badeathmatch(self);
    }
}

void badeathmatch_entrypoint_2(PlayerState* self)
{
    if (self->deathmatch != NULL)
    {
        heap_free(self->deathmatch);
        self->deathmatch = NULL;
        func_800C968C(func_800A4C68(self), 9);
    }
}

void badeathmatch_entrypoint_3(PlayerState* self)
{
    if ((player_getTransformation(self) != TRANSFORM_11_CLOCKWORK) && (bs_getCurrentState(self) != 0xD7))
    {
        if (self->deathmatch->unk21 == 0)
        {
            if (((!self->deathmatch->unk23) & 1) && (bainput_func_80097D28(self) != 0))
            {
                badeathmatch_entrypoint_0(self);
            }
        }
        else if ((self->deathmatch->unk22 != 0) && (_batimer_decrement(self, 0xD) != 0))
        {
            badeathmatch_entrypoint_8(self, 0.0f);
        }
    }
}

s32 badeathmatch_entrypoint_4(s32 arg0)
{
    switch (arg0)
    {
    case 0x40:
        return 1;
    case 0x41:
        return 2;
    case 0x42:
        return 3;
    case 0x43:
        return 4;
    case 0x44:
        return 5;
    case 0x45:
        return 6;
    default:
        return 0;
    }
}

s16 badeathmatch_entrypoint_5(PlayerState *self, s32 egg_type, s32 delta) {
    s16 max_ammo = badeathmatch_getMaxAmmo(self)[egg_type];

    if (max_ammo < 0) {
        return 1;
    }
    badeathmatch_getAmmo(self)[egg_type] = ml_clamp_i(badeathmatch_getAmmo(self)[egg_type] + delta, 0, max_ammo);
    if (delta > 0) {
        if (badeathmatch_getAmmo(self)[self->deathmatch->unk20] == 0) {
            self->deathmatch->unk20 = egg_type;
        }
        func_80101238(0x72, egg_type * 0x10 + self->unk184);
    }
    return badeathmatch_getAmmo(self)[egg_type];
}

int badeathmatch_entrypoint_6(PlayerState* self)
{
    return self->deathmatch->unk21 ? 7 : self->deathmatch->unk20;
}

void badeathmatch_entrypoint_7(PlayerState* self, s32 arg1)
{
    self->deathmatch->unk20 = arg1;
}

void badeathmatch_entrypoint_8(PlayerState* self, f32 arg1)
{
    if (arg1 != 0.0f)
    {
        self->deathmatch->unk21 = 1;
    }
    else
    {
        self->deathmatch->unk21 = 0;
    }
    if (arg1 > 0.0f)
    {
        self->deathmatch->unk22 = 1;
    }
    else
    {
        self->deathmatch->unk22 = 0;
    }
    _batimer_set(self, 0xD, arg1);
    if (self->deathmatch->unk21 == 0)
    {
        event_sendToActorsOfType(0x1CD, 0x76, 0);
    }
}

s32 badeathmatch_entrypoint_9(PlayerState *self, s32 egg_type) {
    if (self->deathmatch->unk21 != 0) {
        return _batimer_get(self, 0xD) + 0.5f;
    }
    if (badeathmatch_getMaxAmmo(self)[egg_type] < 0) {
        return 1;
    }
    return badeathmatch_getAmmo(self)[egg_type];
}

void badeathmatch_entrypoint_10(PlayerState* self, s32 arg1, s32 arg2, s32 arg3)
{
    badeathmatch_getAmmo(self)[arg1] = arg2;
    badeathmatch_getMaxAmmo(self)[arg1] = arg3;
}

void badeathmatch_entrypoint_11(PlayerState* self, s32 arg1, s32 arg2)
{
    if (arg2 != 0)
    {
        self->deathmatch->unk23 = (self->deathmatch->unk23 | arg1);
        return;
    }
    self->deathmatch->unk23 = (self->deathmatch->unk23 & ~arg1);
}
