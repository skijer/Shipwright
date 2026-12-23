#ifndef MARIO_NATIVE_ITEMS_H
#define MARIO_NATIVE_ITEMS_H

#include <stdbool.h>

#include "mario_host.h"

// The C buttons' items work exactly as in Link's hands: while one is in use the game moves Link again and Mario
// stands in his place, posed as he is, with the item held out.
void MarioNativeItems_Register(const SOHModApi* api);
bool MarioNativeItems_IsBusy(void);
// Link's own draw while busy: it places what he holds. True when it is all there is to see, in first person.
bool MarioNativeItems_DrawHeld(PlayState* play, Player* player);
void MarioNativeItems_Reset(void);

#endif
