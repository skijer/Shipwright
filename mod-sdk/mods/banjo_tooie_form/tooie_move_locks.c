#include "tooie_move_locks.h"

#include "tooie_unlocks.h"

// Banjo-Tooie's ABILITY_06_BK_USE_EGGS (decomp/include/abilities.h).
#define ABILITY_USE_EGGS 0x06

typedef struct EggLesson {
    BtEggType egg;
    TooieUnlockMove move;
} EggLesson;

static const EggLesson kEggLessons[] = {
    { BT_EGG_BLUE, TOOIE_UNLOCK_MOVE_BLUE_EGGS },
    { BT_EGG_FIRE, TOOIE_UNLOCK_MOVE_FIRE_EGGS },
    { BT_EGG_GRENADE, TOOIE_UNLOCK_MOVE_GRENADE_EGGS },
    { BT_EGG_ICE, TOOIE_UNLOCK_MOVE_ICE_EGGS },
    { BT_EGG_CLOCKWORK_KAZOOIE, TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS },
};

// Proximity and golden eggs are no lesson: only cheats load them.
static bool IsEggLearned(BtEggType egg) {
    for (size_t index = 0; index < ARRAY_COUNT(kEggLessons); index++) {
        if (kEggLessons[index].egg == egg) {
            return TooieUnlocks_IsMoveUnlocked(kEggLessons[index].move);
        }
    }
    return TooieUnlocks_GetMovesetMode() != TOOIE_MOVESET_STORY;
}

static const EggLesson* FindLearnedEgg(void) {
    for (size_t index = 0; index < ARRAY_COUNT(kEggLessons); index++) {
        if (TooieUnlocks_IsMoveUnlocked(kEggLessons[index].move)) {
            return &kEggLessons[index];
        }
    }
    return NULL;
}

void TooieMoveLocks_Apply(BtBanjo* banjo) {
    const EggLesson* learned = FindLearnedEgg();

    bt_set_ability(ABILITY_USE_EGGS, learned != NULL);
    if (learned != NULL && !IsEggLearned(bt_banjo_get_selected_egg(banjo))) {
        bt_banjo_select_egg(banjo, learned->egg);
    }
}
