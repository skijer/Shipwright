#ifndef TOOIE_GIMMICKS_H
#define TOOIE_GIMMICKS_H

#include "tooie_host.h"

// What Banjo-Tooie's maps give some forms and Hyrule has to give instead: snow and warmth for the snowball, whose
// honeycombs are its size, and snow for Banjo-Kazooie's walrus sled.
void TooieGimmicks_Register(const SOHModApi* api);
void TooieGimmicks_PrepareStep(PlayState* play, BtBanjo* banjo);
void TooieGimmicks_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state);
bool TooieGimmicks_IsSnowyScene(PlayState* play);
// Hot enough to melt the snowball: Death Mountain's crater and the Fire Temple.
bool TooieGimmicks_IsWarmScene(PlayState* play);
bool TooieGimmicks_IsHealthSize(const BtPlayerState* state);

#endif
