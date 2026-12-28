#include "tooie_intangible.h"

#include <math.h>

// Link takes no hit while his timer is positive; a grab only gives way to a negative one, which would let hits in, so
// he wears that one just while an enemy updates.
#define HIT_PROOF_FRAMES 2
#define GRAB_PROOF_FRAMES (-2)
// The widest boss reaches Link from this far; enemies further off keep pushing one another.
#define PUSH_REACH 300.0f

static const SOHModApi* sApi;
static bool sIsIntangible;

bool TooieIntangible_IsOn(void) {
    return sIsIntangible && gPlayState != NULL && sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended();
}

bool TooieIntangible_IsPassable(const Actor* actor) {
    return actor != NULL && (actor->category == ACTORCAT_ENEMY || actor->category == ACTORCAT_BOSS) &&
           TooieIntangible_IsOn();
}

void TooieIntangible_Set(bool isIntangible) {
    sIsIntangible = isIntangible;
}

// Bosses' beams, flames and shoves reach Link by distance and leave their mark on him directly.
static void ShrugOffAttacks(Player* player, Input* input) {
    if (!TooieIntangible_IsOn()) {
        return;
    }
    player->invincibilityTimer = HIT_PROOF_FRAMES;
    player->knockbackType = PLAYER_KNOCKBACK_NONE;
    player->cylinder.base.acFlags &= ~AC_HIT;
    player->actor.colChkInfo.damage = 0;
    player->bodyIsBurning = false;
    player->bodyShockTimer = 0;
    if (TooieIntangible_IsPassable(player->actor.parent)) {
        player->actor.parent = NULL;
    }
}

static void RefuseGrabs(void* actor, bool* result) {
    if (TooieIntangible_IsPassable(actor)) {
        GET_PLAYER(gPlayState)->invincibilityTimer = GRAB_PROOF_FRAMES;
    }
}

static void StayHitProof(void* actor) {
    if (TooieIntangible_IsPassable(actor)) {
        Player* player = GET_PLAYER(gPlayState);

        player->invincibilityTimer = HIT_PROOF_FRAMES;
        player->bodyIsBurning = false;
    }
}

static bool IsNearLink(const PlayState* play, const Actor* actor) {
    const Vec3f* link = &GET_PLAYER(play)->actor.world.pos;

    return fabsf(actor->world.pos.x - link->x) < PUSH_REACH && fabsf(actor->world.pos.z - link->z) < PUSH_REACH;
}

// Every actor has registered its push colliders for the next frame by now; the collision pass skips empty slots.
static void WithdrawEnemyPushes(PlayState* play) {
    CollisionCheckContext* checks = &play->colChkCtx;

    if (!TooieIntangible_IsOn()) {
        return;
    }
    for (int32_t index = 0; index < checks->colOCCount; index++) {
        const Collider* collider = checks->colOC[index];

        if (collider != NULL && TooieIntangible_IsPassable(collider->actor) && IsNearLink(play, collider->actor)) {
            checks->colOC[index] = NULL;
        }
    }
}

static void RefuseStare(bool* shouldFreeze, va_list args) {
    if (TooieIntangible_IsOn()) {
        *shouldFreeze = false;
    }
}

static void ForgetOnSceneInit(int16_t sceneNum) {
    sIsIntangible = false;
}

void TooieIntangible_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerFilterInput, ShrugOffAttacks);
    SOH_REGISTER_HOOK(api, ShouldActorUpdate, RefuseGrabs);
    SOH_REGISTER_HOOK(api, OnActorUpdate, StayHitProof);
    SOH_REGISTER_HOOK(api, OnCameraState, WithdrawEnemyPushes);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetOnSceneInit);
    api->RegisterVB(VB_REDEAD_GIBDO_FREEZE_LINK, RefuseStare);
}
