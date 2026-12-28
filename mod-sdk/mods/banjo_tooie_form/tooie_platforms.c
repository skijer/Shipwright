#include "tooie_platforms.h"

#include <math.h>

#define FLOOR_PROBE_RISE 10.0f
#define STANDING_TOLERANCE 4.0f
#define MIN_CARRY_DISTANCE 0.01f
// Any actor id but ACTOR_PLAYER, whose carry would also turn the real player's own yaw.
#define CARRIED_ACTOR_ID ACTOR_EN_TEST

void TooiePlatforms_Forget(TooieRider* rider) {
    rider->platformBgId = BGCHECK_SCENE;
}

// func_800433A4 moves an actor from the platform's last transform to its current one, as Actor_UpdateBgCheckInfo
// does for every actor standing on a BgActor; the platforms that never carry (transformFlags 0) leave it be.
void TooiePlatforms_Carry(PlayState* play, BtBanjo* banjo, const TooieRider* rider) {
    if (rider->platformBgId == BGCHECK_SCENE) {
        return;
    }

    BtPlayerState state;
    Actor carried = { 0 };

    bt_banjo_get_state(banjo, &state);
    carried.id = CARRIED_ACTOR_ID;
    carried.world.pos = Tooie_ToGameUnits(state.position);

    Vec3f before = carried.world.pos;

    if (!func_800433A4(&play->colCtx, rider->platformBgId, &carried)) {
        return;
    }
    if (Math_Vec3f_DistXYZ(&before, &carried.world.pos) > MIN_CARRY_DISTANCE) {
        float position[3];

        Tooie_ToTooieUnits(carried.world.pos, position);
        bt_banjo_set_position(banjo, position);
    }
    if (carried.shape.rot.y != 0) {
        bt_banjo_set_facing(banjo, state.facingYaw + carried.shape.rot.y / TOOIE_BINANG_PER_DEGREE);
    }
}

void TooiePlatforms_Board(PlayState* play, TooieRider* rider, const BtPlayerState* state) {
    TooiePlatforms_Forget(rider);
    if (!state->isGrounded) {
        return;
    }

    const Vec3f feet = Tooie_ToGameUnits(state->position);
    Vec3f probe = { feet.x, feet.y + FLOOR_PROBE_RISE, feet.z };
    CollisionPoly* floor = NULL;
    s32 bgId = BGCHECK_SCENE;
    const float floorHeight = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &probe);

    if (floor != NULL && fabsf(floorHeight - feet.y) <= STANDING_TOLERANCE) {
        rider->platformBgId = bgId;
    }
}
