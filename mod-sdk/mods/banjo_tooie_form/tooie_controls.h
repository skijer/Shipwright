#ifndef TOOIE_CONTROLS_H
#define TOOIE_CONTROLS_H

#include "tooie_host.h"
#include "tooie_item_buttons.h"

// C-left, C-down, C-right and the D-pad hold OoT's items; Banjo takes them while he crouches (Z held) for
// Banjo-Tooie's Z combos and shoes, or looks around in its first person.
bool TooieControls_AreItemButtonsBanjos(const Input* controller);
// Crouching passes Banjo-Tooie only the buttons the character has a move on (TooieMoves); first person passes them all.
bool TooieControls_IsItemButtonBanjos(const Input* controller, TooieItemButton button);
// Z held, or a move begun from the crouch (Talon Trot, Wonderwing, the packs) still going.
bool TooieControls_IsCrouching(const Input* controller);
// No item answers the button now: crouching, first person and the story's moves keep it, with or without a move.
bool TooieControls_IsItemButtonTaken(const Input* controller, TooieItemButton button);
// The game's BTN_* bits nobody but Banjo may see this frame.
uint16_t TooieControls_FindTakenButtons(const Input* controller);
// The BT_BUTTON_* Banjo holds this frame.
uint16_t TooieControls_ReadTooieButtons(const Input* controller);

#endif
