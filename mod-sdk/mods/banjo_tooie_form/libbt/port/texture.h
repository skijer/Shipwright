#ifndef LIBBT_TEXTURE_H
#define LIBBT_TEXTURE_H

/* N64 texel formats (G_IM_FMT_* / G_IM_SIZ_*) decoded to RGBA8. */
#include "port.h"

typedef struct TextureFormat {
    uint32_t format;
    uint32_t size;
    uint32_t width;
    uint32_t height;
} TextureFormat;

size_t GetTextureByteSize(const TextureFormat* format);
bool IsColorIndexed(const TextureFormat* format);
/* palette: big-endian RGBA16 entries, required for colour-indexed formats. */
bool DecodeTexture(const TextureFormat* format, const uint8_t* image, const uint8_t* palette, uint8_t* outRgba);

#endif
