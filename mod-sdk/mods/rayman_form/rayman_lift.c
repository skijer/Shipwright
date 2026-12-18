#include "rayman_lift.h"

#include <math.h>

#include "rayman_body.h"
#include "rayman_carry.h"
#include "rayman_enemy_trace.h"
#include "rayman_hands.h"

// z_player.c's lift of anything but a silver rock or the golden gauntlets pillar, which strength allowed.
extern HOST_DATA void Player_Action_80846050(Player* player, PlayState* play);
// z_player.c: Link back to standing, his idle or his Z-target stance.
void func_80839F90(Player* player, PlayState* play);

// Link's throw (z_player.c func_8083EA94, 8 forward and 12 up in units per 1/30 s), so each object flies as far as in
// OoT; the A throw goes up as much faster as the keg's does (keg_carry.md §3: 17.4 m/s against 13.6).
#define UNITS_TO_METRES_PER_SECOND(units) ((units) * 30.0f / RAYMAN_GAME_UNITS_PER_METRE)
#define FORWARD_SPEED UNITS_TO_METRES_PER_SECOND(8.0f)
#define FORWARD_RISE UNITS_TO_METRES_PER_SECOND(12.0f)
#define UP_SPEED (FORWARD_RISE * 17.4f / 13.6f)
#define BGCHECK_FLAGS_KEPT_WHEN_LIFTED 0xFF00

static void HoldLifted(Actor* object, Vec3f origin, int16_t yaw);
static void ReleaseLifted(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity);
static Vec3f GetHoldPoint(const Player* player);
static bool CanSetDown(const Actor* object);

static const RaymanCarryKind kLiftedKind = {
    .name = "oot",
    .forwardSpeed = FORWARD_SPEED,
    .forwardRise = FORWARD_RISE,
    .upSpeed = UP_SPEED,
    .hold = HoldLifted,
    .release = ReleaseLifted,
    .getHoldPoint = GetHoldPoint,
    .canSetDown = CanSetDown,
};

static const SOHModApi* sApi;
// What Rayman carries is Link's heldActor: a bomb flower's plant hands it over to the bomb it grows, and Link lets go
// by himself of one that blew up or of anything when the game takes him over. `sLifted` is the carry's own token.
static Actor* sLifted;
static Vec3f sHeldAt;
static Vec3f sHandsOffset;
static bool sHasHands;

static Player* GetPlayer(void) {
    return (gPlayState != NULL) ? GET_PLAYER(gPlayState) : NULL;
}

static void HoldLifted(Actor* object, Vec3f origin, int16_t yaw) {
    const Player* player = GetPlayer();

    if (player == NULL || player->heldActor == NULL) {
        return;
    }
    sHeldAt = origin;
    player->heldActor->world.pos = origin;
    player->heldActor->shape.rot.y = yaw;
}

// What Player_DetachHeldActor does, with the throw's speeds as Link's throw sets them.
static void ReleaseLifted(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity) {
    Player* player = GET_PLAYER(play);
    Actor* held = player->heldActor;
    const float across = sqrtf(SQ(velocity.x) + SQ(velocity.z));

    sLifted = NULL;
    if (held == NULL) {
        return;
    }
    held->world.pos = origin;
    if (across > 0.0f) {
        held->world.rot.y = (int16_t)(atan2f(velocity.x, velocity.z) * RAYMAN_BINANG_PER_RADIAN);
    } else {
        held->world.rot.y = held->shape.rot.y;
    }
    held->speedXZ = METRES_PER_SECOND(across);
    held->velocity.y = METRES_PER_SECOND(velocity.y);
    held->parent = NULL;
    player->heldActor = NULL;
    player->actor.child = NULL;
    player->interactRangeActor = NULL;
}

// Between his hands as the last draw had them, as Link holds what he lifts.
static Vec3f GetHoldPoint(const Player* player) {
    const Vec3f feet = player->actor.world.pos;

    if (!sHasHands) {
        return (Vec3f){ feet.x, feet.y + RAYMAN_HEIGHT, feet.z };
    }
    return (Vec3f){ feet.x + sHandsOffset.x, feet.y + sHandsOffset.y, feet.z + sHandsOffset.z };
}

// Player_CanThrowCarriedActor: standing, Link sets down what is not throw-only.
static bool CanSetDown(const Actor* object) {
    const Player* player = GetPlayer();

    return player != NULL && player->heldActor != NULL && !(player->heldActor->flags & ACTOR_FLAG_THROW_ONLY);
}

static bool IsLinkStartingSmallLift(const Player* player) {
    const Actor* object = player->interactRangeActor;

    return player->actionFunc == Player_Action_80846050 && (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) &&
           player->heldActor == NULL && object != NULL && object->id != ACTOR_EN_RU1;
}

// Does at once what Link's lift does on its fourth frame, then sends Link back to standing out of his carry so the
// takeover keeps Rayman: the object stays his to carry.
static void TakeOverLift(PlayState* play, Player* player) {
    Actor* object = player->interactRangeActor;
    const RaymanPowerupContext context = {
        .play = play,
        .player = player,
        .isOnGround = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0,
        .isAirborne = false,
    };

    if (!RaymanCarry_Lift(&context, object, &kLiftedKind)) {
        return;
    }
    object->parent = &player->actor;
    object->bgCheckFlags &= BGCHECK_FLAGS_KEPT_WHEN_LIFTED;
    player->heldActor = object;
    player->actor.child = object;
    func_80839F90(player, play);
    player->stateFlags1 &= ~PLAYER_STATE1_CARRYING_ACTOR;
    sLifted = object;
    RaymanEnemyTrace_Log(play, "LIFT take over actor %04X params %04X", object->id, (uint16_t)object->params);
}

static void FollowCarry(PlayState* play, Player* player) {
    RaymanCarry_DropIfKnockedOut(play);
    if (!RaymanCarry_IsHolding(sLifted)) {
        sLifted = NULL;
        return;
    }
    if (player->heldActor != NULL) {
        return;
    }
    RaymanEnemyTrace_Log(play, "LIFT object gone");
    sLifted = NULL;
    RaymanCarry_Forget();
    RaymanBody_Stand();
}

static void UpdateLift(void) {
    PlayState* play = gPlayState;
    Player* player = GetPlayer();

    if (player == NULL || !sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        sLifted = NULL;
        return;
    }
    if (sLifted != NULL) {
        FollowCarry(play, player);
    } else if (IsLinkStartingSmallLift(player)) {
        TakeOverLift(play, player);
    }
}

void RaymanLift_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, UpdateLift);
}

void RaymanLift_PlaceHeldActor(Player* player, const RaymanPose* pose, int16_t yaw) {
    RaymanHands hands;

    if (!RaymanHands_Find(pose, player->actor.world.pos, yaw, &hands)) {
        return;
    }

    const Vec3f middle = RaymanHands_GetMiddle(&hands);

    sHandsOffset = (Vec3f){ middle.x - player->actor.world.pos.x, middle.y - player->actor.world.pos.y,
                            middle.z - player->actor.world.pos.z };
    sHasHands = true;
    if (player->heldActor == NULL) {
        return;
    }
    // Player_PostLimbDrawGameplay places these from Link's hands after the held actor's own update moved it (a Cucco
    // falls), and the takeover skips Link's draw.
    if (sLifted != NULL) {
        player->heldActor->world.pos = sHeldAt;
        return;
    }
    if (!(player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR)) {
        return;
    }
    player->heldActor->world.pos = middle;
    player->leftHandPos = hands.left;
}
