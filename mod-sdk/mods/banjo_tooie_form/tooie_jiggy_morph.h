// Link <-> the pair through the Banjo&Kazooie Jiggy: Humba Wumba's swirl around the raised Jiggy, then the change in a
// flash; at once with the instant transformation option the MM masks and Wolf Link share.
#ifndef TOOIE_JIGGY_MORPH_H
#define TOOIE_JIGGY_MORPH_H

#include "tooie_host.h"

void TooieJiggyMorph_Register(const SOHModApi* api);
void TooieJiggyMorph_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Plays the sequence where Link or Banjo stands still on land, and changes at once anywhere else.
void TooieJiggyMorph_Toggle(void);
bool TooieJiggyMorph_IsPlaying(void);

#endif
