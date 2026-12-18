#ifndef WOLF_EXTRACT_H
#define WOLF_EXTRACT_H

#include "soh/ModApi/ModApi.h"

#ifdef __cplusplus
extern "C" {
#endif

// When no mounted archive has the wolf blob, offers to build it from the player's Twilight Princess disc.
void WolfExtract_OfferIfMissing(const SOHModApi* api, const char* blobPath);

#ifdef __cplusplus
}
#endif

#endif
