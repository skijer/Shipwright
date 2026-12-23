// OoT's Poes: the field Poes, the Composer brothers and the Sisters.
#include "wolf_poe_kinds.h"

#ifndef S2H_MOD
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "overlays/actors/ovl_En_Po_Field/z_en_po_field.h"
#include "overlays/actors/ovl_En_Po_Sisters/z_en_po_sisters.h"
#include "overlays/actors/ovl_En_Poh/z_en_poh.h"
#include "objects/object_po_composer/object_po_composer.h"
#include "objects/object_po_field/object_po_field.h"
#include "objects/object_po_sisters/object_po_sisters.h"
#include "objects/object_poh/object_poh.h"

void func_80ADE28C(EnPoh* poe);
void EnPoField_SetupDamage(EnPoField* poe);
void func_80AD95D8(EnPoSisters* poe);
void func_80ADB770(EnPoSisters* poe, PlayState* play);

// The wolf's weak bite is a Kokiri slash to OoT, whose entry is bit 8 of a damage table.
#define BITE_DAMAGE_INDEX 8
#define DAMAGE_TABLE_AMOUNT_MASK 0xF

#define SISTER_SWORD_EFFECT 0xE
#define SPAWN_HEALTH_POE 4
#define SPAWN_HEALTH_SISTER 10

bool IsWolfPoe(const Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_POH:
        case ACTOR_EN_PO_FIELD:
            return true;
        case ACTOR_EN_PO_SISTERS:
            // Meg's clones vanish at any touch: only a real sister can be held.
            return ((const EnPoSisters*)actor)->unk_195 == 0;
        default:
            return false;
    }
}

u8* GetPoeAlpha(Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)actor)->lightColor.a;
        case ACTOR_EN_PO_FIELD:
            return &((EnPoField*)actor)->lightColor.a;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)actor)->unk_22E.a;
        default:
            return NULL;
    }
}

SkelAnime* GetPoeSkelAnime(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)poe)->skelAnime;
        case ACTOR_EN_PO_FIELD:
            return &((EnPoField*)poe)->skelAnime;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)poe)->skelAnime;
        default:
            return NULL;
    }
}

AnimationHeader* GetPoeDamagedAnim(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return (AnimationHeader*)(((EnPoh*)poe)->infoIdx == EN_POH_INFO_NORMAL ? gPoeDamagedAnim
                                                                                    : gPoeComposerDamagedAnim);
        case ACTOR_EN_PO_FIELD:
            return (AnimationHeader*)gPoeFieldDamagedAnim;
        case ACTOR_EN_PO_SISTERS:
            return (AnimationHeader*)gPoeSistersDamagedAnim;
        default:
            return NULL;
    }
}

ColliderCylinder* GetPoeCollider(Actor* poe) {
    switch (poe->id) {
        case ACTOR_EN_POH:
            return &((EnPoh*)poe)->colliderCyl;
        case ACTOR_EN_PO_FIELD:
            return &((EnPoField*)poe)->collider;
        case ACTOR_EN_PO_SISTERS:
            return &((EnPoSisters*)poe)->collider;
        default:
            return NULL;
    }
}

u8 GetPoeSpawnHealth(const Actor* poe) {
    return poe->id == ACTOR_EN_PO_SISTERS ? SPAWN_HEALTH_SISTER : SPAWN_HEALTH_POE;
}

s32 GetPoeBiteDamage(const Actor* poe) {
    const DamageTable* table = poe->colChkInfo.damageTable;
    s32 damage = table != NULL ? (table->table[BITE_DAMAGE_INDEX] & DAMAGE_TABLE_AMOUNT_MASK) : 1;
    return MAX(damage, 1);
}

// EnPoh and EnPoField turn from a blow through their collider's last hit, so it points at the wolf's own bite.
static void AimPoeBlow(ColliderCylinder* collider, Actor* attacker) {
    collider->base.ac = attacker;
    collider->info.acHitInfo = &gAttackCylinder.info;
}

void StrikePoeDead(PlayState* play, Actor* poe, Actor* attacker) {
    Enemy_StartFinishingBlow(play, poe);
    switch (poe->id) {
        case ACTOR_EN_POH:
            AimPoeBlow(&((EnPoh*)poe)->colliderCyl, attacker);
            Audio_PlayActorSound2(poe, NA_SE_EN_PO_DEAD);
            func_80ADE28C((EnPoh*)poe);
            break;
        case ACTOR_EN_PO_FIELD:
            AimPoeBlow(&((EnPoField*)poe)->collider, attacker);
            Audio_PlayActorSound2(poe, NA_SE_EN_PO_DEAD);
            EnPoField_SetupDamage((EnPoField*)poe);
            break;
        case ACTOR_EN_PO_SISTERS:
            ((EnPoSisters*)poe)->collider.base.ac = NULL;
            Audio_PlayActorSound2(poe, NA_SE_EN_PO_SISTER_DEAD);
            GameInteractor_ExecuteOnEnemyDefeat(poe);
            func_80AD95D8((EnPoSisters*)poe);
            break;
        default:
            Actor_Kill(poe);
            break;
    }
}

// The Sisters' hard shell, and Meg hiding among her clones.
bool IsPoeHitShrugged(Actor* poe, const ColliderCylinder* collider) {
    if (poe->id != ACTOR_EN_PO_SISTERS) {
        return false;
    }
    EnPoSisters* sister = (EnPoSisters*)poe;
    bool isMegAmongClones = sister->unk_194 == 0 && poe->colChkInfo.damageEffect == SISTER_SWORD_EFFECT &&
                            sister->actionFunc == func_80ADB770;
    return collider->base.colType == COLTYPE_METAL || isMegAmongClones;
}
#endif
