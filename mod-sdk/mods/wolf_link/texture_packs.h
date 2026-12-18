#ifndef WOLF_LINK_TEXTURE_PACKS_H
#define WOLF_LINK_TEXTURE_PACKS_H

#include <stdint.h>

#include "soh/ModApi/ModApi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WolfTextureReplacement {
    uint16_t width;
    uint16_t height;
    uint8_t* rgba8;
} WolfTextureReplacement;

// Keys are Dusklight/Dolphin replacement names without extension; out[i] stays zeroed when keys[i] has no
// replacement. Pixels are RGBA8, top row first, downscaled to at most 1024 on the longer side.
uint32_t TexturePacks_Find(const SOHModApi* api, const char* const* keys, uint32_t keyCount,
                           WolfTextureReplacement* out);
void TexturePacks_Free(WolfTextureReplacement* replacements, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif
