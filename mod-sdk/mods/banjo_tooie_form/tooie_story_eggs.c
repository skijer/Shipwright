#include "tooie_story_eggs.h"

#include "tooie_story_items.h"
#include "overlays/actors/ovl_Obj_Syokudai/z_obj_syokudai.h"

// Barinade cuts its supports high over where its actor stands.
#define TARGET_REACH 400.0f
#define BEEHIVE_REACH 60.0f
#define FLAME_HEIGHT 67.0f
#define FLAME_REACH 30.0f
#define PICKUP_REACH 35.0f
#define CARRY_SPEED 30.0f
#define CATCH_DISTANCE 40.0f
#define DROP_GRAVITY (-0.9f)
#define FLOOR_CONTACT_FLAGS 0x3

// What only the item's own weapon hurts, and a plain egg does not.
static const struct {
    int16_t actorId;
    ItemID item;
    uint32_t damageFlags;
} kTargets[] = {
    { ACTOR_EN_BA, ITEM_BOOMERANG, DMG_BOOMERANG },
    { ACTOR_BOSS_VA, ITEM_BOOMERANG, DMG_BOOMERANG },
    { ACTOR_BOSS_MO, ITEM_HOOKSHOT, DMG_HOOKSHOT },
    { ACTOR_BOSS_GANON, ITEM_ARROW_LIGHT, DMG_ARROW_LIGHT },
    { ACTOR_BOSS_GANON2, ITEM_ARROW_LIGHT, DMG_ARROW_LIGHT },
    { ACTOR_DEMO_KEKKAI, ITEM_ARROW_LIGHT, DMG_ARROW_LIGHT },
    { ACTOR_OBJ_LIGHTSWITCH, ITEM_ARROW_LIGHT, DMG_ARROW_LIGHT },
};

typedef bool (*ActorTest)(const Actor* actor);

static Actor* sFetched;

static bool IsOwned(ItemID item) {
    const uint8_t owned = INV_CONTENT(item);

    return owned == item || (item == ITEM_HOOKSHOT && owned == ITEM_LONGSHOT);
}

static float DistanceToPath(Vec3f point, Vec3f from, Vec3f to) {
    const Vec3f path = { to.x - from.x, to.y - from.y, to.z - from.z };
    const float lengthSquared = SQ(path.x) + SQ(path.y) + SQ(path.z);
    const float along = (point.x - from.x) * path.x + (point.y - from.y) * path.y + (point.z - from.z) * path.z;
    const float share = (lengthSquared > 0.0f) ? CLAMP(along / lengthSquared, 0.0f, 1.0f) : 0.0f;
    Vec3f nearest = { from.x + path.x * share, from.y + path.y * share, from.z + path.z * share };

    return Math_Vec3f_DistXYZ(&point, &nearest);
}

static Actor* FindOnPath(PlayState* play, Vec3f from, Vec3f to, float lift, float reach, ActorTest isWanted) {
    for (int32_t category = 0; category < ACTORCAT_MAX; category++) {
        for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            const Vec3f center = { actor->world.pos.x, actor->world.pos.y + lift, actor->world.pos.z };

            if (actor->update != NULL && isWanted(actor) && DistanceToPath(center, from, to) < reach) {
                return actor;
            }
        }
    }
    return NULL;
}

static bool IsBeehive(const Actor* actor) {
    return actor->id == ACTOR_OBJ_COMB;
}

static bool IsLitTorch(const Actor* actor) {
    return actor->id == ACTOR_OBJ_SYOKUDAI && ((const ObjSyokudai*)actor)->litTimer != 0;
}

static bool IsFetchable(const Actor* actor) {
    return actor->id == ACTOR_EN_SI || (actor->id == ACTOR_EN_ITEM00 && IsOwned(ITEM_BOOMERANG));
}

static uint32_t FindTargetFlags(const Actor* target) {
    for (size_t index = 0; index < ARRAY_COUNT(kTargets); index++) {
        if (target->id == kTargets[index].actorId && IsOwned(kTargets[index].item)) {
            return kTargets[index].damageFlags;
        }
    }
    return 0;
}

// Only beside its target: anywhere else the added type would change what an egg does to an enemy.
static uint32_t FindFlagsAround(PlayState* play, Vec3f egg) {
    uint32_t flags = 0;

    for (int32_t category = 0; category < ACTORCAT_MAX; category++) {
        for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            if (Math_Vec3f_DistXYZ(&actor->world.pos, &egg) < TARGET_REACH) {
                flags |= FindTargetFlags(actor);
            }
        }
    }
    return flags;
}

uint32_t TooieStoryEggs_FindDamage(PlayState* play, Vec3f from, Vec3f to) {
    if (!TooieStoryItems_AreShown()) {
        return TOOIE_BLUE_EGG_DAMAGE;
    }
    // A seed's flag only makes a beehive wobble, whatever else comes with it.
    if ((IsOwned(ITEM_BOOMERANG) || IsOwned(ITEM_HOOKSHOT)) &&
        FindOnPath(play, from, to, 0.0f, BEEHIVE_REACH, IsBeehive) != NULL) {
        return DMG_BOOMERANG;
    }

    const uint32_t targetFlags = FindFlagsAround(play, to);

    // The arrow's flag is the higher one, so a damage table would read it over the boomerang's.
    return (targetFlags == DMG_BOOMERANG) ? (DMG_SLINGSHOT | targetFlags) : (TOOIE_BLUE_EGG_DAMAGE | targetFlags);
}

// Young Link burns webs only with Deku Sticks: until the Fire Arrows, each Fire Egg eats one.
void TooieStoryEggs_PayForEgg(BtEggType egg) {
    if (egg == BT_EGG_FIRE && TooieStoryItems_AreShown() && !IsOwned(ITEM_ARROW_FIRE)) {
        Inventory_ChangeAmmo(ITEM_STICK, -1);
    }
}

bool TooieStoryEggs_IsInFlame(PlayState* play, Vec3f from, Vec3f to) {
    return TooieStoryItems_AreShown() && IsOwned(ITEM_BOW) &&
           FindOnPath(play, from, to, FLAME_HEIGHT, FLAME_REACH, IsLitTorch) != NULL;
}

bool TooieStoryEggs_Fetch(PlayState* play, Vec3f from, Vec3f to) {
    if (sFetched != NULL || !TooieStoryItems_AreShown() || !(IsOwned(ITEM_BOOMERANG) || IsOwned(ITEM_HOOKSHOT))) {
        return false;
    }
    sFetched = FindOnPath(play, from, to, 0.0f, PICKUP_REACH, IsFetchable);
    return sFetched != NULL;
}

// z_en_boom.c's own way to let go: a pickup falls at Link's feet and a token gives itself.
static void DropAtLink(const Player* player) {
    sFetched->world.pos = player->actor.world.pos;
    if (sFetched->id == ACTOR_EN_ITEM00) {
        sFetched->gravity = DROP_GRAVITY;
        sFetched->bgCheckFlags &= ~FLOOR_CONTACT_FLAGS;
    } else {
        sFetched->flags &= ~ACTOR_FLAG_HOOKSHOT_ATTACHED;
    }
    sFetched = NULL;
}

static void CarryToLink(void) {
    if (sFetched == NULL || gPlayState == NULL) {
        return;
    }

    const Player* player = GET_PLAYER(gPlayState);
    Vec3f* position = &sFetched->world.pos;
    Vec3f hand = player->actor.focus.pos;
    const float distance = Math_Vec3f_DistXYZ(position, &hand);

    if (distance < CATCH_DISTANCE) {
        DropAtLink(player);
        return;
    }
    if (sFetched->id == ACTOR_EN_SI) {
        sFetched->flags |= ACTOR_FLAG_HOOKSHOT_ATTACHED;
    }

    const float share = MIN(CARRY_SPEED / distance, 1.0f);

    position->x += (hand.x - position->x) * share;
    position->y += (hand.y - position->y) * share;
    position->z += (hand.z - position->z) * share;
    sFetched->velocity.y = 0.0f;
}

static void ForgetFetched(void* actor) {
    if (actor == sFetched) {
        sFetched = NULL;
    }
}

static void ForgetSceneFetch(int16_t sceneNum) {
    sFetched = NULL;
}

void TooieStoryEggs_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, CarryToLink);
    SOH_REGISTER_HOOK(api, OnActorKill, ForgetFetched);
    SOH_REGISTER_HOOK(api, OnActorDestroy, ForgetFetched);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetSceneFetch);
}
