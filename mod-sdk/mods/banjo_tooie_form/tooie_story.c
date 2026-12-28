#include "tooie_story.h"

static bool HasItem(ItemID item) {
    return INV_CONTENT(item) == item;
}

static bool HasLongshot(void) {
    return INV_CONTENT(ITEM_HOOKSHOT) == ITEM_LONGSHOT;
}

static bool HasHookshot(void) {
    return HasItem(ITEM_HOOKSHOT) || HasLongshot();
}

// The Claim Check leaves the save's trade slot when another trade item is picked, but its Biggoron's Sword stays.
static bool HasClaimCheck(void) {
    return gSaveContext.inventory.items[SLOT_TRADE_ADULT] == ITEM_CLAIM_CHECK || gSaveContext.bgsFlag;
}

static bool HasHoverBoots(void) {
    return CHECK_OWNED_EQUIP(EQUIP_TYPE_BOOTS, EQUIP_INV_BOOTS_HOVER);
}

// Seeds take each of these as a way to hit what is out of reach, so each brings the eggs that can.
static bool HasRangedItem(void) {
    return HasItem(ITEM_SLINGSHOT) || HasItem(ITEM_BOW) || HasItem(ITEM_BOOMERANG) || HasHookshot();
}

static bool HasSticks(void) {
    return HasItem(ITEM_STICK) && AMMO(ITEM_STICK) > 0;
}

static bool HasGlideItem(void) {
    return HasLongshot() || HasHoverBoots();
}

// What only the pair can do. A seed may hide the Kokiri Sword behind any of these, so each brings Kazooie as well.
static bool HasPairItem(void) {
    static const ItemID kPairItems[] = { ITEM_SLINGSHOT, ITEM_BOOMERANG, ITEM_BOMB,        ITEM_BOMBCHU,
                                         ITEM_HAMMER,    ITEM_DINS_FIRE, ITEM_NAYRUS_LOVE, ITEM_FARORES_WIND,
                                         ITEM_BEAN,      ITEM_STICK,     ITEM_BOW };

    for (size_t index = 0; index < ARRAY_COUNT(kPairItems); index++) {
        if (HasItem(kPairItems[index])) {
            return true;
        }
    }
    return HasHookshot() || CHECK_OWNED_EQUIP(EQUIP_TYPE_BOOTS, EQUIP_INV_BOOTS_IRON);
}

bool TooieStory_IsFormUnlocked(TooieUnlockForm form) {
    switch (form) {
        case TOOIE_UNLOCK_FORM_PAIR:
            return CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_KOKIRI) || HasPairItem();
        case TOOIE_UNLOCK_FORM_KAZOOIE:
            return HasItem(ITEM_BOW) || HasGlideItem();
        case TOOIE_UNLOCK_FORM_MUMBO:
            return HasClaimCheck();
        default:
            return true;
    }
}

bool TooieStory_IsShoeUnlocked(TooieUnlockShoe shoe) {
    switch (shoe) {
        case TOOIE_UNLOCK_SHOE_TURBO_TRAINERS:
            return HasItem(ITEM_DINS_FIRE);
        case TOOIE_UNLOCK_SHOE_WADING_BOOTS:
            return HasItem(ITEM_NAYRUS_LOVE);
        case TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES:
            return HasItem(ITEM_FARORES_WIND);
        case TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS:
            return HasHookshot();
        default:
            return true;
    }
}

bool TooieStory_IsMoveUnlocked(TooieUnlockMove move) {
    switch (move) {
        case TOOIE_UNLOCK_MOVE_BLUE_EGGS:
            return HasRangedItem();
        case TOOIE_UNLOCK_MOVE_EGG_AIM:
        case TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER:
            return HasRangedItem() || HasItem(ITEM_BOMB) || HasItem(ITEM_BOMBCHU);
        case TOOIE_UNLOCK_MOVE_FIRE_EGGS:
            return HasItem(ITEM_ARROW_FIRE) || HasSticks();
        case TOOIE_UNLOCK_MOVE_ICE_EGGS:
            return HasItem(ITEM_ARROW_ICE);
        case TOOIE_UNLOCK_MOVE_GRENADE_EGGS:
            return HasItem(ITEM_BOMB);
        case TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS:
            return HasItem(ITEM_BOMBCHU);
        case TOOIE_UNLOCK_MOVE_BILL_DRILL:
            return HasItem(ITEM_HAMMER);
        case TOOIE_UNLOCK_MOVE_TALON_TORPEDO:
            return CHECK_OWNED_EQUIP(EQUIP_TYPE_BOOTS, EQUIP_INV_BOOTS_IRON);
        case TOOIE_UNLOCK_MOVE_GLIDE:
            return HasGlideItem();
        case TOOIE_UNLOCK_MOVE_WONDERWING:
            return HasItem(ITEM_BOOMERANG);
        case TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP:
            return HasItem(ITEM_BEAN);
        default:
            return true;
    }
}
