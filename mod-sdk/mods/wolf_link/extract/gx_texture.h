// GameCube/Wii GX texture decoding to RGBA8, and the replacement key Dusklight and Dolphin give each texture.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace GxTexture {

enum class Format : uint8_t {
    I4 = 0x0,
    I8 = 0x1,
    IA4 = 0x2,
    IA8 = 0x3,
    RGB565 = 0x4,
    RGB5A3 = 0x5,
    RGBA8 = 0x6,
    C4 = 0x8,
    C8 = 0x9,
    C14X2 = 0xA,
    CMPR = 0xE,
};

enum class PaletteFormat : uint8_t { IA8 = 0, RGB565 = 1, RGB5A3 = 2 };

struct Palette {
    PaletteFormat format;
    // Big-endian 16-bit entries, as stored on the disc.
    std::span<const uint8_t> entries;
};

struct Image {
    Format format;
    uint16_t width;
    uint16_t height;
    // Level 0 in GX tile order; mip levels may follow and are ignored.
    std::span<const uint8_t> data;
    Palette palette;
};

bool IsPaletteFormat(Format format);
uint32_t GetBaseLevelSize(Format format, uint16_t width, uint16_t height);
// Writes width * height texels, top row first.
bool Decode(const Image& image, std::vector<uint8_t>& rgba8, std::string& error);
// tex1_{w}x{h}_{xxh64}[_{tlut xxh64}]_{format}, without extension.
std::string MakeReplacementKey(const Image& image);
uint64_t HashXxh64(std::span<const uint8_t> bytes);

} // namespace GxTexture
