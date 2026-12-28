#include "generated/entrypoints.h"

#include "texture.h"
#include "assets.h"

#define FORMAT_RGBA 0
#define FORMAT_CI 2
#define FORMAT_IA 3
#define FORMAT_I 4
#define SIZE_4BIT 0
#define SIZE_8BIT 1
#define SIZE_16BIT 2
#define SIZE_32BIT 3

static uint8_t ExpandFiveBits(uint32_t value)
{
    return (uint8_t)((value << 3) | (value >> 2));
}

static void WriteRgba16(uint8_t* out, uint16_t texel)
{
    out[0] = ExpandFiveBits((texel >> 11) & 0x1F);
    out[1] = ExpandFiveBits((texel >> 6) & 0x1F);
    out[2] = ExpandFiveBits((texel >> 1) & 0x1F);
    out[3] = (texel & 1) != 0 ? 0xFF : 0;
}

static void WriteIntensityAlpha(uint8_t* out, uint8_t intensity, uint8_t alpha)
{
    out[0] = intensity;
    out[1] = intensity;
    out[2] = intensity;
    out[3] = alpha;
}

static uint32_t ReadNibble(const uint8_t* data, uint32_t index)
{
    uint8_t pair = data[index / 2];
    return (index & 1) == 0 ? (uint32_t)(pair >> 4) : (uint32_t)(pair & 0xF);
}

static uint32_t GetBitsPerTexel(uint32_t size)
{
    return 4u << size;
}

size_t GetTextureByteSize(const TextureFormat* format)
{
    return ((size_t)format->width * format->height * GetBitsPerTexel(format->size) + 7) / 8;
}

static bool DecodeTexel(const TextureFormat* format, const uint8_t* image, const uint8_t* palette, uint32_t index, uint8_t* out)
{
    switch (format->format * 4 + format->size) {
        case FORMAT_RGBA * 4 + SIZE_16BIT:
            WriteRgba16(out, ReadBigEndian16(image + index * 2));
            return true;
        case FORMAT_RGBA * 4 + SIZE_32BIT:
            for (int channel = 0; channel < 4; channel++) {
                out[channel] = image[index * 4 + channel];
            }
            return true;
        case FORMAT_CI * 4 + SIZE_4BIT:
            WriteRgba16(out, ReadBigEndian16(palette + ReadNibble(image, index) * 2));
            return true;
        case FORMAT_CI * 4 + SIZE_8BIT:
            WriteRgba16(out, ReadBigEndian16(palette + image[index] * 2));
            return true;
        case FORMAT_IA * 4 + SIZE_4BIT: {
            uint32_t nibble = ReadNibble(image, index);
            WriteIntensityAlpha(out, (uint8_t)((nibble >> 1) * 255 / 7), (nibble & 1) != 0 ? 0xFF : 0);
            return true;
        }
        case FORMAT_IA * 4 + SIZE_8BIT:
            WriteIntensityAlpha(out, (uint8_t)((image[index] >> 4) * 17), (uint8_t)((image[index] & 0xF) * 17));
            return true;
        case FORMAT_IA * 4 + SIZE_16BIT:
            WriteIntensityAlpha(out, image[index * 2], image[index * 2 + 1]);
            return true;
        case FORMAT_I * 4 + SIZE_4BIT: {
            uint8_t intensity = (uint8_t)(ReadNibble(image, index) * 17);
            WriteIntensityAlpha(out, intensity, intensity);
            return true;
        }
        case FORMAT_I * 4 + SIZE_8BIT:
            WriteIntensityAlpha(out, image[index], image[index]);
            return true;
        default:
            return false;
    }
}

bool IsColorIndexed(const TextureFormat* format)
{
    return format->format == FORMAT_CI;
}

bool DecodeTexture(const TextureFormat* format, const uint8_t* image, const uint8_t* palette, uint8_t* outRgba)
{
    if (IsColorIndexed(format) && palette == NULL) {
        return false;
    }
    uint32_t texelCount = format->width * format->height;
    for (uint32_t index = 0; index < texelCount; index++) {
        if (!DecodeTexel(format, image, palette, index, outRgba + index * 4)) {
            LogMessage(BT_LOG_WARNING, "texture format %u size %u is not supported", format->format, format->size);
            return false;
        }
    }
    return true;
}
