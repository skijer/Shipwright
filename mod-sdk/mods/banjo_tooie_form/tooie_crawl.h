#ifndef TOOIE_CRAWL_H
#define TOOIE_CRAWL_H

#include "tooie_host.h"

// Banjo goes through OoT's crawlspaces as the Shack Pack: pushing into one packs him up, and he unpacks once out.
// A transformation small enough for the hole goes through as it is.
void TooieCrawl_Register(const SOHModApi* api);
// Before Banjo steps: holds the buttons that pack him up while he squeezes through a crawlspace.
void TooieCrawl_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input);
// Banjo or a small transformation is in a crawlspace: the view trails it down the tunnel.
bool TooieCrawl_IsSqueezing(void);
// Banjo must be alone to pack up: the pair or Kazooie hands over to him from the hole until he unpacks.
bool TooieCrawl_IsPackingBanjo(void);
// A crawlspace-flagged poly closing a hole the worn transformation fits through: libbt's collision leaves it out.
bool TooieCrawl_IsHoleOpen(PlayState* play, CollisionPoly* poly, s32 bgId);

#endif
