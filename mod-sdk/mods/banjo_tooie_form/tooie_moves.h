#ifndef TOOIE_MOVES_H
#define TOOIE_MOVES_H

#include "tooie_item_buttons.h"

// Banjo-Tooie's crouch moves (bs/crouch.c, bs/kaz/crouch.c) and the D-pad's footwear, by the item button they sit on.
typedef enum TooieMove {
    TOOIE_MOVE_NONE,
    TOOIE_MOVE_TALON_TROT,
    TOOIE_MOVE_WONDERWING,
    TOOIE_MOVE_EGG_BACKWARD,
    TOOIE_MOVE_TAXI_PACK,
    TOOIE_MOVE_SHACK_PACK,
    TOOIE_MOVE_SNOOZE_PACK,
    TOOIE_MOVE_TURBO_TRAINERS,
    TOOIE_MOVE_WADING_BOOTS,
    TOOIE_MOVE_SPRINGY_STEP_SHOES,
    TOOIE_MOVE_CLAW_CLAMBER_BOOTS,
    // On no button of their own: story items show them.
    TOOIE_MOVE_BILL_DRILL,
    TOOIE_MOVE_GLIDE,
    TOOIE_MOVE_TALON_TORPEDO,
    TOOIE_MOVE_SHOCK_SPRING_JUMP,
    TOOIE_MOVE_COUNT,
} TooieMove;

// What a crouching Banjo does with the button as the character he plays now; NONE for a move not learned yet.
TooieMove TooieMoves_FindOnButton(TooieItemButton button);

// The kinds of egg learned so far.
int32_t TooieMoves_CountEggKinds(void);

#endif
