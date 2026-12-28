#include "tooie_moves.h"

#include "tooie_body.h"
#include "tooie_unlocks.h"

#define TRANSFORM_PAIR 0x1
#define TRANSFORM_BANJO 0xA
#define TRANSFORM_KAZOOIE 0xB

typedef enum MoveCharacter {
    MOVE_CHARACTER_PAIR,
    MOVE_CHARACTER_BANJO,
    MOVE_CHARACTER_KAZOOIE,
    MOVE_CHARACTER_OTHER,
} MoveCharacter;

// Z+C-up stays out: C-up is first person in OoT's layout. Banjo alone wears no footwear (chfootwear's mask 0x501).
static const TooieMove kMoves[MOVE_CHARACTER_OTHER][TOOIE_ITEM_BUTTON_END] = {
    [MOVE_CHARACTER_PAIR] = {
        [TOOIE_ITEM_BUTTON_C_LEFT] = TOOIE_MOVE_TALON_TROT,
        [TOOIE_ITEM_BUTTON_C_DOWN] = TOOIE_MOVE_EGG_BACKWARD,
        [TOOIE_ITEM_BUTTON_C_RIGHT] = TOOIE_MOVE_WONDERWING,
        [TOOIE_ITEM_BUTTON_D_UP] = TOOIE_MOVE_TURBO_TRAINERS,
        [TOOIE_ITEM_BUTTON_D_DOWN] = TOOIE_MOVE_WADING_BOOTS,
        [TOOIE_ITEM_BUTTON_D_LEFT] = TOOIE_MOVE_SPRINGY_STEP_SHOES,
        [TOOIE_ITEM_BUTTON_D_RIGHT] = TOOIE_MOVE_CLAW_CLAMBER_BOOTS,
    },
    [MOVE_CHARACTER_BANJO] = {
        [TOOIE_ITEM_BUTTON_C_LEFT] = TOOIE_MOVE_TAXI_PACK,
        [TOOIE_ITEM_BUTTON_C_DOWN] = TOOIE_MOVE_SHACK_PACK,
        [TOOIE_ITEM_BUTTON_C_RIGHT] = TOOIE_MOVE_SNOOZE_PACK,
    },
    [MOVE_CHARACTER_KAZOOIE] = {
        [TOOIE_ITEM_BUTTON_C_DOWN] = TOOIE_MOVE_EGG_BACKWARD,
        [TOOIE_ITEM_BUTTON_D_UP] = TOOIE_MOVE_TURBO_TRAINERS,
        [TOOIE_ITEM_BUTTON_D_DOWN] = TOOIE_MOVE_WADING_BOOTS,
        [TOOIE_ITEM_BUTTON_D_LEFT] = TOOIE_MOVE_SPRINGY_STEP_SHOES,
        [TOOIE_ITEM_BUTTON_D_RIGHT] = TOOIE_MOVE_CLAW_CLAMBER_BOOTS,
    },
};

static const TooieUnlockMove kEggMoves[] = {
    TOOIE_UNLOCK_MOVE_BLUE_EGGS,
    TOOIE_UNLOCK_MOVE_FIRE_EGGS,
    TOOIE_UNLOCK_MOVE_GRENADE_EGGS,
    TOOIE_UNLOCK_MOVE_ICE_EGGS,
    TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS,
};

static MoveCharacter FindCharacter(void) {
    BtPlayerState state;
    BtView view;

    if (!TooieBody_ReadState(&state, &view)) {
        return MOVE_CHARACTER_OTHER;
    }
    switch (state.transformation) {
        case TRANSFORM_PAIR:
            return MOVE_CHARACTER_PAIR;
        case TRANSFORM_BANJO:
            return MOVE_CHARACTER_BANJO;
        case TRANSFORM_KAZOOIE:
            return MOVE_CHARACTER_KAZOOIE;
        default:
            return MOVE_CHARACTER_OTHER;
    }
}

int32_t TooieMoves_CountEggKinds(void) {
    int32_t count = 0;

    for (size_t index = 0; index < ARRAY_COUNT(kEggMoves); index++) {
        count += TooieUnlocks_IsMoveUnlocked(kEggMoves[index]) ? 1 : 0;
    }
    return count;
}

static bool IsLearned(TooieMove move) {
    switch (move) {
        case TOOIE_MOVE_WONDERWING:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_WONDERWING);
        case TOOIE_MOVE_EGG_BACKWARD:
            return TooieMoves_CountEggKinds() > 0;
        case TOOIE_MOVE_TAXI_PACK:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_TAXI_PACK);
        case TOOIE_MOVE_SHACK_PACK:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_SHACK_PACK);
        case TOOIE_MOVE_SNOOZE_PACK:
            return TooieUnlocks_IsMoveUnlocked(TOOIE_UNLOCK_MOVE_SNOOZE_PACK);
        case TOOIE_MOVE_TURBO_TRAINERS:
            return TooieUnlocks_IsShoeUnlocked(TOOIE_UNLOCK_SHOE_TURBO_TRAINERS);
        case TOOIE_MOVE_WADING_BOOTS:
            return TooieUnlocks_IsShoeUnlocked(TOOIE_UNLOCK_SHOE_WADING_BOOTS);
        case TOOIE_MOVE_SPRINGY_STEP_SHOES:
            return TooieUnlocks_IsShoeUnlocked(TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES);
        case TOOIE_MOVE_CLAW_CLAMBER_BOOTS:
            return TooieUnlocks_IsShoeUnlocked(TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS);
        default:
            return true;
    }
}

TooieMove TooieMoves_FindOnButton(TooieItemButton button) {
    const MoveCharacter character = FindCharacter();

    if (character == MOVE_CHARACTER_OTHER || button < TOOIE_ITEM_BUTTON_C_LEFT || button >= TOOIE_ITEM_BUTTON_END) {
        return TOOIE_MOVE_NONE;
    }

    const TooieMove move = kMoves[character][button];

    return IsLearned(move) ? move : TOOIE_MOVE_NONE;
}
