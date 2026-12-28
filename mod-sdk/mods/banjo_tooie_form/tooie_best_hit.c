#include "tooie_best_hit.h"

#include "overlays/actors/ovl_En_Boom/z_en_boom.h"

// The game exports it without a header.
void CollisionCheck_AC(PlayState* play, CollisionCheckContext* colChkCtx, Collider* colAT);

#define STRIKE_DAMAGE 8
#define NO_DAMAGE 0
#define MAX_STRIKES_PER_FRAME 24
#define DAMAGE_TYPE_COUNT 32
#define DAMAGE_MASK 0xF

// A strike outlives its frame: the target reads the hit's flags and attacker in its next update. Barinade writes an
// attacking boomerang's own fields, so every attacker has a boomerang's size.
typedef struct Strike {
    EnBoom attacker;
    ColliderJntSph collider;
    ColliderJntSphElement element;
    const Collider* target;
} Strike;

// Strongest first among types that hurt alike. A Deku Nut only stuns; shields and mirrored light are no weapons.
static const uint32_t kTypes[] = {
    DMG_JUMP_GIANT,  DMG_EXPLOSIVE,    DMG_HAMMER_JUMP,  DMG_ARROW_LIGHT,  DMG_ARROW_FIRE,   DMG_MAGIC_FIRE,
    DMG_HOOKSHOT,    DMG_BOOMERANG,    DMG_SLINGSHOT,    DMG_JUMP_MASTER,  DMG_ARROW_ICE,    DMG_MAGIC_ICE,
    DMG_MAGIC_LIGHT, DMG_ARROW_NORMAL, DMG_SLASH_GIANT,  DMG_SPIN_GIANT,   DMG_HAMMER_SWING, DMG_SPIN_MASTER,
    DMG_SPIN_KOKIRI, DMG_JUMP_KOKIRI,  DMG_SLASH_MASTER, DMG_SLASH_KOKIRI, DMG_DEKU_STICK,
};
// Actors without a damage table pick their own types in code (a boss's eye takes the slingshot, then the sword), so
// the next ones of kTypes take turns, one every other frame, between two of the strongest.
#define TURN_COUNT 8

static Strike sStrikes[MAX_STRIKES_PER_FRAME];
static int32_t sStrikeCount;
static uint32_t sStrikeFrame;

static Strike* TakeStrike(const PlayState* play) {
    if (sStrikeFrame != play->gameplayFrames) {
        sStrikeFrame = play->gameplayFrames;
        sStrikeCount = 0;
    }
    return (sStrikeCount < MAX_STRIKES_PER_FRAME) ? &sStrikes[sStrikeCount++] : NULL;
}

static bool WasStruckThisFrame(const PlayState* play, const Collider* target) {
    for (int32_t index = 0; sStrikeFrame == play->gameplayFrames && index < sStrikeCount; index++) {
        if (sStrikes[index].target == target) {
            return true;
        }
    }
    return false;
}

static uint32_t ReadPartFlags(const ColliderInfo* part) {
    return (part->bumperFlags & BUMP_ON) ? part->bumper.dmgFlags : 0;
}

static uint32_t ReadAcceptedFlags(const Collider* target) {
    uint32_t flags = 0;

    switch (target->shape) {
        case COLSHAPE_JNTSPH: {
            const ColliderJntSph* spheres = (const ColliderJntSph*)target;

            for (int32_t index = 0; index < spheres->count; index++) {
                flags |= ReadPartFlags(&spheres->elements[index].info);
            }
            return flags;
        }
        case COLSHAPE_CYLINDER:
            return ReadPartFlags(&((const ColliderCylinder*)target)->info);
        case COLSHAPE_TRIS: {
            const ColliderTris* triangles = (const ColliderTris*)target;

            for (int32_t index = 0; index < triangles->count; index++) {
                flags |= ReadPartFlags(&triangles->elements[index].info);
            }
            return flags;
        }
        case COLSHAPE_QUAD:
            return ReadPartFlags(&((const ColliderQuad*)target)->info);
        default:
            return 0;
    }
}

static int32_t FindTableDamage(const DamageTable* table, uint32_t type) {
    for (int32_t bit = 0; bit < DAMAGE_TYPE_COUNT; bit++) {
        if (type == 1u << bit) {
            return table->table[bit] & DAMAGE_MASK;
        }
    }
    return NO_DAMAGE;
}

static bool FillStrike(PlayState* play, Strike* strike, const Actor* attacker, const Sphere16* sphere, uint32_t type) {
    ColliderInfo* info = &strike->element.info;
    Actor* actor = &strike->attacker.actor;

    if (attacker->update == NULL) {
        return false;
    }
    *strike = (Strike){ 0 };
    *actor = *attacker;
    actor->next = NULL;
    actor->prev = NULL;
    if (type == DMG_EXPLOSIVE) {
        actor->category = ACTORCAT_EXPLOSIVE;
    } else if (type == DMG_BOOMERANG) {
        actor->id = ACTOR_EN_BOOM;
    }
    strike->collider.base.actor = actor;
    strike->collider.base.atFlags = AT_ON | AT_TYPE_PLAYER;
    strike->collider.base.colType = COLTYPE_NONE;
    strike->collider.base.shape = COLSHAPE_JNTSPH;
    strike->collider.count = 1;
    strike->collider.elements = &strike->element;
    strike->element.dim.worldSphere = *sphere;
    strike->element.dim.scale = 1.0f;
    info->toucher.dmgFlags = type;
    info->toucher.damage = STRIKE_DAMAGE;
    info->toucherFlags = TOUCH_ON | TOUCH_SFX_NORMAL;
    return true;
}

// The game's own overlap check and hit bookkeeping, run for this pair alone.
static bool StrikeWithType(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target,
                           uint32_t type) {
    static CollisionCheckContext sPair;
    Strike* strike = TakeStrike(play);

    if (strike == NULL || !FillStrike(play, strike, attacker, sphere, type)) {
        return false;
    }
    sPair.colACCount = 1;
    sPair.colAC[0] = target;
    CollisionCheck_AC(play, &sPair, &strike->collider.base);
    if (strike->collider.base.atFlags & AT_HIT) {
        strike->target = target;
        return true;
    }
    sStrikeCount--;
    return false;
}

// Tries the types that deal `damage` by the table, strongest first.
static bool StrikeForDamage(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target,
                            uint32_t accepted, int32_t damage) {
    const DamageTable* table = target->actor->colChkInfo.damageTable;

    for (int32_t index = 0; index < ARRAY_COUNT(kTypes); index++) {
        if ((accepted & kTypes[index]) && FindTableDamage(table, kTypes[index]) == damage &&
            StrikeWithType(play, attacker, sphere, target, kTypes[index])) {
            return true;
        }
    }
    return false;
}

static bool StrikeByTable(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target,
                          uint32_t accepted) {
    for (int32_t damage = DAMAGE_MASK; damage > NO_DAMAGE; damage--) {
        if (StrikeForDamage(play, attacker, sphere, target, accepted, damage)) {
            return true;
        }
    }
    return false;
}

static uint32_t FindStrongestType(const Collider* target) {
    return (target->actor->id == ACTOR_BOSS_GANON2) ? DMG_JUMP_MASTER : kTypes[0];
}

static bool StrikeByTurns(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target,
                          uint32_t accepted) {
    const uint32_t turn = play->gameplayFrames / 2;
    // A slingshot's or boomerang's hit makes King Dodongo shut the mouth a bomb goes in.
    const bool isTurn = play->gameplayFrames % 2 != 0 && target->actor->id != ACTOR_BOSS_DODONGO;

    for (uint32_t index = 0; index < TURN_COUNT && isTurn; index++) {
        const uint32_t type = kTypes[1 + (index + turn) % TURN_COUNT];

        if ((accepted & type) && StrikeWithType(play, attacker, sphere, target, type)) {
            return true;
        }
    }
    // Ganon dies only to the Master Sword, so its jump attack leads for him.
    for (int32_t index = 0; index < ARRAY_COUNT(kTypes); index++) {
        const uint32_t type = (index == 0) ? FindStrongestType(target) : kTypes[index];

        if ((accepted & type) && StrikeWithType(play, attacker, sphere, target, type)) {
            return true;
        }
    }
    return false;
}

static bool StrikeOpenPart(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target) {
    const uint32_t accepted = ReadAcceptedFlags(target);

    if (WasStruckThisFrame(play, target)) {
        return true;
    }
    return (target->actor->colChkInfo.damageTable != NULL && StrikeByTable(play, attacker, sphere, target, accepted)) ||
           StrikeByTurns(play, attacker, sphere, target, accepted);
}

// An armoured part throws back the hit its owner takes on an open one, so the open ones in reach are struck instead.
static bool StrikePastGuard(PlayState* play, const Actor* attacker, const Sphere16* sphere, const Collider* guard) {
    const CollisionCheckContext* checks = &play->colChkCtx;
    bool hasLanded = false;

    for (int32_t index = 0; index < checks->colACCount; index++) {
        Collider* part = checks->colAC[index];

        if (part != NULL && part->actor == guard->actor && (part->acFlags & (AC_ON | AC_HARD)) == AC_ON) {
            hasLanded = StrikeOpenPart(play, attacker, sphere, part) || hasLanded;
        }
    }
    return hasLanded;
}

bool TooieBestHit_Strike(PlayState* play, const Actor* attacker, const Sphere16* sphere, Collider* target) {
    if (target->actor == NULL) {
        return false;
    }
    if (!(target->acFlags & AC_HARD)) {
        return StrikeOpenPart(play, attacker, sphere, target);
    }
    return WasStruckThisFrame(play, target) || StrikePastGuard(play, attacker, sphere, target) ||
           StrikeByTurns(play, attacker, sphere, target, ReadAcceptedFlags(target));
}
