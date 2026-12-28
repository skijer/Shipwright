#ifndef TOOIE_CHARACTER_H
#define TOOIE_CHARACTER_H

#include "tooie_host.h"
#include "tooie_unlocks.h"

// The menu's Character: the pair, or Banjo, Kazooie or Dragon Kazooie alone for good, as after a Split-Up.
void TooieCharacter_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Before Banjo steps: puts the chosen character on a fresh Banjo or switches to a new choice, then hands the pair
// to Humba's transformations.
void TooieCharacter_Apply(PlayState* play, Player* player, BtBanjo* banjo, bool isFreshBanjo);
// Banjo or Kazooie plays without the other half: Humba turns either away.
bool TooieCharacter_IsAlone(void);
// Index of the menu's choice the player is now, and the one asked for (a locked one reads as the pair, or
// as Banjo while Story keeps the pair).
int32_t TooieCharacter_GetChoice(void);
int32_t TooieCharacter_GetRequestedChoice(void);
// The choice that plays the form, or -1 when the form is a transformation of the pair.
int32_t TooieCharacter_FindChoice(TooieUnlockForm form);
// Asks for another character as the menu does; a locked one is refused.
void TooieCharacter_Request(int32_t choice);

#endif
