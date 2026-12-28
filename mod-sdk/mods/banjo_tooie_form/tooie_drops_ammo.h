#ifndef TOOIE_DROPS_AMMO_H
#define TOOIE_DROPS_AMMO_H

#include "tooie_host.h"

// Banjo's eggs and feathers while the Tooie drops are on: counted up to Banjo-Tooie's capacities, kept per save file.
void TooieDropsAmmo_Register(const SOHModApi* api);
// Once per frame: hands libbt the saved counts when counting starts and keeps the saved copy current.
void TooieDropsAmmo_Follow(bool isLimited);
// The egg a basket dropped as item00 (seeds, arrows, bombs, bombchus) holds: the learned type Banjo is shortest of.
BtItem TooieDropsAmmo_PickEggs(int16_t item00);
// A nest's worth of item (Banjo-Tooie's own nest amounts), capped at its capacity; its HUD counter comes out.
void TooieDropsAmmo_GiveNest(BtItem item);
int32_t TooieDropsAmmo_GetCapacity(BtItem item);
int32_t TooieDropsAmmo_GetNestJingle(BtItem item);
int32_t TooieDropsAmmo_GetSprite(BtItem item);

#endif
