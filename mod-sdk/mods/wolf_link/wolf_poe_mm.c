// MM's Poes: Ikana's Poes, the Spirit House's Poe Sisters, and the Big Poes of the Well and Dampe's house.
#include "wolf_poe_kinds.h"

#ifdef S2H_MOD
#include "overlays/actors/ovl_En_Bigpo/z_en_bigpo.h"
#include "overlays/actors/ovl_En_Po_Sisters/z_en_po_sisters.h"
#include "overlays/actors/ovl_En_Poh/z_en_poh.h"

void func_80B2CFF8(EnPoh* poe);
void EnPoSisters_SetupDamageFlinch(EnPoSisters* poe);
void EnPoSisters_MegSurroundPlayer(EnPoSisters* poe, PlayState* play);
void EnBigpo_HitStun(EnBigpo* poe);

// The wolf's bite is a sword blow to MM: bit 9 of a damage table, whose entry picks a multiplier of the bite.
#define BITE_DAMAGE_INDEX 9
#define DAMAGE_TABLE_MULTIPLIER_MASK 0xF

#define SISTER_SPIN_ATTACK_EFFECT 0xE
#define BIG_POE_IMMUNE_EFFECT 0xF
#define SPAWN_HEALTH_POE 3
#define SPAWN_HEALTH_SISTER 6
#define SPAWN_HEALTH_BIG_POE 10

// The Big Poe's actor also plays the fires it gathers from.
static bool IsBigPoeItself(const Actor* actor) {
    return actor->params == BIG_POE_TYPE_REGULAR || actor->params == BIG_POE_TYPE_SUMMONED;
}

bool IsWolfPoe(const Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_POH:
            return true;
        case ACTOR_EN_PO_SISTERS:
            // Meg's clones vanish at any touch: only a real sister can be held.
            return ((const EnPoSisters*)actor)->megCloneId == POE_SISTERS_MEG_REAL;
        case ACTOR_EN_BIGPO:
            return IsBigPoeItself(actor);
        default:
            return false;
    }
}

u8* GetPoeAlpha(Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)actor)->unk_197;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)actor)->color.a;
        case ACTOR_EN_BIGPO:
            return &((EnBigpo*)actor)->mainColor.a;
        default:
            return NULL;
    }
}

SkelAnime* GetPoeSkelAnime(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)poe)->skelAnime;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)poe)->skelAnime;
        case ACTOR_EN_BIGPO:
            return &((EnBigpo*)poe)->skelAnime;
        default:
            return NULL;
    }
}

AnimationHeader* GetPoeDamagedAnim(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return (AnimationHeader*)gPoeDamagedAnim;
        case ACTOR_EN_PO_SISTERS:
            return (AnimationHeader*)gPoeSistersDamagedAnim;
        case ACTOR_EN_BIGPO:
            return (AnimationHeader*)gBigPoeShockAnim;
        default:
            return NULL;
    }
}

ColliderCylinder* GetPoeCollider(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)poe)->colliderCylinder;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)poe)->collider;
        case ACTOR_EN_BIGPO:
            return &((EnBigpo*)poe)->collider;
        default:
            return NULL;
    }
}

u8 GetPoeSpawnHealth(const Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_PO_SISTERS:
            return SPAWN_HEALTH_SISTER;
        case ACTOR_EN_BIGPO:
            return SPAWN_HEALTH_BIG_POE;
        default:
            return SPAWN_HEALTH_POE;
    }
}

// CollisionCheck_GetDamageAndEffectOnElementAC's multipliers.
static f32 GetDamageMultiplier(u8 entry) {
    static const f32 kMultipliers[] = { 0.0f, 1.0f, 2.0f, 0.5f, 0.25f, 3.0f, 4.0f };
    u8 index = entry & DAMAGE_TABLE_MULTIPLIER_MASK;
    return index < ARRAY_COUNT(kMultipliers) ? kMultipliers[index] : 1.0f;
}

s32 GetPoeBiteDamage(const Actor* poe) {
    const DamageTable* table = poe->colChkInfo.damageTable;
    f32 multiplier = table != NULL ? GetDamageMultiplier(table->attack[BITE_DAMAGE_INDEX]) : 1.0f;
    s32 damage = (s32)(DAMAGE_WEAK / WOLF_HIT_DAMAGE_DIVISOR * multiplier);
    return MAX(damage, 1);
}

// Each Poe turns from a blow through its collider's last hit, so it points at the wolf's own bite.
static void AimPoeBlow(ColliderCylinder* collider, Actor* attacker) {
    collider->base.ac = attacker;
    collider->elem.acHitElem = &gAttackCylinder.elem;
}

static void StrikeBigPoeDead(EnBigpo* bigPoe, Actor* attacker) {
    bigPoe->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    Actor_PlaySfx(&bigPoe->actor, NA_SE_EN_PO_DEAD);
    if (bigPoe->actor.params == BIG_POE_TYPE_SUMMONED) {
        Audio_RestorePrevBgm();
    }
    AimPoeBlow(&bigPoe->collider, attacker);
    EnBigpo_HitStun(bigPoe);
}

void StrikePoeDead(PlayState* play, Actor* poe, Actor* attacker) {
    Enemy_StartFinishingBlow(play, poe);
    switch (poe->id) {
        case ACTOR_EN_POH:
            AimPoeBlow(&((EnPoh*)poe)->colliderCylinder, attacker);
            Actor_PlaySfx(poe, NA_SE_EN_PO_DEAD);
            func_80B2CFF8((EnPoh*)poe);
            break;
        case ACTOR_EN_PO_SISTERS:
            AimPoeBlow(&((EnPoSisters*)poe)->collider, attacker);
            Actor_PlaySfx(poe, NA_SE_EN_PO_SISTER_DEAD);
            EnPoSisters_SetupDamageFlinch((EnPoSisters*)poe);
            break;
        case ACTOR_EN_BIGPO:
            StrikeBigPoeDead((EnBigpo*)poe, attacker);
            break;
        default:
            Actor_Kill(poe);
            break;
    }
}

// The Sisters' hard shell and Meg among her clones; the Big Poe's hard collider and its immune hits.
bool IsPoeHitShrugged(Actor* poe, const ColliderCylinder* collider) {
    switch (poe->id) {
        case ACTOR_EN_PO_SISTERS: {
            const EnPoSisters* sister = (const EnPoSisters*)poe;
            bool isMegAmongClones = sister->type == POE_SISTERS_TYPE_MEG &&
                                    poe->colChkInfo.damageEffect == SISTER_SPIN_ATTACK_EFFECT &&
                                    sister->actionFunc == EnPoSisters_MegSurroundPlayer;
            return collider->base.colMaterial == COL_MATERIAL_METAL || isMegAmongClones;
        }
        case ACTOR_EN_BIGPO:
            return (collider->base.acFlags & AC_HARD) || poe->colChkInfo.damageEffect == BIG_POE_IMMUNE_EFFECT;
        default:
            return false;
    }
}
#endif
