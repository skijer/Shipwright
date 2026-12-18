// Rayman's Emblem: the mask-like item that turns Link into Rayman and back, with the forms' flash. It is the only way in
// or out of the Rayman form; a randomizer seed hides it, other files get it at once.
#ifndef RAYMAN_EMBLEM_H
#define RAYMAN_EMBLEM_H

#include "rayman_host.h"

#define RAYMAN_EMBLEM_ITEM_KEY "rayman_form.item.emblem"

void RaymanEmblem_Register(const SOHModApi* api);
// The randomizer column's emblem options.
void RaymanEmblem_RegisterMenu(const SOHModApi* api);
bool RaymanEmblem_IsOwned(void);
// Gives or takes the emblem in the loaded save; taking it turns Rayman back into Link and clears its C button.
void RaymanEmblem_SetOwned(bool isOwned);
// The RAYMAN_ICON_SIZE square RGBA32 icon painted from the ROM, or NULL until the ROM is in.
const uint8_t* RaymanEmblem_GetIcon(void);
// The form's onEnter: Rayman materialises when the emblem called him.
void RaymanEmblem_EnterForm(PlayState* play, Player* player);
bool RaymanEmblem_IsEmblemKey(const char* key);
// The C buttons are Rayman's while he is out; a press on the emblem's C button turns him back into Link. Clears that
// press from `input` and returns true when it was the emblem's.
bool RaymanEmblem_TakeButtonPress(PlayState* play, Player* player, Input* input);

#endif
