#include "tooie_catch.h"

#include <math.h>
#include <string.h>

#include "tooie_body.h"
#include "tooie_transform.h"
#include "overlays/actors/ovl_En_Nutsball/z_en_nutsball.h"
#include "overlays/actors/ovl_En_Okuta/z_en_okuta.h"
#include "overlays/effects/ovl_Effect_Ss_Hahen/z_eff_ss_hahen.h"

#define STONY_TRANSFORMATION 0x8
#define STONY_WALK_STATE 0xB2
#define STONY_IDLE_STATE 0xB3
#define STONY_KICK_STATE 0xB4
#define OKUTA_PROJECTILE_PARAMS 0x10
#define BGCHECK_FLOOR_ONLY 4
// The projectiles fly 10 units a frame: a zone this deep past their hit distance sees each one before it lands.
#define CATCH_DEPTH 35.0f
#define CATCH_HALF_CONE 0x2C00
#define APPROACH_HALF_CONE 0x4000
#define CATCH_HEIGHT_MARGIN 20.0f
#define HOLD_GAP 16.0f
#define HOLD_HEIGHT 10.0f
#define HOLD_BOB_HEIGHT 3.0f
#define HOLD_SPIN 0x800
#define HOLD_BOB_RATE 6.0f
#define HOLD_SECONDS 10.0f
#define THROW_SPEED 18.0f
#define THROW_RANGE 1000.0f
#define THROW_HALF_CONE 0x1C00
#define THROW_MAX_RISE 12.0f
#define THROW_FLAT_FRAMES 30
#define THROW_EXTRA_FRAMES 10
// Over the target's feet, in its body cylinder: a focus may sit in the ground (a Deku Scrub in its hole) or bob
// above a dipping body (an Octorok), and a shot aimed there misses.
#define AIM_HEIGHT 10.0f
#define MAX_THROWN 4
// Thrown and incoming projectiles close up to 28 units a frame: nearer than this they meet before the collision check.
#define CLASH_DISTANCE 60.0f
// What a projectile reflected by Link's shield deals (EnNutsball and EnOkuta set the same): its shooter falls to it.
#define REFLECTED_DAMAGE_FLAGS DMG_DEKU_STICK

typedef struct Projectile {
    Actor* actor;
    ColliderCylinder* collider;
    s16* timer;
} Projectile;

static const SOHModApi* sApi;
static Actor* sHeldActor;
static Actor* sThrownActors[MAX_THROWN];
static float sHeldSeconds;
static uint32_t sCatchCount;
static uint32_t sThrowCount;
static uint32_t sDropCount;

static bool FindProjectile(Actor* actor, Projectile* outProjectile) {
    if (actor->id == ACTOR_EN_NUTSBALL) {
        EnNutsball* nut = (EnNutsball*)actor;

        *outProjectile = (Projectile){ actor, &nut->collider, &nut->timer };
        return true;
    }
    if (actor->id == ACTOR_EN_OKUTA && actor->params == OKUTA_PROJECTILE_PARAMS) {
        EnOkuta* rock = (EnOkuta*)actor;

        *outProjectile = (Projectile){ actor, &rock->collider, &rock->timer };
        return true;
    }
    return false;
}

static bool IsStonyActive(const BtPlayerState* state) {
    return sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() &&
           state->transformation == STONY_TRANSFORMATION;
}

static bool CanStonyCatch(const BtPlayerState* state) {
    return state->isGrounded && (state->stateId == STONY_WALK_STATE || state->stateId == STONY_IDLE_STATE);
}

static Vec3f GetHoldPosition(Player* player) {
    const float reach = TooieTransform_GetBodyRadius() + HOLD_GAP;
    const float bob = sinf(sHeldSeconds * HOLD_BOB_RATE) * HOLD_BOB_HEIGHT;
    const Vec3f base = player->actor.world.pos;

    return (Vec3f){ base.x + Math_SinS(player->actor.shape.rot.y) * reach, base.y + HOLD_HEIGHT + bob,
                    base.z + Math_CosS(player->actor.shape.rot.y) * reach };
}

static bool IsFlyingAtStony(const Projectile* projectile, Player* player) {
    Actor* actor = projectile->actor;
    const float bodyHeight = TooieTransform_GetBodyHeight();
    const float reach = TooieTransform_GetBodyRadius() + projectile->collider->dim.radius + CATCH_DEPTH;
    const s16 yawToProjectile = Math_Vec3f_Yaw(&player->actor.world.pos, &actor->world.pos);
    const float height = actor->world.pos.y - player->actor.world.pos.y;

    if (actor->update == NULL || !(projectile->collider->base.atFlags & AT_TYPE_ENEMY)) {
        return false;
    }
    if (Math_Vec3f_DistXZ(&player->actor.world.pos, &actor->world.pos) > reach) {
        return false;
    }
    if (height < -CATCH_HEIGHT_MARGIN || height > bodyHeight + CATCH_HEIGHT_MARGIN) {
        return false;
    }
    if (ABS((s16)(yawToProjectile - player->actor.shape.rot.y)) > CATCH_HALF_CONE) {
        return false;
    }
    return ABS((s16)(actor->world.rot.y - (yawToProjectile + 0x8000))) < APPROACH_HALF_CONE;
}

static bool FindIncomingProjectile(PlayState* play, Player* player, Projectile* outProjectile) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head; actor != NULL; actor = actor->next) {
        if (actor != sHeldActor && FindProjectile(actor, outProjectile) && IsFlyingAtStony(outProjectile, player)) {
            return true;
        }
    }
    return false;
}

static void CatchProjectile(PlayState* play, const Projectile* projectile) {
    sHeldActor = projectile->actor;
    sHeldSeconds = 0.0f;
    sCatchCount++;
    projectile->actor->speedXZ = 0.0f;
    projectile->actor->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    projectile->actor->gravity = 0.0f;
    projectile->collider->base.atFlags &= ~(AT_HIT | AT_BOUNCED);
    SoundSource_PlaySfxAtFixedWorldPos(play, &projectile->actor->world.pos, 20, NA_SE_PL_CATCH_BOOMERANG);
}

// Its own update stays off while held (SkipHeldUpdate), so the floor under its shadow is measured here.
static void CarryHeld(PlayState* play, Player* player) {
    sHeldSeconds += Tooie_GetDeltaSeconds();
    sHeldActor->world.pos = GetHoldPosition(player);
    sHeldActor->prevPos = sHeldActor->world.pos;
    sHeldActor->world.rot.y = player->actor.shape.rot.y;
    sHeldActor->home.rot.z += HOLD_SPIN;
    Actor_UpdateBgCheckInfo(play, sHeldActor, 0.0f, 0.0f, 0.0f, BGCHECK_FLOOR_ONLY);
}

static void ShatterProjectile(PlayState* play, Actor* actor) {
    EffectSsHahen_SpawnBurst(play, &actor->world.pos, 6.0f, 0, 7, 3, 15, HAHEN_OBJECT_DEFAULT, 10, NULL);
    SoundSource_PlaySfxAtFixedWorldPos(play, &actor->world.pos, 20, NA_SE_EN_OCTAROCK_ROCK);
    Actor_Kill(actor);
}

static void DropHeld(PlayState* play) {
    ShatterProjectile(play, sHeldActor);
    sHeldActor = NULL;
    sDropCount++;
}

// More shots at Stony's front break on the one he holds.
static void BlockWithHeld(PlayState* play, Player* player) {
    Projectile incoming;

    while (FindIncomingProjectile(play, player, &incoming)) {
        ShatterProjectile(play, incoming.actor);
    }
}

static bool IsMeetingThrown(Actor* actor) {
    for (int32_t index = 0; index < MAX_THROWN; index++) {
        if (sThrownActors[index] != NULL &&
            Math_Vec3f_DistXYZ(&sThrownActors[index]->world.pos, &actor->world.pos) < CLASH_DISTANCE) {
            return true;
        }
    }
    return false;
}

// A kicked projectile smashes the shots it meets on the way back instead of bursting with them.
static void ShatterShotsMeetingThrown(PlayState* play) {
    Projectile shot;

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head; actor != NULL; actor = actor->next) {
        if (actor != sHeldActor && actor->update != NULL && FindProjectile(actor, &shot) &&
            (shot.collider->base.atFlags & AT_TYPE_ENEMY) && IsMeetingThrown(actor)) {
            ShatterProjectile(play, actor);
        }
    }
}

static void RememberThrown(Actor* actor) {
    for (int32_t index = 0; index < MAX_THROWN; index++) {
        if (sThrownActors[index] == NULL) {
            sThrownActors[index] = actor;
            return;
        }
    }
}

static bool IsThrowTarget(Actor* actor, Player* player) {
    if (actor->update == NULL || actor->colChkInfo.health == 0) {
        return false;
    }
    if (Math_Vec3f_DistXZ(&player->actor.world.pos, &actor->world.pos) > THROW_RANGE) {
        return false;
    }
    return ABS((s16)(Math_Vec3f_Yaw(&player->actor.world.pos, &actor->world.pos) - player->actor.shape.rot.y)) <
           THROW_HALF_CONE;
}

// No Z-targeting while Banjo owns Z: the kick aims at the enemy nearest the way Stony faces.
static Actor* FindThrowTarget(PlayState* play, Player* player) {
    Actor* best = NULL;
    s16 bestAngle = THROW_HALF_CONE;

    if (player->focusActor != NULL && IsThrowTarget(player->focusActor, player)) {
        return player->focusActor;
    }
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_ENEMY].head; actor != NULL; actor = actor->next) {
        if (!IsThrowTarget(actor, player)) {
            continue;
        }
        const s16 angle =
            ABS((s16)(Math_Vec3f_Yaw(&player->actor.world.pos, &actor->world.pos) - player->actor.shape.rot.y));

        if (angle < bestAngle) {
            best = actor;
            bestAngle = angle;
        }
    }
    return best;
}

static void AimAt(const Projectile* projectile, Actor* target) {
    Actor* actor = projectile->actor;
    const float distance = fmaxf(Math_Vec3f_DistXZ(&actor->world.pos, &target->world.pos), THROW_SPEED);
    const float frames = distance / THROW_SPEED;
    const float aimY = target->world.pos.y + AIM_HEIGHT - projectile->collider->dim.height * 0.5f;

    actor->world.rot.y = Math_Vec3f_Yaw(&actor->world.pos, &target->world.pos);
    actor->velocity.y = CLAMP((aimY - actor->world.pos.y) / frames, -THROW_MAX_RISE, THROW_MAX_RISE);
    *projectile->timer = (s16)(frames + THROW_EXTRA_FRAMES);
}

// The same turn a shield reflection gives the projectile: a player attack now, with the damage its shooter takes. It
// stops meeting Stony's own kick (AC) and body (OC), which it starts out touching.
static void ThrowHeld(PlayState* play, Player* player) {
    Projectile projectile;

    if (!FindProjectile(sHeldActor, &projectile)) {
        sHeldActor = NULL;
        return;
    }
    Actor* target = FindThrowTarget(play, player);
    ColliderCylinder* collider = projectile.collider;

    sHeldActor = NULL;
    sThrowCount++;
    RememberThrown(projectile.actor);
    collider->base.atFlags &= ~(AT_HIT | AT_BOUNCED | AT_TYPE_ENEMY);
    collider->base.atFlags |= AT_TYPE_PLAYER;
    collider->base.acFlags &= ~(AC_ON | AC_HIT);
    collider->base.ocFlags1 &= ~(OC1_ON | OC1_HIT);
    collider->info.toucher.dmgFlags = REFLECTED_DAMAGE_FLAGS;
    projectile.actor->speedXZ = THROW_SPEED;
    projectile.actor->gravity = 0.0f;
    projectile.actor->velocity.y = 0.0f;
    projectile.actor->world.rot.y = player->actor.shape.rot.y;
    *projectile.timer = THROW_FLAT_FRAMES;
    if (target != NULL) {
        AimAt(&projectile, target);
    }
    ShatterShotsMeetingThrown(play);
}

static void UpdateCatch(void* actor) {
    PlayState* play = gPlayState;
    Player* player = (Player*)actor;
    BtPlayerState state;
    BtView view;
    Projectile incoming;

    if (play == NULL) {
        return;
    }
    const bool isStony = TooieBody_ReadState(&state, &view) && IsStonyActive(&state);

    ShatterShotsMeetingThrown(play);
    if (sHeldActor == NULL) {
        if (isStony && CanStonyCatch(&state) && FindIncomingProjectile(play, player, &incoming)) {
            CatchProjectile(play, &incoming);
            CarryHeld(play, player);
        }
        return;
    }
    if (!isStony || sHeldSeconds > HOLD_SECONDS) {
        DropHeld(play);
        return;
    }
    if (state.stateId == STONY_KICK_STATE) {
        ThrowHeld(play, player);
        return;
    }
    CarryHeld(play, player);
    BlockWithHeld(play, player);
}

static void SkipHeldUpdate(void* actor, bool* result) {
    if (actor == sHeldActor) {
        *result = false;
    }
}

static void ForgetDestroyedProjectile(void* actor) {
    if (actor == sHeldActor) {
        sHeldActor = NULL;
    }
    for (int32_t index = 0; index < MAX_THROWN; index++) {
        if (sThrownActors[index] == actor) {
            sThrownActors[index] = NULL;
        }
    }
}

static void ForgetProjectilesOnSceneInit(int16_t sceneNum) {
    sHeldActor = NULL;
    memset(sThrownActors, 0, sizeof(sThrownActors));
}

static bool IsHolding(void) {
    return sHeldActor != NULL;
}

static uint32_t CountCatches(void) {
    return sCatchCount;
}

static uint32_t CountThrows(void) {
    return sThrowCount;
}

static uint32_t CountDrops(void) {
    return sDropCount;
}

static const TooieCatchService kCatchService = { IsHolding, CountCatches, CountThrows, CountDrops };

void TooieCatch_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_PLAYER, UpdateCatch);
    SOH_REGISTER_HOOK_FOR_ID(api, ShouldActorUpdate, ACTOR_EN_NUTSBALL, SkipHeldUpdate);
    SOH_REGISTER_HOOK_FOR_ID(api, ShouldActorUpdate, ACTOR_EN_OKUTA, SkipHeldUpdate);
    SOH_REGISTER_HOOK(api, OnActorDestroy, ForgetDestroyedProjectile);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetProjectilesOnSceneInit);
    if (SOH_MOD_API_HAS(api, PublishService)) {
        api->PublishService(TOOIE_CATCH_SERVICE, (void*)&kCatchService);
    }
}
