#include "generated/entrypoints.h"

#include <string.h>

#include "port.h"

/*
 * The climbables the game's poles, trees and ladders declare each frame the player touches them
 * (core2/1E71B00: func_80098658 and its pole and fixed-facing callers func_80098730 / func_80098778). Hosts
 * declare theirs through bt_banjo_touch_climbable; func_800987CC turns a declaration into the climb message
 * and bsclimb takes it from there.
 */
#define CLIMB_KIND_POLE 1
#define CLIMB_KIND_FACING 2
#define CLIMB_EXIT_NONE 1
#define CLIMB_EXIT_TOP 2
#define CLIMB_SOUND_SETS 3
#define BS_STATE_CLIMB_IDLE 0x4F
#define BS_STATE_CLIMB_MOVE 0x50

s32 bs_getCurrentState(PlayerState* self);

/* Seconds before the player can take the climbable it just left again (func_80098840 starts the wait). */
f32 D_80124E20 = 0.6f;

void func_80098538(PlayerState* self)
{
    memset(self->unkE0, 0, sizeof(*self->unkE0));
}

void func_80098590(PlayerState* self, f32* position)
{
    position[0] = self->unkE0->unk0;
    position[1] = self->unkE0->unk4;
    position[2] = self->unkE0->unk8;
}

/* The game's top exits can hand the player to a drone target prop; hosts have none, so the climb jumps off. */
s32 func_800985C4(PlayerState* self, f32* target)
{
    return 0;
}

static bool IsSameAsLeft(const ba_unknown_E0_s* climb, const f32 bottom[3])
{
    return climb->unk1C[0] == bottom[0] && climb->unk1C[1] == bottom[1] && climb->unk1C[2] == bottom[2];
}

/* func_80098658: the same climbable the player just left stays out of reach until the wait runs out. */
static void DeclareClimbable(PlayerState* self, const f32 bottom[3], f32 topHeight, f32 radius, s32 exitType,
    s32 soundSet)
{
    ba_unknown_E0_s* climb = self->unkE0;
    if (climb->unk28 > 0.0f && IsSameAsLeft(climb, bottom)) {
        return;
    }
    climb->unk0 = bottom[0];
    climb->unk4 = bottom[1];
    climb->unk8 = bottom[2];
    climb->unkC = bottom[0];
    climb->unk10 = topHeight;
    climb->unk14 = bottom[2];
    climb->unk18 = radius;
    climb->unk2D = (u8)exitType;
    climb->unk2F = (u8)soundSet;
    climb->unk2C = 1;
}

bool bt_banjo_touch_climbable(BtBanjo* banjo, const BtClimbable* climbable)
{
    if (banjo == NULL || climbable == NULL || climbable->topHeight <= climbable->bottom[1]
        || climbable->soundSet < 1 || climbable->soundSet > CLIMB_SOUND_SETS) {
        return false;
    }
    PlayerState* player = banjo->player;
    DeclareClimbable(player, climbable->bottom, climbable->topHeight, climbable->radius,
        climbable->canExitTop ? CLIMB_EXIT_TOP : CLIMB_EXIT_NONE, climbable->soundSet);
    player->unkE0->unk2E = climbable->isFacingFixed ? CLIMB_KIND_FACING : CLIMB_KIND_POLE;
    player->unkE0->unk30 = climbable->facingYaw;
    return true;
}

bool bt_banjo_is_climbing(const BtBanjo* banjo)
{
    const s32 state = bs_getCurrentState(banjo->player);
    return state == BS_STATE_CLIMB_IDLE || state == BS_STATE_CLIMB_MOVE;
}
