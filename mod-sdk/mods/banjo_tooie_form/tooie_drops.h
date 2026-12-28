#ifndef TOOIE_DROPS_H
#define TOOIE_DROPS_H

#include "tooie_host.h"

#define TOOIE_DROPS_CVAR "gMods.BanjoTooieForm.Drops"

// While Banjo is out, the game's drops look, sound and count as Banjo-Tooie's: notes, treble clefs, honey, egg and
// feather nests and a golden Banjo statue for the fairy. Eggs and feathers then run out like Tooie's.
void TooieDrops_Register(const SOHModApi* api);
// The Banjo-Tooie Drops, Separate Banjo Health and Separate Banjo Swim checkboxes.
void TooieDrops_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
bool TooieDrops_IsAmmoLimited(void);
// A nest the randomizer hides, for whoever plays: what it gives Banjo and Link, and its look over the current matrix.
void TooieDrops_ReceiveEggNest(const char* key);
void TooieDrops_ReceiveFeatherNest(const char* key);
void TooieDrops_DrawEggNestItem(PlayState* play);
void TooieDrops_DrawFeatherNestItem(PlayState* play);
// Whether the game's drops turn into Banjo-Tooie's right now: the option is on and Banjo is out.
bool TooieDrops_AreTooieDropsShown(void);

#endif
