#ifndef TOOIE_ITEM_BUTTONS_H
#define TOOIE_ITEM_BUTTONS_H

#include "tooie_host.h"

// Player_GetItemOnButton's indexes of the buttons that hold items Banjo can use.
typedef enum TooieItemButton {
    TOOIE_ITEM_BUTTON_C_LEFT = 1,
    TOOIE_ITEM_BUTTON_C_DOWN,
    TOOIE_ITEM_BUTTON_C_RIGHT,
    TOOIE_ITEM_BUTTON_D_UP,
    TOOIE_ITEM_BUTTON_D_DOWN,
    TOOIE_ITEM_BUTTON_D_LEFT,
    TOOIE_ITEM_BUTTON_D_RIGHT,
    TOOIE_ITEM_BUTTON_END,
} TooieItemButton;

// An item sits on the button that does not work while Banjo stands in for Link.
bool TooieItemButtons_IsRefused(TooieItemButton button);
// From OnPlayerFilterInput, before Banjo takes his buttons out of Link's input: the item button pressed this frame
// that Link should use, or 0. A refused item buzzes.
uint16_t TooieItemButtons_TakeItemPress(const Input* input);
// From the takeover's update, which never runs Link's own item buttons: uses the press TakeItemPress kept.
void TooieItemButtons_Use(PlayState* play, Player* player);
void TooieItemButtons_Register(const SOHModApi* api);

#endif
