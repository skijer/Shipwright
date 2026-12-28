// The Banjo&Kazooie item: worn like a mask from the item page, it turns Link into the pair and back.
#ifndef TOOIE_ITEM_H
#define TOOIE_ITEM_H

#include "tooie_host.h"

#define TOOIE_ITEM_KEY "banjo_tooie_form.banjo_kazooie"

void TooieItem_Register(const SOHModApi* api);
// The item's seed option, below the unlock checklist in the Banjo-Tooie page's randomizer column.
void TooieItem_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column);
// Banjo-Tooie Mode hands the item over: the form cannot be entered without it.
void TooieItem_Grant(void);
// While Banjo owns every button, pressing the one the item sits on turns him back into Link; the press is consumed.
void TooieItem_TakeOffWithButton(Input* input);

#endif
