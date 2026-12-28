#include "tooie_story_gates.h"

#include "tooie_body.h"
#include "tooie_story_items.h"
#include "overlays/actors/ovl_Bg_Haka_Trap/z_bg_haka_trap.h"
#include "overlays/actors/ovl_Boss_Mo/z_boss_mo.h"
#include "overlays/actors/ovl_Obj_Syokudai/z_obj_syokudai.h"

// z_boss_mo.c's MO_CORE_STUNNED, where a hookshot's hit leaves the core.
#define MORPHA_CORE_STUNNED 5
#define MORPHA_PULL_SPEED 30.0f
#define MORPHA_PULL_DISTANCE 45.0f
#define MORPHA_PULL_HEIGHT 25.0f
#define TORCH_COUNT(params) (((params) >> 6) & 0xF)
#define TORCH_SWITCH(params) ((params)&0x3F)
// Obj_Syokudai reads this count as the Shadow Temple entrance's 24 torches.
#define DINS_FIRE_TORCH_COUNT 10
#define DINS_FIRE_REACH 400.0f

static bool IsHookshotOwned(void) {
    return INV_CONTENT(ITEM_HOOKSHOT) == ITEM_HOOKSHOT || INV_CONTENT(ITEM_HOOKSHOT) == ITEM_LONGSHOT;
}

// The Water Temple's gate opens only to the hookshot, fired from its bottom: there the torpedo is Banjo's only reach.
uint32_t TooieStoryGates_GetTorpedoFlags(void) {
    return (TooieStoryItems_AreShown() && IsHookshotOwned()) ? DMG_HOOKSHOT : 0;
}

static BossMo* FindMorphasCore(PlayState* play) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_BOSS].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_BOSS_MO && actor->params < BOSSMO_TENTACLE) {
            return (BossMo*)actor;
        }
    }
    return NULL;
}

// The hookshot drags the core it hits out of the water; an egg only stuns it, so it comes to Banjo by itself.
static void PullMorphasCore(void) {
    static bool sIsAtHand;
    BossMo* core = (gPlayState != NULL && TooieStoryItems_AreShown()) ? FindMorphasCore(gPlayState) : NULL;

    if (core == NULL || core->work[MO_TENT_ACTION_STATE] != MORPHA_CORE_STUNNED) {
        sIsAtHand = false;
        return;
    }

    Vec3f hand = GET_PLAYER(gPlayState)->actor.world.pos;
    Vec3f* position = &core->actor.world.pos;

    hand.y += MORPHA_PULL_HEIGHT;

    const float distance = Math_Vec3f_DistXYZ(position, &hand);

    sIsAtHand = sIsAtHand || distance < MORPHA_PULL_DISTANCE;
    if (sIsAtHand) {
        return;
    }
    position->x += (hand.x - position->x) * MIN(MORPHA_PULL_SPEED / distance, 1.0f);
    position->y += (hand.y - position->y) * MIN(MORPHA_PULL_SPEED / distance, 1.0f);
    position->z += (hand.z - position->z) * MIN(MORPHA_PULL_SPEED / distance, 1.0f);
    core->actor.velocity.y = 0.0f;
}

// The Shadow Temple's entrance answers to Din's Fire from anywhere in it, every other torch from its reach.
static bool IsTorchToLight(PlayState* play, const Actor* actor) {
    if (TORCH_COUNT(actor->params) == DINS_FIRE_TORCH_COUNT) {
        return !Flags_GetSwitch(play, TORCH_SWITCH(actor->params));
    }
    return actor->xyzDistToPlayerSq < SQ(DINS_FIRE_REACH) && ((const ObjSyokudai*)actor)->litTimer == 0;
}

static bool IsForDinsFire(PlayState* play, const Actor* actor) {
    switch (actor->id) {
        case ACTOR_OBJ_SYOKUDAI:
            return IsTorchToLight(play, actor);
        case ACTOR_BG_HAKA_TRAP:
            return actor->params == HAKA_TRAP_SPIKED_WALL || actor->params == HAKA_TRAP_SPIKED_WALL_2;
        case ACTOR_BG_YDAN_SP:
        case ACTOR_BG_GND_SOULMEIRO:
        case ACTOR_OBJ_ICE_POLY:
        case ACTOR_EN_BOMBF:
            return actor->xyzDistToPlayerSq < SQ(DINS_FIRE_REACH);
        default:
            return false;
    }
}

static bool HasWorkForDinsFire(PlayState* play) {
    for (int32_t category = 0; category < ACTORCAT_MAX; category++) {
        for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            if (IsForDinsFire(play, actor)) {
                return true;
            }
        }
    }
    return false;
}

void TooieStoryGates_CastDinsFire(PlayState* play) {
    const Vec3f* feet = &GET_PLAYER(play)->actor.world.pos;

    if (TooieStoryItems_AreShown() && HasWorkForDinsFire(play)) {
        Actor_Spawn(&play->actorCtx, play, ACTOR_MAGIC_FIRE, feet->x, feet->y, feet->z, 0, 0, 0, 0);
    }
}

// Seeds count on Nayru's Love to come through a hit: its Wading Boots keep Banjo safe while he wears them.
bool TooieStoryGates_IsShielded(void) {
    const BtBanjo* banjo = TooieBody_GetBanjo();
    BtPickup footwear;

    return TooieStoryItems_AreShown() && INV_CONTENT(ITEM_NAYRUS_LOVE) == ITEM_NAYRUS_LOVE && banjo != NULL &&
           bt_banjo_get_footwear(banjo, &footwear) && footwear == BT_PICKUP_WADING_BOOTS;
}

static void WearMirrorShield(void) {
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) != EQUIP_VALUE_SHIELD_MIRROR &&
        CHECK_OWNED_EQUIP(EQUIP_TYPE_SHIELD, EQUIP_INV_SHIELD_MIRROR)) {
        Inventory_ChangeEquipment(EQUIP_TYPE_SHIELD, EQUIP_VALUE_SHIELD_MIRROR);
        Player_SetEquipmentData(gPlayState, GET_PLAYER(gPlayState));
    }
}

static void WearChildGear(void) {
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_NONE &&
        CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_KOKIRI)) {
        Inventory_ChangeEquipment(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_KOKIRI);
        gSaveContext.equips.buttonItems[0] = ITEM_SWORD_KOKIRI;
        gSaveContext.infTable[INFTABLE_1DX_INDEX] = 0;
    }
    if (CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) == EQUIP_VALUE_SHIELD_NONE &&
        CHECK_OWNED_EQUIP(EQUIP_TYPE_SHIELD, EQUIP_INV_SHIELD_DEKU)) {
        Inventory_ChangeEquipment(EQUIP_TYPE_SHIELD, EQUIP_VALUE_SHIELD_DEKU);
    }
}

// Mido lets by only who wears the sword and shield, and Banjo's page stands where gear would be put on.
static void WearStoryGear(void) {
    if (gPlayState == NULL || !TooieStoryItems_AreShown()) {
        return;
    }
    if (LINK_IS_ADULT) {
        WearMirrorShield();
    } else {
        WearChildGear();
    }
}

void TooieStoryGates_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, WearStoryGear);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, PullMorphasCore);
}
