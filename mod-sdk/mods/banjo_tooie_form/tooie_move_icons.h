// While Banjo crouches, the item buttons he takes over show his move instead of the item: ROM sprites where
// Banjo-Tooie has one (feathers, eggs), else the move's models rendered live as the pause portraits are.
#ifndef TOOIE_MOVE_ICONS_H
#define TOOIE_MOVE_ICONS_H

#include "tooie_item_buttons.h"
#include "tooie_moves.h"

void TooieMoveIcons_Register(const SOHModApi* api);
// The button shows (and does) Banjo's move this frame rather than its item.
bool TooieMoveIcons_IsMoveShown(TooieItemButton button);
// Crouching, the button has neither a move nor a story item: it shows empty and does nothing.
bool TooieMoveIcons_IsButtonEmptied(TooieItemButton button);
// The rendered 32x32 RGBA icon of a pack move or a pair of shoes, or NULL until Banjo has played a moment.
const uint8_t* TooieMoveIcons_FindRendered(TooieMove move);

// The egg Z with C-down lays now; NULL without the ROM.
const void* TooieMoveIcons_FindSelectedEgg(void);

#endif
