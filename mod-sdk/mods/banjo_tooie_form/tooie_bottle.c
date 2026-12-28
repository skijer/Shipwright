#include "tooie_bottle.h"

#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

typedef struct BottleCatch {
    int16_t actorId;
    uint8_t item;
    uint16_t textId;
} BottleCatch;

// z_player.c's sBottleCatchInfo.
static const BottleCatch kCatches[] = {
    { ACTOR_EN_ELF, ITEM_FAIRY, 0x46 },
    { ACTOR_EN_FISH, ITEM_FISH, 0x47 },
    { ACTOR_EN_ICE_HONO, ITEM_BLUE_FIRE, 0x5D },
    { ACTOR_EN_INSECT, ITEM_BUG, 0x7A },
};

static const BottleCatch* FindCatch(const Actor* actor) {
    for (size_t index = 0; index < ARRAY_COUNT(kCatches); index++) {
        if (actor != NULL && actor->id == kCatches[index].actorId) {
            return &kCatches[index];
        }
    }
    return NULL;
}

bool TooieBottle_Catch(PlayState* play, Player* player, int32_t button) {
    Actor* caught = player->interactRangeActor;
    const BottleCatch* found = FindCatch(caught);

    if (found == NULL) {
        return false;
    }
    // Shuffled fairies and fish hand over their item from this hook and refuse the bottle.
    if (!GameInteractor_Should(VB_BOTTLE_ACTOR, true, caught)) {
        return true;
    }
    // A caught actor takes itself away once Link is its parent.
    caught->parent = &player->actor;
    Inventory_UpdateBottleItem(play, found->item, button);
    Message_StartTextbox(play, found->textId, &player->actor);
    Audio_PlayFanfare(NA_BGM_ITEM_GET | 0x900);
    GameInteractor_ExecuteOnPlayerBottleUpdate(found->item);
    return true;
}
