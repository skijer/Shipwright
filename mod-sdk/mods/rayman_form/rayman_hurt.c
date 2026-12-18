// Each attack's hit type and push, from Rayman 2's own hit handling (rayman2-spike/out/ai/rayman_ai.txt) and the
// traces named below (rayman2-spike/bizhawk/runs); on the ground he slides at the push's horizontal speed.
#include "rayman_hurt.h"

#include "rayman_enemy_base.h"

#define ANY_DAMAGE 0
#define OOT_DAMAGE_PER_HP 4
// z_player.c pushes Link off at 4 units per 1/30 s on every hit.
#define OOT_PUSH_METRES_PER_SECOND (4.0f * 30.0f / RAYMAN_GAME_UNITS_PER_METRE)

typedef enum AttackCollider {
    ATTACK_BY_ANY,
    ATTACK_BY_BODY,
    ATTACK_BY_STRIKE,
} AttackCollider;

typedef struct EnemyAttack {
    const char* actorKey;
    AttackCollider collider;
    uint8_t damageHp;
    RaymanHurtKind kind;
    float pushMin;
    float pushMax;
} EnemyAttack;

typedef struct ProjectileAttack {
    const char* levelName;
    uint16_t familyIndex;
    float push;
} ProjectileAttack;

// chicken: its push loses to its own hit's priority (m2_idle). spider, shell: type 5 (spider.md, shell.md; rb_bite).
// henchman melee: snd_hm_*. bomb: its own speed, drawn from 12-18 m/s (helicopter_bomb.md). ninja: m1_k, l, n, o.
// barrel: type 2 (m4_wb2). The jano's chew is type 56 in Rayman 2, a lost life, with no push.
static const EnemyAttack kEnemyAttacks[] = {
    { "rayman_form.enemy.zombie_chicken", ATTACK_BY_ANY, ANY_DAMAGE, RAYMAN_HURT_FLINCH, 0.0f, 0.0f },
    { "rayman_form.enemy.spider", ATTACK_BY_ANY, ANY_DAMAGE, RAYMAN_HURT_BLINK, 0.0f, 0.0f },
    { "rayman_form.enemy.shell", ATTACK_BY_ANY, ANY_DAMAGE, RAYMAN_HURT_BLINK, 0.0f, 0.0f },
    { "rayman_form.enemy.henchman_800", ATTACK_BY_STRIKE, ANY_DAMAGE, RAYMAN_HURT_FLINCH, 9.3f, 9.3f },
    { "rayman_form.enemy.helicopter_bomb", ATTACK_BY_ANY, ANY_DAMAGE, RAYMAN_HURT_FLINCH, 12.0f, 18.0f },
    { "rayman_form.enemy.ninja_henchman", ATTACK_BY_STRIKE, 1, RAYMAN_HURT_STUN, 0.0f, 0.0f },
    { "rayman_form.enemy.ninja_henchman", ATTACK_BY_STRIKE, 3, RAYMAN_HURT_FLINCH, 0.9f, 0.9f },
    { "rayman_form.enemy.ninja_henchman", ATTACK_BY_STRIKE, 5, RAYMAN_HURT_FLINCH, 1.0f, 1.0f },
    { "rayman_form.enemy.barrel_pirate", ATTACK_BY_ANY, ANY_DAMAGE, RAYMAN_HURT_KNOCKDOWN, 0.0f, 0.0f },
    { "rayman_form.enemy.mini_jano", ATTACK_BY_STRIKE, ANY_DAMAGE, RAYMAN_HURT_FLINCH, 0.0f, 0.0f },
};

// The henchman's shot (snd_hs_*), and the jano's fireball at half its 12.84 m/s (mini_jano.md; m3_v10_projtrace).
static const ProjectileAttack kProjectileAttacks[] = {
    { "morb_10", 0x8008, 3.9f },
    { "Vulca_10", 0x33, 6.42f },
};

static const SOHModApi* sApi;
static int16_t sAttackerIds[ARRAY_COUNT(kEnemyAttacks)];
static bool sAreIdsResolved;

static void ResolveAttackerIds(void) {
    if (sAreIdsResolved || sApi == NULL || !SOH_MOD_API_HAS(sApi, GetActorId)) {
        return;
    }
    for (size_t index = 0; index < ARRAY_COUNT(kEnemyAttacks); index++) {
        sAttackerIds[index] = sApi->GetActorId(kEnemyAttacks[index].actorKey);
    }
    sAreIdsResolved = true;
}

static bool IsByCollider(const RaymanEnemy* enemy, const ColliderInfo* hitBy, AttackCollider collider) {
    switch (collider) {
        case ATTACK_BY_BODY:
            return hitBy == &enemy->body.info;
        case ATTACK_BY_STRIKE:
            return hitBy == &enemy->strike.info;
        case ATTACK_BY_ANY:
            return true;
        default:
            return false;
    }
}

static RaymanHurtReaction GetVanillaEnemyReaction(const Player* player) {
    const bool isKnockedDown = player->actor.colChkInfo.acHitEffect == HIT_SPECIAL_EFFECT_KNOCKBACK;

    return (RaymanHurtReaction){ isKnockedDown ? RAYMAN_HURT_KNOCKDOWN : RAYMAN_HURT_FLINCH,
                                 OOT_PUSH_METRES_PER_SECOND };
}

static const EnemyAttack* FindEnemyAttack(const Actor* attacker, const ColliderInfo* hitBy) {
    const RaymanEnemy* enemy = (const RaymanEnemy*)attacker;
    const uint8_t damageHp = (hitBy != NULL) ? hitBy->toucher.damage / OOT_DAMAGE_PER_HP : ANY_DAMAGE;

    ResolveAttackerIds();
    for (size_t index = 0; index < ARRAY_COUNT(kEnemyAttacks); index++) {
        const EnemyAttack* attack = &kEnemyAttacks[index];

        if (sAttackerIds[index] != attacker->id || !IsByCollider(enemy, hitBy, attack->collider)) {
            continue;
        }
        if (attack->damageHp == ANY_DAMAGE || attack->damageHp == damageHp) {
            return attack;
        }
    }
    return NULL;
}

static const ProjectileAttack* FindProjectileAttack(const RaymanProjectileDefinition* projectile) {
    for (size_t index = 0; index < ARRAY_COUNT(kProjectileAttacks); index++) {
        const ProjectileAttack* attack = &kProjectileAttacks[index];

        if (attack->familyIndex == projectile->familyIndex && strcmp(attack->levelName, projectile->levelName) == 0) {
            return attack;
        }
    }
    return NULL;
}

RaymanHurtReaction RaymanHurt_GetReaction(const Player* player) {
    const Actor* attacker = (player->cylinder.base.acFlags & AC_HIT) ? player->cylinder.base.ac : NULL;

    if (attacker == NULL) {
        return (RaymanHurtReaction){ RAYMAN_HURT_FLINCH, 0.0f };
    }

    const RaymanProjectileDefinition* projectile = RaymanEnemy_GetProjectileDefinition(attacker);

    if (projectile != NULL) {
        const ProjectileAttack* shot = FindProjectileAttack(projectile);

        return (RaymanHurtReaction){ RAYMAN_HURT_FLINCH, (shot != NULL) ? shot->push : OOT_PUSH_METRES_PER_SECOND };
    }

    const EnemyAttack* attack = FindEnemyAttack(attacker, player->cylinder.info.acHitInfo);

    if (attack == NULL) {
        return GetVanillaEnemyReaction(player);
    }
    return (RaymanHurtReaction){ attack->kind, attack->pushMin + Rand_ZeroOne() * (attack->pushMax - attack->pushMin) };
}

void RaymanHurt_Register(const SOHModApi* api) {
    sApi = api;
}
