#include "tooie_super_attack.h"

#include "soh/ModApi/BossSuperDamage/BossSuperDamage.h"

#include "tooie_attacks.h"

// The game holds one super attack, the Fierce Deity mod's when it is there: that one asks this service too.
#define EXTRA_SUPER_ATTACK_SERVICE "boss.super_attack.extra"
#define KICK_REACH 150.0f
#define GOLIATH_DAMAGE 4

static const SOHModApi* sApi;

static bool IsStriking(PlayState* play) {
    return TooieAttacks_IsGoliathStriking();
}

static bool IsFormActive(PlayState* play) {
    return TooieAttacks_IsGoliath();
}

static bool DoesReach(PlayState* play, Vec3f* target, f32 range) {
    return TooieAttacks_IsGoliath() && Math_Vec3f_DistXYZ(&GET_PLAYER(play)->actor.world.pos, target) < range;
}

static f32 GetReach(PlayState* play) {
    return TooieAttacks_IsGoliathStriking() ? KICK_REACH : 0.0f;
}

static u8 GetDamage(PlayState* play) {
    return GOLIATH_DAMAGE;
}

static const SOHBossSuperAttack kGoliathAttack = { IsStriking, IsFormActive, DoesReach, GetReach, GetDamage };

// Waits for every mod to load, so the Fierce Deity's own attack is never left out.
static void ProvideSuperAttack(int16_t sceneNum) {
    if (sApi->FindService(SOH_BOSS_SUPER_ATTACK_SERVICE) == NULL) {
        sApi->PublishService(SOH_BOSS_SUPER_ATTACK_SERVICE, (void*)&kGoliathAttack);
    }
}

void TooieSuperAttack_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, PublishService) || !SOH_MOD_API_HAS(api, FindService)) {
        return;
    }
    api->PublishService(EXTRA_SUPER_ATTACK_SERVICE, (void*)&kGoliathAttack);
    SOH_REGISTER_HOOK(api, OnSceneInit, ProvideSuperAttack);
}
