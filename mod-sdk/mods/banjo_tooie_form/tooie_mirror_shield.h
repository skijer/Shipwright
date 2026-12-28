#ifndef TOOIE_MIRROR_SHIELD_H
#define TOOIE_MIRROR_SHIELD_H

#include "tooie_host.h"

// Crouching with the Mirror Shield on, Banjo holds it up as Link does: it turns light and magic back, and the stick
// tilts it.
void TooieMirrorShield_Draw(PlayState* play);
void TooieMirrorShield_Register(const SOHModApi* api);

#endif
