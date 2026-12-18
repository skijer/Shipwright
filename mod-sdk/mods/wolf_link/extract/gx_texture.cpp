#include "gx_texture.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdio>

namespace GxTexture {

namespace {

struct Rgba {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};

struct BlockLayout {
    uint32_t width;
    uint32_t height;
    uint32_t bytes;
};

constexpr uint64_t kPrime1 = 0x9E3779B185EBCA87ull;
constexpr uint64_t kPrime2 = 0xC2B2AE3D27D4EB4Full;
constexpr uint64_t kPrime3 = 0x165667B19E3779F9ull;
constexpr uint64_t kPrime4 = 0x85EBCA77C2B2AE63ull;
constexpr uint64_t kPrime5 = 0x27D4EB2F165667C5ull;

bool IsKnownFormat(Format format) {
    switch (format) {
        case Format::I4:
        case Format::I8:
        case Format::IA4:
        case Format::IA8:
        case Format::RGB565:
        case Format::RGB5A3:
        case Format::RGBA8:
        case Format::C4:
        case Format::C8:
        case Format::C14X2:
        case Format::CMPR:
            return true;
        default:
            return false;
    }
}

BlockLayout GetBlockLayout(Format format) {
    switch (format) {
        case Format::I4:
        case Format::C4:
        case Format::CMPR:
            return { 8, 8, 32 };
        case Format::I8:
        case Format::IA4:
        case Format::C8:
            return { 8, 4, 32 };
        case Format::RGBA8:
            return { 4, 4, 64 };
        case Format::IA8:
        case Format::RGB565:
        case Format::RGB5A3:
        case Format::C14X2:
        default:
            return { 4, 4, 32 };
    }
}

uint16_t ReadBigEndian16(const uint8_t* bytes) {
    return static_cast<uint16_t>((bytes[0] << 8) | bytes[1]);
}

uint8_t Expand3(uint32_t value) {
    return static_cast<uint8_t>((value << 5) | (value << 2) | (value >> 1));
}

uint8_t Expand4(uint32_t value) {
    return static_cast<uint8_t>((value << 4) | value);
}

uint8_t Expand5(uint32_t value) {
    return static_cast<uint8_t>((value << 3) | (value >> 2));
}

uint8_t Expand6(uint32_t value) {
    return static_cast<uint8_t>((value << 2) | (value >> 4));
}

Rgba MakeGray(uint8_t intensity, uint8_t alpha) {
    return { intensity, intensity, intensity, alpha };
}

Rgba DecodeRgb565(uint16_t texel) {
    return { Expand5((texel >> 11) & 0x1F), Expand6((texel >> 5) & 0x3F), Expand5(texel & 0x1F), 0xFF };
}

Rgba DecodeRgb5A3(uint16_t texel) {
    if ((texel & 0x8000) != 0) {
        return { Expand5((texel >> 10) & 0x1F), Expand5((texel >> 5) & 0x1F), Expand5(texel & 0x1F), 0xFF };
    }
    return { Expand4((texel >> 8) & 0xF), Expand4((texel >> 4) & 0xF), Expand4(texel & 0xF),
             Expand3((texel >> 12) & 0x7) };
}

// IA8 keeps alpha in the first byte and intensity in the second, in textures and palettes alike.
Rgba DecodeIa8(const uint8_t* bytes) {
    return MakeGray(bytes[1], bytes[0]);
}

Rgba LookUpPalette(const Palette& palette, uint32_t index) {
    if ((index + 1) * 2 > palette.entries.size()) {
        return { 0, 0, 0, 0 };
    }
    const uint8_t* entry = palette.entries.data() + index * 2;
    switch (palette.format) {
        case PaletteFormat::IA8:
            return DecodeIa8(entry);
        case PaletteFormat::RGB565:
            return DecodeRgb565(ReadBigEndian16(entry));
        case PaletteFormat::RGB5A3:
            return DecodeRgb5A3(ReadBigEndian16(entry));
        default:
            return { 0, 0, 0, 0 };
    }
}

uint8_t BlendThirds(uint8_t major, uint8_t minor) {
    return static_cast<uint8_t>((major * 5 + minor * 3) >> 3);
}

Rgba DecodeCmprTexel(const uint8_t* block, uint32_t x, uint32_t y) {
    const uint8_t* subBlock = block + ((y / 4) * 2 + (x / 4)) * 8;
    uint16_t raw0 = ReadBigEndian16(subBlock);
    uint16_t raw1 = ReadBigEndian16(subBlock + 2);
    Rgba color0 = DecodeRgb565(raw0);
    Rgba color1 = DecodeRgb565(raw1);
    uint32_t selector = (subBlock[4 + y % 4] >> (6 - 2 * (x % 4))) & 3;

    switch (selector) {
        case 0:
            return color0;
        case 1:
            return color1;
        default:
            break;
    }
    if (raw0 > raw1) {
        if (selector == 2) {
            return { BlendThirds(color0.r, color1.r), BlendThirds(color0.g, color1.g), BlendThirds(color0.b, color1.b),
                     0xFF };
        }
        return { BlendThirds(color1.r, color0.r), BlendThirds(color1.g, color0.g), BlendThirds(color1.b, color0.b),
                 0xFF };
    }
    Rgba half = { static_cast<uint8_t>((color0.r + color1.r) >> 1), static_cast<uint8_t>((color0.g + color1.g) >> 1),
                  static_cast<uint8_t>((color0.b + color1.b) >> 1), 0xFF };
    if (selector == 3) {
        half.a = 0;
    }
    return half;
}

Rgba DecodeTexel(const Image& image, const uint8_t* block, uint32_t x, uint32_t y) {
    switch (image.format) {
        case Format::I4: {
            uint8_t pair = block[(y * 8 + x) / 2];
            uint8_t intensity = Expand4((x & 1) != 0 ? pair & 0xF : pair >> 4);
            return MakeGray(intensity, intensity);
        }
        case Format::I8:
            return MakeGray(block[y * 8 + x], block[y * 8 + x]);
        case Format::IA4: {
            uint8_t texel = block[y * 8 + x];
            return MakeGray(Expand4(texel & 0xF), Expand4(texel >> 4));
        }
        case Format::IA8:
            return DecodeIa8(block + (y * 4 + x) * 2);
        case Format::RGB565:
            return DecodeRgb565(ReadBigEndian16(block + (y * 4 + x) * 2));
        case Format::RGB5A3:
            return DecodeRgb5A3(ReadBigEndian16(block + (y * 4 + x) * 2));
        case Format::RGBA8: {
            const uint8_t* alphaRed = block + (y * 4 + x) * 2;
            const uint8_t* greenBlue = alphaRed + 32;
            return { alphaRed[1], greenBlue[0], greenBlue[1], alphaRed[0] };
        }
        case Format::C4: {
            uint8_t pair = block[(y * 8 + x) / 2];
            return LookUpPalette(image.palette, (x & 1) != 0 ? pair & 0xF : pair >> 4);
        }
        case Format::C8:
            return LookUpPalette(image.palette, block[y * 8 + x]);
        case Format::C14X2:
            return LookUpPalette(image.palette, ReadBigEndian16(block + (y * 4 + x) * 2) & 0x3FFF);
        case Format::CMPR:
            return DecodeCmprTexel(block, x, y);
        default:
            return { 0, 0, 0, 0 };
    }
}

// The palette is hashed only over the range of indices the texture uses, as Dusklight does.
uint64_t HashReferencedPalette(const Image& image) {
    uint32_t size = GetBaseLevelSize(image.format, image.width, image.height);
    if (image.data.size() < size || image.palette.entries.empty()) {
        return 0;
    }
    uint32_t minIndex = 0xFFFF;
    uint32_t maxIndex = 0;
    auto widen = [&](uint32_t index) {
        minIndex = std::min(minIndex, index);
        maxIndex = std::max(maxIndex, index);
    };
    for (uint32_t i = 0; i < size; i++) {
        uint8_t byte = image.data[i];
        if (image.format == Format::C4) {
            widen(byte & 0xFu);
            widen(byte >> 4u);
        } else if (image.format == Format::C8) {
            widen(byte);
        } else if (i % 2 == 0 && i + 1 < size) {
            widen(ReadBigEndian16(image.data.data() + i) & 0x3FFFu);
        }
    }
    size_t offset = size_t{ minIndex } * 2;
    size_t length = (size_t{ maxIndex } + 1 - minIndex) * 2;
    if (minIndex > maxIndex || offset + length > image.palette.entries.size()) {
        return 0;
    }
    return HashXxh64(image.palette.entries.subspan(offset, length));
}

uint64_t RotateLeft(uint64_t value, int bits) {
    return (value << bits) | (value >> (64 - bits));
}

uint64_t ReadLittleEndian64(const uint8_t* bytes) {
    uint64_t value = 0;
    for (int i = 7; i >= 0; i--) {
        value = (value << 8) | bytes[i];
    }
    return value;
}

uint64_t ReadLittleEndian32(const uint8_t* bytes) {
    return (uint64_t{ bytes[3] } << 24) | (uint64_t{ bytes[2] } << 16) | (uint64_t{ bytes[1] } << 8) | bytes[0];
}

uint64_t MixLane(uint64_t accumulator, uint64_t input) {
    accumulator += input * kPrime2;
    accumulator = RotateLeft(accumulator, 31);
    return accumulator * kPrime1;
}

uint64_t MergeLane(uint64_t hash, uint64_t lane) {
    hash ^= MixLane(0, lane);
    return hash * kPrime1 + kPrime4;
}

} // namespace

bool IsPaletteFormat(Format format) {
    return format == Format::C4 || format == Format::C8 || format == Format::C14X2;
}

uint32_t GetBaseLevelSize(Format format, uint16_t width, uint16_t height) {
    BlockLayout layout = GetBlockLayout(format);
    uint32_t blocksWide = (width + layout.width - 1) / layout.width;
    uint32_t blocksHigh = (height + layout.height - 1) / layout.height;
    return blocksWide * blocksHigh * layout.bytes;
}

bool Decode(const Image& image, std::vector<uint8_t>& rgba8, std::string& error) {
    if (!IsKnownFormat(image.format)) {
        error = "unknown GX texture format " + std::to_string(static_cast<int>(image.format));
        return false;
    }
    if (image.data.size() < GetBaseLevelSize(image.format, image.width, image.height)) {
        error = "GX texture data is shorter than its base level";
        return false;
    }
    BlockLayout layout = GetBlockLayout(image.format);
    uint32_t blocksWide = (image.width + layout.width - 1) / layout.width;
    uint32_t blocksHigh = (image.height + layout.height - 1) / layout.height;
    rgba8.assign(size_t{ image.width } * image.height * 4, 0);

    for (uint32_t blockY = 0; blockY < blocksHigh; blockY++) {
        for (uint32_t blockX = 0; blockX < blocksWide; blockX++) {
            const uint8_t* block = image.data.data() + (blockY * blocksWide + blockX) * layout.bytes;
            for (uint32_t y = 0; y < layout.height; y++) {
                for (uint32_t x = 0; x < layout.width; x++) {
                    uint32_t pixelX = blockX * layout.width + x;
                    uint32_t pixelY = blockY * layout.height + y;
                    if (pixelX >= image.width || pixelY >= image.height) {
                        continue;
                    }
                    Rgba texel = DecodeTexel(image, block, x, y);
                    uint8_t* out = rgba8.data() + (size_t{ pixelY } * image.width + pixelX) * 4;
                    out[0] = texel.r;
                    out[1] = texel.g;
                    out[2] = texel.b;
                    out[3] = texel.a;
                }
            }
        }
    }
    return true;
}

std::string MakeReplacementKey(const Image& image) {
    uint32_t size = GetBaseLevelSize(image.format, image.width, image.height);
    uint64_t textureHash = image.data.size() >= size ? HashXxh64(image.data.first(size)) : 0;
    int format = static_cast<int>(image.format);
    std::array<char, 96> key{};

    if (IsPaletteFormat(image.format)) {
        std::snprintf(key.data(), key.size(), "tex1_%ux%u_%016" PRIx64 "_%016" PRIx64 "_%d", image.width, image.height,
                      textureHash, HashReferencedPalette(image), format);
    } else {
        std::snprintf(key.data(), key.size(), "tex1_%ux%u_%016" PRIx64 "_%d", image.width, image.height, textureHash,
                      format);
    }
    return key.data();
}

uint64_t HashXxh64(std::span<const uint8_t> bytes) {
    const uint8_t* cursor = bytes.data();
    const uint8_t* end = cursor + bytes.size();
    uint64_t hash = kPrime5;

    if (bytes.size() >= 32) {
        std::array<uint64_t, 4> lanes = { kPrime1 + kPrime2, kPrime2, 0, 0 - kPrime1 };
        while (end - cursor >= 32) {
            for (uint64_t& lane : lanes) {
                lane = MixLane(lane, ReadLittleEndian64(cursor));
                cursor += 8;
            }
        }
        hash = RotateLeft(lanes[0], 1) + RotateLeft(lanes[1], 7) + RotateLeft(lanes[2], 12) + RotateLeft(lanes[3], 18);
        for (uint64_t lane : lanes) {
            hash = MergeLane(hash, lane);
        }
    }
    hash += bytes.size();
    while (end - cursor >= 8) {
        hash ^= MixLane(0, ReadLittleEndian64(cursor));
        hash = RotateLeft(hash, 27) * kPrime1 + kPrime4;
        cursor += 8;
    }
    if (end - cursor >= 4) {
        hash ^= ReadLittleEndian32(cursor) * kPrime1;
        hash = RotateLeft(hash, 23) * kPrime2 + kPrime3;
        cursor += 4;
    }
    while (cursor < end) {
        hash ^= *cursor * kPrime5;
        hash = RotateLeft(hash, 11) * kPrime1;
        cursor++;
    }
    hash ^= hash >> 33;
    hash *= kPrime2;
    hash ^= hash >> 29;
    hash *= kPrime3;
    hash ^= hash >> 32;
    return hash;
}

} // namespace GxTexture
