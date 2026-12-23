// MM's killing bites: a Dinofos takes a forged lethal hit, so its own damage branch also counts it out of its
// fight and restores the music; a Garo would only guard one, so it goes straight to its own death.
#include "wolf_hang_kill.h"

#ifdef S2H_MOD
#include "overlays/actors/ovl_En_Dinofos/z_en_dinofos.h"
#include "overlays/actors/ovl_En_Jso/z_en_jso.h"
#include "overlays/actors/ovl_En_Jso2/z_en_jso2.h"

void EnJso_SetupDead(EnJso* garo, PlayState* play);
void EnJso2_SetupDead(EnJso2* garoMaster, PlayState* play);

#define DAMAGE_EFFECT_NONE 0

bool IsHangKillTarget(const Actor* enemy) {
    return enemy->id == ACTOR_EN_DINOFOS || enemy->id == ACTOR_EN_JSO || enemy->id == ACTOR_EN_JSO2;
}

// Assumes the wolf's attack cylinder was set up by the bite: the enemy reads the blow from it.
static void ForgeLethalBite(Actor* enemy, Collider* collider, ColliderElement* element) {
    collider->acFlags |= AC_HIT;
    collider->ac = gAttackCylinder.base.actor;
    element->acElemFlags |= ACELEM_HIT;
    element->acHit = &gAttackCylinder.base;
    element->acHitElem = &gAttackCylinder.elem;
    enemy->colChkInfo.damage = enemy->colChkInfo.health;
    enemy->colChkInfo.damageEffect = DAMAGE_EFFECT_NONE;
}

static void KillDinofos(EnDinofos* dinofos) {
    ForgeLethalBite(&dinofos->actor, &dinofos->bodyAndFireCollider.base,
                    &dinofos->bodyAndFireCollider.elements[0].base);
}

static void KillGaro(PlayState* play, EnJso* garo) {
    garo->actor.colChkInfo.health = 0;
    EnJso_SetupDead(garo, play);
}

static void KillGaroMaster(PlayState* play, EnJso2* garoMaster) {
    garoMaster->actor.colChkInfo.health = 0;
    EnJso2_SetupDead(garoMaster, play);
}

void KillHungEnemy(PlayState* play, Actor* enemy) {
    if (enemy->colChkInfo.health == 0) {
        return;
    }
    switch (enemy->id) {
        case ACTOR_EN_DINOFOS:
            KillDinofos((EnDinofos*)enemy);
            break;
        case ACTOR_EN_JSO:
            KillGaro(play, (EnJso*)enemy);
            break;
        case ACTOR_EN_JSO2:
            KillGaroMaster(play, (EnJso2*)enemy);
            break;
        default:
            enemy->colChkInfo.health = 0;
            Actor_Kill(enemy);
            break;
    }
}
#endif
