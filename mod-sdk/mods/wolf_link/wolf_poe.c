// TP's e_po wolf states on the game's Poes: ACT_WOLF_BITE holds one in the wolf's jaws, ACT_DEAD lays it down for
// the down-pull. The kill itself runs each Poe's own lethal-hit branch, so its death, soul and flags still follow.
#include "wolf_poe_kinds.h"

// e_po_wolfbite lets go after the fourth bite; e_po_dead's revive, down-flag and soul timers, in TP frames.
#define POE_BITES_BEFORE_BRUSH 4
#define POE_REVIVE_TIME 150.0f
#define POE_DOWN_FLAG_DELAY 7.0f
#define POE_PULL_TIME 200.0f

#define POE_FREEZE_FRAMES 2
#define POE_HOLD_LEASE 2
#define POE_FALL_GRAVITY 1.0f
#define POE_FALL_MAX_SPEED 20.0f
#define POE_GROUND_PROBE 50.0f
#define POE_DAMAGED_MORPH -3.0f

typedef struct {
    Actor* poe;
    s32 bites;
    s32 lease;
} HangedPoe;

typedef struct {
    Actor* poe;
    s32 flagTimer;
    s32 lifeTimer;
    f32 fallSpeed;
    f32 groundY;
    bool isLaid;
    bool isPulled;
    bool wasTargetable;
} DownPoe;

static HangedPoe sHanged;
static DownPoe sDown;

static void PlayPoeDamaged(Actor* poe) {
    SkelAnime* skelAnime = GetPoeSkelAnime(poe);
    AnimationHeader* anim = GetPoeDamagedAnim(poe);
    if (skelAnime != NULL && anim != NULL) {
        Animation_MorphToPlayOnce(skelAnime, anim, POE_DAMAGED_MORPH);
    }
    Audio_PlayActorSound2(poe, NA_SE_EN_PO_DAMAGE);
}

// A frozen actor skips its own update: the Poe stays in the jaws or on the ground while its pose still plays.
// True once that pose has played out.
static bool FreezePoe(Actor* poe) {
    poe->freezeTimer = POE_FREEZE_FRAMES;
    WOLF_ACTOR_SPEED(poe) = 0.0f;
    SkelAnime* skelAnime = GetPoeSkelAnime(poe);
    return skelAnime == NULL || SkelAnime_Update(skelAnime);
}

static f32 FindPoeGround(PlayState* play, Actor* poe) {
    Vec3f probe = poe->world.pos;
    probe.y += POE_GROUND_PROBE;
    CollisionPoly* poly;
    f32 floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
    return floorY > BGCHECK_Y_MIN ? floorY : poe->world.pos.y;
}

static void RevivePoe(Actor* poe) {
    poe->colChkInfo.health = GetPoeSpawnHealth(poe);
    if (sDown.wasTargetable) {
        poe->flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    }
    Audio_PlayActorSound2(poe, NA_SE_EN_PO_LAUGH);
    sDown.poe = NULL;
}

// TP's e_po_dead entry: the Poe drops out of the lock-on and falls, to lie there until pulled or revived.
static void KnockPoeDown(PlayState* play, Actor* poe) {
    if (sDown.poe != NULL && sDown.poe != poe && IsLiveActor(play, sDown.poe)) {
        RevivePoe(sDown.poe);
    }
    if (sHanged.poe == poe) {
        sHanged.poe = NULL;
    }
    sDown.poe = poe;
    sDown.fallSpeed = 0.0f;
    sDown.groundY = FindPoeGround(play, poe);
    sDown.isLaid = false;
    sDown.isPulled = false;
    sDown.wasTargetable = (poe->flags & ACTOR_FLAG_ATTENTION_ENABLED) != 0;
    poe->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    poe->colChkInfo.health = 0;
    u8* alpha = GetPoeAlpha(poe);
    if (alpha != NULL) {
        *alpha = 255;
    }
    PlayPoeDamaged(poe);
}

void HoldWolfPoe(Actor* poe) {
    if (sHanged.poe != poe) {
        sHanged.poe = poe;
        sHanged.bites = 0;
        PlayPoeDamaged(poe);
    }
    sHanged.lease = POE_HOLD_LEASE;
}

bool BiteWolfPoe(PlayState* play, Actor* poe, bool isKillingBite) {
    if (sHanged.poe != poe) {
        return true;
    }
    s32 damage = isKillingBite ? poe->colChkInfo.health : GetPoeBiteDamage(poe);
    poe->colChkInfo.health = MAX(poe->colChkInfo.health - damage, 0);
    sHanged.bites++;
    if (poe->colChkInfo.health == 0) {
        KnockPoeDown(play, poe);
        return true;
    }
    PlayPoeDamaged(poe);
    if (sHanged.bites >= POE_BITES_BEFORE_BRUSH) {
        sHanged.poe = NULL;
        return true;
    }
    return false;
}

bool IsWolfPoeDown(const Actor* poe) {
    return poe != NULL && poe == sDown.poe;
}

Actor* GetWolfFinishablePoe(void) {
    return sDown.poe != NULL && sDown.isLaid && sDown.flagTimer == 0 && !sDown.isPulled ? sDown.poe : NULL;
}

// TP's onWolfDownPullFlg: the soul is on its way out, so the Poe no longer revives.
void PullWolfPoe(void) {
    sDown.isPulled = true;
    sDown.lifeTimer = TpFrames(POE_PULL_TIME);
}

void FinishWolfPoe(PlayState* play, Actor* attacker) {
    Actor* poe = sDown.poe;
    sDown.poe = NULL;
    if (poe == NULL || !IsLiveActor(play, poe)) {
        return;
    }
    poe->freezeTimer = 0;
    StrikePoeDead(play, poe, attacker);
}

static bool IsWolfAttacker(PlayState* play, const Actor* attacker) {
    bool isWolfLink = gIsWolf && attacker == &GET_PLAYER(play)->actor;
    return attacker != NULL && (isWolfLink || (gPartner != NULL && attacker == &gPartner->actor));
}

static bool IsAnyWolfHere(PlayState* play) {
    return gIsWolf || (gPartner != NULL && IsLiveActor(play, &gPartner->actor));
}

static bool IsLethalWolfHit(PlayState* play, Actor* poe, const ColliderCylinder* collider) {
    u8 damage = poe->colChkInfo.damage;
    return (collider->base.acFlags & AC_HIT) && IsWolfAttacker(play, collider->base.ac) && damage > 0 &&
           poe->colChkInfo.health > 0 && damage >= poe->colChkInfo.health && !IsPoeHitShrugged(poe, collider);
}

// Wolf code runs in the player's update, ahead of every enemy: a lethal wolf hit is caught before the Poe's own
// update turns it into its own death, and becomes TP's knock-down.
static void CatchLethalWolfHits(PlayState* play) {
    for (Actor* actor = WOLF_FIRST_ACTOR(play, ACTORCAT_ENEMY); actor != NULL; actor = actor->next) {
        ColliderCylinder* collider = IsWolfPoe(actor) ? GetPoeCollider(actor) : NULL;
        if (collider == NULL || !IsLethalWolfHit(play, actor, collider)) {
            continue;
        }
        collider->base.acFlags &= ~AC_HIT;
        actor->colChkInfo.damage = 0;
        KnockPoeDown(play, actor);
    }
}

static void UpdateHangedPoe(PlayState* play) {
    if (sHanged.poe == NULL) {
        return;
    }
    if (!IsLiveActor(play, sHanged.poe) || sHanged.lease-- <= 0) {
        sHanged.poe = NULL;
        return;
    }
    FreezePoe(sHanged.poe);
}

// True once the Poe lies on the ground.
static bool DropPoe(Actor* poe) {
    if (poe->world.pos.y <= sDown.groundY) {
        return true;
    }
    sDown.fallSpeed = MAX(sDown.fallSpeed - POE_FALL_GRAVITY, -POE_FALL_MAX_SPEED);
    poe->world.pos.y = MAX(poe->world.pos.y + sDown.fallSpeed, sDown.groundY);
    return false;
}

// TP's e_po_dead case 1: the revive and down-flag timers start once the fall has played out.
static void LayPoe(void) {
    sDown.isLaid = true;
    sDown.flagTimer = TpFrames(POE_DOWN_FLAG_DELAY);
    sDown.lifeTimer = TpFrames(POE_REVIVE_TIME);
}

// TP's e_po_dead: an unpulled Poe gets up when its time is out or no wolf is left; a pulled one gives up its soul.
static void UpdateDownPoe(PlayState* play) {
    Actor* poe = sDown.poe;
    if (poe == NULL) {
        return;
    }
    if (!IsLiveActor(play, poe)) {
        sDown.poe = NULL;
        return;
    }
    bool hasPosePlayed = FreezePoe(poe);
    bool isOnGround = DropPoe(poe);
    if (!sDown.isLaid) {
        if (hasPosePlayed && isOnGround) {
            LayPoe();
        }
        return;
    }
    if (sDown.flagTimer > 0) {
        sDown.flagTimer--;
    }
    if (sDown.lifeTimer > 0) {
        sDown.lifeTimer--;
    }
    bool isTimeOut = sDown.lifeTimer == 0;
    if (sDown.isPulled && isTimeOut) {
        FinishWolfPoe(play, &GET_PLAYER(play)->actor);
    } else if (!sDown.isPulled && (isTimeOut || !IsAnyWolfHere(play))) {
        RevivePoe(poe);
    }
}

void UpdateWolfPoes(PlayState* play) {
    CatchLethalWolfHits(play);
    UpdateHangedPoe(play);
    UpdateDownPoe(play);
}

void ForgetWolfPoes(void) {
    memset(&sHanged, 0, sizeof(sHanged));
    memset(&sDown, 0, sizeof(sDown));
}
