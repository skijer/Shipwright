// Loads Dusklight/Dolphin texture packs from the mods folder: loose .dds/.png files rank like Dusklight's
// texture_replacements/ folder, .dusk bundles like Dusklight mods, which override it.
// Before the game headers: MM defines FLT_MAX only when <cfloat> has not.
#include <cfloat>

#include "texture_packs.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_ONLY_PNG
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#include "third_party/stb_image.h"
#include "third_party/bcdec.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {

constexpr uint64_t kWildcardTextureHash = 0xFFFFFFFFFFFFFFFFull;
constexpr uint64_t kWildcardTlutHash = 0xFFFFFFFFFFFFFFFEull;
constexpr uint32_t kMaxReplacementSide = 1024;
constexpr uint32_t kMaxBundleEntrySize = 256u * 1024 * 1024;
constexpr const char* kPackExtensions = ".dds;.png;.dusk";
constexpr std::string_view kBundleExtension = ".dusk";
constexpr std::string_view kBundleTextureFolder = "textures/";
constexpr std::string_view kBundleManifest = "mod.json";

struct TextureKey {
    uint64_t textureHash = 0;
    uint64_t tlutHash = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t format = 0;
    bool hasTlut = false;

    bool operator==(const TextureKey&) const = default;
};

enum class MatchTier : uint8_t { Exact, TlutWildcard, TextureWildcard, None };

struct CandidateOrigin {
    MatchTier tier = MatchTier::None;
    bool isInBundle = false;
    std::string bundlePath;
    std::string entryPath;
};

struct Selection {
    CandidateOrigin origin;
    std::vector<uint8_t> encoded;
};

struct PackScan {
    std::vector<std::optional<TextureKey>> requested;
    std::vector<std::optional<Selection>> selections;
};

struct Image {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba;
};

char ToLowerAscii(char character) {
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

int CompareFoldingCase(std::string_view lhs, std::string_view rhs) {
    const size_t count = std::min(lhs.size(), rhs.size());
    for (size_t i = 0; i < count; ++i) {
        const unsigned char lhsCharacter = static_cast<unsigned char>(ToLowerAscii(lhs[i]));
        const unsigned char rhsCharacter = static_cast<unsigned char>(ToLowerAscii(rhs[i]));
        if (lhsCharacter != rhsCharacter) {
            return lhsCharacter < rhsCharacter ? -1 : 1;
        }
    }
    if (lhs.size() == rhs.size()) {
        return 0;
    }
    return lhs.size() < rhs.size() ? -1 : 1;
}

bool EqualsFoldingCase(std::string_view lhs, std::string_view rhs) {
    return CompareFoldingCase(lhs, rhs) == 0;
}

int CompareBytes(std::string_view lhs, std::string_view rhs) {
    const int order = lhs.compare(rhs);
    if (order == 0) {
        return 0;
    }
    return order < 0 ? -1 : 1;
}

int CompareComponent(std::string_view lhs, std::string_view rhs, bool foldsCase) {
    const int folded = foldsCase ? CompareFoldingCase(lhs, rhs) : 0;
    return folded != 0 ? folded : CompareBytes(lhs, rhs);
}

int ComparePaths(std::string_view lhs, std::string_view rhs, bool foldsCase) {
    while (true) {
        const size_t lhsEnd = lhs.find('/');
        const size_t rhsEnd = rhs.find('/');
        const int order = CompareComponent(lhs.substr(0, lhsEnd), rhs.substr(0, rhsEnd), foldsCase);
        if (order != 0) {
            return order;
        }
        const bool isLhsLast = lhsEnd == std::string_view::npos;
        const bool isRhsLast = rhsEnd == std::string_view::npos;
        if (isLhsLast || isRhsLast) {
            return isLhsLast == isRhsLast ? 0 : (isLhsLast ? -1 : 1);
        }
        lhs.remove_prefix(lhsEnd + 1);
        rhs.remove_prefix(rhsEnd + 1);
    }
}

std::string_view GetFileName(std::string_view path) {
    const size_t slash = path.rfind('/');
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

bool HasExtension(std::string_view fileName, std::string_view extension) {
    const size_t dot = fileName.rfind('.');
    return dot != std::string_view::npos && EqualsFoldingCase(fileName.substr(dot), extension);
}

std::optional<uint64_t> ParseHex(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }
    uint64_t value = 0;
    for (const char character : text) {
        const char lower = ToLowerAscii(character);
        const bool isDigit = lower >= '0' && lower <= '9';
        if (!isDigit && (lower < 'a' || lower > 'f')) {
            return std::nullopt;
        }
        value = (value << 4) | static_cast<uint64_t>(isDigit ? lower - '0' : lower - 'a' + 10);
    }
    return value;
}

std::optional<uint32_t> ParseDecimal(std::string_view text) {
    uint32_t value = 0;
    const char* end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (text.empty() || error != std::errc{} || stop != end) {
        return std::nullopt;
    }
    return value;
}

std::optional<uint64_t> ParseHash(std::string_view text, uint64_t wildcard) {
    if (text == "$") {
        return wildcard;
    }
    return ParseHex(text);
}

// Mirrors aurora's split: at most 6 '_' parts, and a stem with more parts is rejected outright.
size_t SplitKeyParts(std::string_view stem, std::array<std::string_view, 6>& parts) {
    size_t count = 0;
    while (count < parts.size()) {
        const size_t underscore = stem.find('_');
        parts[count] = stem.substr(0, underscore);
        ++count;
        if (underscore == std::string_view::npos) {
            return count;
        }
        stem.remove_prefix(underscore + 1);
    }
    return 0;
}

bool ParseDimensions(std::string_view text, TextureKey& key) {
    const size_t separator = text.find('x');
    if (separator == std::string_view::npos) {
        return false;
    }
    const auto width = ParseDecimal(text.substr(0, separator));
    const auto height = ParseDecimal(text.substr(separator + 1));
    if (!width.has_value() || !height.has_value()) {
        return false;
    }
    key.width = *width;
    key.height = *height;
    return true;
}

std::optional<TextureKey> ParseKey(std::string_view stem) {
    std::array<std::string_view, 6> parts{};
    const size_t count = stem.starts_with("tex1_") ? SplitKeyParts(stem, parts) : 0;
    TextureKey key;
    if (count < 4 || !ParseDimensions(parts[1], key)) {
        return std::nullopt;
    }
    const size_t hashIndex = parts[2] == "m" ? 3 : 2;
    size_t remaining = count - hashIndex;
    if (remaining != 2 && remaining != 3) {
        return std::nullopt;
    }
    std::string_view formatPart = parts[count - 1];
    if (formatPart == "arb") {
        formatPart = parts[count - 2];
        --remaining;
    }
    key.hasTlut = remaining == 3;
    const auto textureHash = ParseHash(parts[hashIndex], kWildcardTextureHash);
    const auto tlutHash =
        key.hasTlut ? ParseHash(parts[hashIndex + 1], kWildcardTlutHash) : std::optional<uint64_t>{ 0 };
    const auto format = ParseDecimal(formatPart);
    if (!textureHash.has_value() || !tlutHash.has_value() || !format.has_value()) {
        return std::nullopt;
    }
    key.textureHash = *textureHash;
    key.tlutHash = *tlutHash;
    key.format = *format;
    return key;
}

bool IsSidecarMip(std::string_view stem) {
    const size_t digitsStart = stem.find_last_not_of("0123456789") + 1;
    return digitsStart < stem.size() && stem.substr(0, digitsStart).ends_with("_mip");
}

std::optional<TextureKey> ParseTextureFileName(std::string_view fileName) {
    if (!HasExtension(fileName, ".dds") && !HasExtension(fileName, ".png")) {
        return std::nullopt;
    }
    const std::string_view stem = fileName.substr(0, fileName.rfind('.'));
    if (IsSidecarMip(stem)) {
        return std::nullopt;
    }
    return ParseKey(stem);
}

MatchTier GetMatchTier(const TextureKey& requested, const TextureKey& candidate) {
    if (candidate == requested) {
        return MatchTier::Exact;
    }
    TextureKey tlutWildcard = requested;
    tlutWildcard.tlutHash = kWildcardTlutHash;
    if (requested.hasTlut && candidate == tlutWildcard) {
        return MatchTier::TlutWildcard;
    }
    TextureKey textureWildcard = requested;
    textureWildcard.textureHash = kWildcardTextureHash;
    return candidate == textureWildcard ? MatchTier::TextureWildcard : MatchTier::None;
}

// Any exact key beats any wildcard; then later bundles beat earlier ones and loose files, and inside one
// source the first path in Dusklight's sort order wins.
bool IsPreferred(const CandidateOrigin& challenger, const CandidateOrigin& holder) {
    if (challenger.tier != holder.tier) {
        return challenger.tier < holder.tier;
    }
    if (challenger.isInBundle != holder.isInBundle) {
        return challenger.isInBundle;
    }
    if (!challenger.isInBundle) {
        return ComparePaths(challenger.entryPath, holder.entryPath, true) < 0;
    }
    const int bundleOrder = ComparePaths(challenger.bundlePath, holder.bundlePath, false);
    if (bundleOrder != 0) {
        return bundleOrder > 0;
    }
    return challenger.entryPath < holder.entryPath;
}

template <typename LoadEncoded>
void OfferCandidate(PackScan& scan, const TextureKey& fileKey, CandidateOrigin origin, LoadEncoded loadEncoded) {
    std::optional<std::vector<uint8_t>> encoded;
    for (size_t i = 0; i < scan.requested.size(); ++i) {
        if (!scan.requested[i].has_value()) {
            continue;
        }
        origin.tier = GetMatchTier(*scan.requested[i], fileKey);
        std::optional<Selection>& selection = scan.selections[i];
        if (origin.tier == MatchTier::None || (selection.has_value() && !IsPreferred(origin, selection->origin))) {
            continue;
        }
        if (!encoded.has_value()) {
            encoded = loadEncoded();
        }
        selection = Selection{ origin, *encoded };
    }
}

uint16_t ReadU16(std::span<const uint8_t> bytes, size_t offset) {
    return static_cast<uint16_t>(bytes[offset] | (bytes[offset + 1] << 8));
}

uint32_t ReadU32(std::span<const uint8_t> bytes, size_t offset) {
    return static_cast<uint32_t>(ReadU16(bytes, offset)) | (static_cast<uint32_t>(ReadU16(bytes, offset + 2)) << 16);
}

struct ZipEntry {
    std::string_view name;
    uint16_t flags = 0;
    uint16_t method = 0;
    uint32_t compressedSize = 0;
    uint32_t uncompressedSize = 0;
    uint32_t localHeaderOffset = 0;
    bool isDirectory = false;
};

constexpr uint32_t kZipEndSignature = 0x06054b50;
constexpr uint32_t kZipCentralSignature = 0x02014b50;
constexpr uint32_t kZipLocalSignature = 0x04034b50;
constexpr size_t kZipEndSize = 22;
constexpr size_t kZipCentralSize = 46;
constexpr size_t kZipLocalSize = 30;
constexpr size_t kZipMaxCommentSize = 0xFFFF;
constexpr uint16_t kZipEncryptedFlag = 0x1;
constexpr uint16_t kZipStored = 0;
constexpr uint16_t kZipDeflated = 8;
constexpr uint32_t kDosDirectoryAttribute = 0x10;

std::optional<size_t> FindZipEnd(std::span<const uint8_t> bytes) {
    if (bytes.size() < kZipEndSize) {
        return std::nullopt;
    }
    const size_t last = bytes.size() - kZipEndSize;
    const size_t first = last > kZipMaxCommentSize ? last - kZipMaxCommentSize : 0;
    for (size_t offset = last + 1; offset-- > first;) {
        if (ReadU32(bytes, offset) == kZipEndSignature) {
            return offset;
        }
    }
    return std::nullopt;
}

std::optional<ZipEntry> ReadZipEntry(std::span<const uint8_t> bytes, size_t& offset) {
    if (offset + kZipCentralSize > bytes.size() || ReadU32(bytes, offset) != kZipCentralSignature) {
        return std::nullopt;
    }
    const size_t nameSize = ReadU16(bytes, offset + 28);
    const size_t nameOffset = offset + kZipCentralSize;
    if (nameOffset + nameSize > bytes.size()) {
        return std::nullopt;
    }
    ZipEntry entry;
    entry.name = std::string_view(reinterpret_cast<const char*>(bytes.data() + nameOffset), nameSize);
    entry.flags = ReadU16(bytes, offset + 8);
    entry.method = ReadU16(bytes, offset + 10);
    entry.compressedSize = ReadU32(bytes, offset + 20);
    entry.uncompressedSize = ReadU32(bytes, offset + 24);
    entry.localHeaderOffset = ReadU32(bytes, offset + 42);
    entry.isDirectory = entry.name.ends_with('/') || (ReadU32(bytes, offset + 38) & kDosDirectoryAttribute) != 0;
    offset = nameOffset + nameSize + ReadU16(bytes, offset + 30) + ReadU16(bytes, offset + 32);
    return entry;
}

std::optional<std::vector<ZipEntry>> ReadZipDirectory(std::span<const uint8_t> bytes) {
    const auto end = FindZipEnd(bytes);
    if (!end.has_value()) {
        return std::nullopt;
    }
    const uint16_t entryCount = ReadU16(bytes, *end + 10);
    size_t offset = ReadU32(bytes, *end + 16);
    std::vector<ZipEntry> entries;
    entries.reserve(entryCount);
    for (uint16_t i = 0; i < entryCount; ++i) {
        const auto entry = ReadZipEntry(bytes, offset);
        if (!entry.has_value()) {
            return std::nullopt;
        }
        entries.push_back(*entry);
    }
    return entries;
}

bool IsModBundle(const std::vector<ZipEntry>& entries) {
    const auto isManifest = [](const ZipEntry& entry) { return !entry.isDirectory && entry.name == kBundleManifest; };
    return std::count_if(entries.begin(), entries.end(), isManifest) == 1;
}

std::vector<uint8_t> InflateZipData(std::span<const uint8_t> compressed, uint32_t uncompressedSize) {
    std::vector<uint8_t> data(uncompressedSize);
    const int written = stbi_zlib_decode_noheader_buffer(
        reinterpret_cast<char*>(data.data()), static_cast<int>(data.size()),
        reinterpret_cast<const char*>(compressed.data()), static_cast<int>(compressed.size()));
    if (written < 0 || static_cast<uint32_t>(written) != uncompressedSize) {
        return {};
    }
    return data;
}

// An empty result makes the entry fail to decode, as an unreadable bundle entry does in Dusklight.
std::vector<uint8_t> ExtractZipEntry(std::span<const uint8_t> bytes, const ZipEntry& entry) {
    const size_t local = entry.localHeaderOffset;
    const bool isUsable = (entry.flags & kZipEncryptedFlag) == 0 && entry.uncompressedSize <= kMaxBundleEntrySize &&
                          entry.compressedSize <= kMaxBundleEntrySize;
    if (!isUsable || local + kZipLocalSize > bytes.size() || ReadU32(bytes, local) != kZipLocalSignature) {
        return {};
    }
    const size_t dataOffset = local + kZipLocalSize + ReadU16(bytes, local + 26) + ReadU16(bytes, local + 28);
    if (dataOffset + entry.compressedSize > bytes.size()) {
        return {};
    }
    const std::span<const uint8_t> data = bytes.subspan(dataOffset, entry.compressedSize);
    if (entry.method == kZipStored && entry.compressedSize == entry.uncompressedSize) {
        return std::vector<uint8_t>(data.begin(), data.end());
    }
    if (entry.method == kZipDeflated) {
        return InflateZipData(data, entry.uncompressedSize);
    }
    return {};
}

void OfferLooseFile(PackScan& scan, std::string_view path, std::span<const uint8_t> bytes) {
    const auto key = ParseTextureFileName(GetFileName(path));
    if (!key.has_value()) {
        return;
    }
    CandidateOrigin origin;
    origin.entryPath = path;
    OfferCandidate(scan, *key, origin, [bytes] { return std::vector<uint8_t>(bytes.begin(), bytes.end()); });
}

void OfferBundle(PackScan& scan, std::string_view path, std::span<const uint8_t> bytes) {
    const auto entries = ReadZipDirectory(bytes);
    if (!entries.has_value() || !IsModBundle(*entries)) {
        return;
    }
    for (const ZipEntry& entry : *entries) {
        const bool isTexture = !entry.isDirectory && entry.name.starts_with(kBundleTextureFolder);
        const auto key = isTexture ? ParseTextureFileName(GetFileName(entry.name)) : std::nullopt;
        if (!key.has_value()) {
            continue;
        }
        CandidateOrigin origin;
        origin.isInBundle = true;
        origin.bundlePath = path;
        origin.entryPath = entry.name;
        OfferCandidate(scan, *key, origin, [bytes, &entry] { return ExtractZipEntry(bytes, entry); });
    }
}

bool VisitPackFile(const char* path, const uint8_t* data, uint64_t size, void* userData) {
    PackScan& scan = *static_cast<PackScan*>(userData);
    const std::string_view relativePath(path);
    const std::span<const uint8_t> bytes(data, static_cast<size_t>(size));
    if (relativePath.ends_with(kBundleExtension)) {
        OfferBundle(scan, relativePath, bytes);
    } else {
        OfferLooseFile(scan, relativePath, bytes);
    }
    return true;
}

enum class DdsFormat : uint8_t { Rgba8, Bgra8, Bc1, Bc3, Bc5, Bc7 };

struct DdsPixelFormat {
    uint32_t size;
    uint32_t flags;
    uint32_t fourCc;
    uint32_t bitCount;
    uint32_t redMask;
    uint32_t greenMask;
    uint32_t blueMask;
    uint32_t alphaMask;
};

struct DdsHeader {
    uint32_t size;
    uint32_t flags;
    uint32_t height;
    uint32_t width;
    uint32_t pitchOrLinearSize;
    uint32_t depth;
    uint32_t mipMapCount;
    uint32_t reserved1[11];
    DdsPixelFormat pixelFormat;
    uint32_t caps;
    uint32_t caps2;
    uint32_t caps3;
    uint32_t caps4;
    uint32_t reserved2;
};
static_assert(sizeof(DdsHeader) == 124);

struct DdsLayout {
    DdsFormat format = DdsFormat::Rgba8;
    size_t dataOffset = 0;
};

constexpr uint32_t kDdsMagic = 0x20534444;
constexpr size_t kDdsHeaderOffset = sizeof(uint32_t);
constexpr size_t kDdsDx10HeaderSize = 20;
constexpr uint32_t kDdsFourCcFlag = 0x4;
constexpr uint32_t kDdsRgbFlag = 0x40;
constexpr uint32_t kDdsMipMapCountFlag = 0x20000;
constexpr uint32_t kDdsComplexCaps = 0x8;
constexpr uint32_t kDdsMipMapCaps = 0x400000;
constexpr uint32_t kDdsCubeOrVolumeCaps2 = 0x200 | 0x200000;
constexpr uint32_t kFourCcDxt1 = 0x31545844;
constexpr uint32_t kFourCcDxt5 = 0x35545844;
constexpr uint32_t kFourCcAti2 = 0x32495441;
constexpr uint32_t kFourCcDx10 = 0x30315844;
constexpr uint32_t kDx10Texture2d = 3;

std::optional<DdsFormat> ResolveDx10Format(uint32_t dxgiFormat) {
    switch (dxgiFormat) {
        case 28:
            return DdsFormat::Rgba8;
        case 87:
            return DdsFormat::Bgra8;
        case 71:
            return DdsFormat::Bc1;
        case 77:
            return DdsFormat::Bc3;
        case 83:
            return DdsFormat::Bc5;
        case 98:
            return DdsFormat::Bc7;
        default:
            return std::nullopt;
    }
}

std::optional<DdsLayout> ResolveDx10Layout(std::span<const uint8_t> bytes, size_t offset) {
    if (offset + kDdsDx10HeaderSize > bytes.size()) {
        return std::nullopt;
    }
    const bool isPlain2d = ReadU32(bytes, offset + 4) == kDx10Texture2d && ReadU32(bytes, offset + 12) == 1;
    const auto format = ResolveDx10Format(ReadU32(bytes, offset));
    if (!isPlain2d || !format.has_value()) {
        return std::nullopt;
    }
    return DdsLayout{ *format, offset + kDdsDx10HeaderSize };
}

std::optional<DdsLayout> ResolveFourCcLayout(std::span<const uint8_t> bytes, uint32_t fourCc, size_t offset) {
    switch (fourCc) {
        case kFourCcDxt1:
            return DdsLayout{ DdsFormat::Bc1, offset };
        case kFourCcDxt5:
            return DdsLayout{ DdsFormat::Bc3, offset };
        case kFourCcAti2:
            return DdsLayout{ DdsFormat::Bc5, offset };
        case kFourCcDx10:
            return ResolveDx10Layout(bytes, offset);
        default:
            return std::nullopt;
    }
}

std::optional<DdsLayout> ResolveUncompressedLayout(const DdsPixelFormat& pixelFormat, size_t offset) {
    const bool isRgba32 = (pixelFormat.flags & kDdsRgbFlag) != 0 && pixelFormat.bitCount == 32 &&
                          pixelFormat.greenMask == 0x0000FF00 && pixelFormat.alphaMask == 0xFF000000;
    if (isRgba32 && pixelFormat.redMask == 0x000000FF && pixelFormat.blueMask == 0x00FF0000) {
        return DdsLayout{ DdsFormat::Rgba8, offset };
    }
    if (isRgba32 && pixelFormat.redMask == 0x00FF0000 && pixelFormat.blueMask == 0x000000FF) {
        return DdsLayout{ DdsFormat::Bgra8, offset };
    }
    return std::nullopt;
}

std::optional<DdsLayout> ResolveDdsLayout(std::span<const uint8_t> bytes, const DdsHeader& header) {
    const size_t offset = kDdsHeaderOffset + sizeof(DdsHeader);
    if ((header.pixelFormat.flags & kDdsFourCcFlag) != 0) {
        return ResolveFourCcLayout(bytes, header.pixelFormat.fourCc, offset);
    }
    return ResolveUncompressedLayout(header.pixelFormat, offset);
}

uint32_t CountFullMipChain(uint32_t width, uint32_t height) {
    uint32_t count = 1;
    while (width > 1 || height > 1) {
        width = std::max(width >> 1, 1u);
        height = std::max(height >> 1, 1u);
        ++count;
    }
    return count;
}

std::optional<uint32_t> ResolveMipCount(const DdsHeader& header) {
    if (header.mipMapCount <= 1) {
        return 1;
    }
    const bool hasMipFlags = (header.flags & kDdsMipMapCountFlag) != 0 && (header.caps & kDdsComplexCaps) != 0 &&
                             (header.caps & kDdsMipMapCaps) != 0;
    if (!hasMipFlags || header.mipMapCount > CountFullMipChain(header.width, header.height)) {
        return std::nullopt;
    }
    return header.mipMapCount;
}

bool IsBlockCompressed(DdsFormat format) {
    return format != DdsFormat::Rgba8 && format != DdsFormat::Bgra8;
}

uint32_t GetBlockSize(DdsFormat format) {
    return format == DdsFormat::Bc1 ? 8 : 16;
}

uint64_t CalculateLevelSize(DdsFormat format, uint32_t width, uint32_t height) {
    if (!IsBlockCompressed(format)) {
        return static_cast<uint64_t>(width) * height * 4;
    }
    return static_cast<uint64_t>((width + 3) / 4) * ((height + 3) / 4) * GetBlockSize(format);
}

uint64_t CalculateChainSize(DdsFormat format, const DdsHeader& header, uint32_t mipCount) {
    uint64_t total = 0;
    for (uint32_t mip = 0; mip < mipCount; ++mip) {
        total += CalculateLevelSize(format, std::max(header.width >> mip, 1u), std::max(header.height >> mip, 1u));
    }
    return total;
}

bool IsValidDdsHeader(const DdsHeader& header) {
    return header.size == sizeof(DdsHeader) && header.pixelFormat.size == sizeof(DdsPixelFormat) && header.width != 0 &&
           header.height != 0 && (header.caps2 & kDdsCubeOrVolumeCaps2) == 0;
}

// Like Dusklight, the whole declared mip chain must be present and BC sizes must be whole blocks.
std::optional<DdsLayout> ReadDdsLayout(std::span<const uint8_t> bytes, DdsHeader& header) {
    if (bytes.size() < kDdsHeaderOffset + sizeof(DdsHeader) || ReadU32(bytes, 0) != kDdsMagic) {
        return std::nullopt;
    }
    std::memcpy(&header, bytes.data() + kDdsHeaderOffset, sizeof(DdsHeader));
    const auto layout = IsValidDdsHeader(header) ? ResolveDdsLayout(bytes, header) : std::nullopt;
    const auto mipCount = ResolveMipCount(header);
    if (!layout.has_value() || !mipCount.has_value() || layout->dataOffset > bytes.size()) {
        return std::nullopt;
    }
    const bool isAligned = !IsBlockCompressed(layout->format) || (header.width % 4 == 0 && header.height % 4 == 0);
    if (!isAligned || CalculateChainSize(layout->format, header, *mipCount) > bytes.size() - layout->dataOffset) {
        return std::nullopt;
    }
    return layout;
}

void DecodeBc5Block(const uint8_t* block, uint8_t* destination, int pitch) {
    std::array<uint8_t, 4 * 4 * 2> redGreen{};
    bcdec_bc5(block, redGreen.data(), 4 * 2);
    for (size_t pixel = 0; pixel < 16; ++pixel) {
        uint8_t* texel = destination + (pixel / 4) * static_cast<size_t>(pitch) + (pixel % 4) * 4;
        texel[0] = redGreen[pixel * 2];
        texel[1] = redGreen[pixel * 2 + 1];
        texel[2] = 0;
        texel[3] = 0xFF;
    }
}

void DecodeBlock(DdsFormat format, const uint8_t* block, uint8_t* destination, int pitch) {
    switch (format) {
        case DdsFormat::Bc1:
            bcdec_bc1(block, destination, pitch);
            return;
        case DdsFormat::Bc3:
            bcdec_bc3(block, destination, pitch);
            return;
        case DdsFormat::Bc5:
            DecodeBc5Block(block, destination, pitch);
            return;
        case DdsFormat::Bc7:
            bcdec_bc7(block, destination, pitch);
            return;
        default:
            return;
    }
}

void DecodeBlocks(DdsFormat format, const uint8_t* source, Image& image) {
    const int pitch = static_cast<int>(image.width * 4);
    for (uint32_t blockY = 0; blockY < image.height; blockY += 4) {
        for (uint32_t blockX = 0; blockX < image.width; blockX += 4) {
            uint8_t* destination = image.rgba.data() + (static_cast<size_t>(blockY) * image.width + blockX) * 4;
            DecodeBlock(format, source, destination, pitch);
            source += GetBlockSize(format);
        }
    }
}

void DecodeUncompressed(DdsFormat format, const uint8_t* source, Image& image) {
    std::memcpy(image.rgba.data(), source, image.rgba.size());
    if (format != DdsFormat::Bgra8) {
        return;
    }
    for (size_t texel = 0; texel < image.rgba.size(); texel += 4) {
        std::swap(image.rgba[texel], image.rgba[texel + 2]);
    }
}

std::optional<Image> DecodeDds(std::span<const uint8_t> bytes) {
    DdsHeader header{};
    const auto layout = ReadDdsLayout(bytes, header);
    if (!layout.has_value()) {
        return std::nullopt;
    }
    Image image{ header.width, header.height,
                 std::vector<uint8_t>(static_cast<size_t>(header.width) * header.height * 4) };
    if (IsBlockCompressed(layout->format)) {
        DecodeBlocks(layout->format, bytes.data() + layout->dataOffset, image);
    } else {
        DecodeUncompressed(layout->format, bytes.data() + layout->dataOffset, image);
    }
    return image;
}

std::optional<Image> DecodePng(std::span<const uint8_t> bytes) {
    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels =
        stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, 4);
    if (pixels == nullptr) {
        return std::nullopt;
    }
    const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    Image image{ static_cast<uint32_t>(width), static_cast<uint32_t>(height),
                 std::vector<uint8_t>(pixels, pixels + size) };
    stbi_image_free(pixels);
    return image;
}

std::optional<Image> DecodeSelection(const Selection& selection) {
    if (selection.encoded.empty()) {
        return std::nullopt;
    }
    if (HasExtension(selection.origin.entryPath, ".png")) {
        return DecodePng(selection.encoded);
    }
    return DecodeDds(selection.encoded);
}

Image HalveImage(const Image& source) {
    Image half{ std::max(source.width / 2, 1u), std::max(source.height / 2, 1u), {} };
    half.rgba.resize(static_cast<size_t>(half.width) * half.height * 4);
    const auto readChannel = [&source](uint32_t x, uint32_t y, uint32_t channel) {
        const uint32_t clampedX = std::min(x, source.width - 1);
        const uint32_t clampedY = std::min(y, source.height - 1);
        return static_cast<uint32_t>(
            source.rgba[(static_cast<size_t>(clampedY) * source.width + clampedX) * 4 + channel]);
    };
    for (uint32_t y = 0; y < half.height; ++y) {
        for (uint32_t x = 0; x < half.width; ++x) {
            for (uint32_t channel = 0; channel < 4; ++channel) {
                const uint32_t sum = readChannel(x * 2, y * 2, channel) + readChannel(x * 2 + 1, y * 2, channel) +
                                     readChannel(x * 2, y * 2 + 1, channel) +
                                     readChannel(x * 2 + 1, y * 2 + 1, channel);
                half.rgba[(static_cast<size_t>(y) * half.width + x) * 4 + channel] =
                    static_cast<uint8_t>((sum + 2) / 4);
            }
        }
    }
    return half;
}

bool StoreReplacement(const Selection& selection, WolfTextureReplacement& replacement) {
    std::optional<Image> image = DecodeSelection(selection);
    if (!image.has_value()) {
        return false;
    }
    while (std::max(image->width, image->height) > kMaxReplacementSide) {
        image = HalveImage(*image);
    }
    auto* pixels = static_cast<uint8_t*>(std::malloc(image->rgba.size()));
    if (pixels == nullptr) {
        return false;
    }
    std::memcpy(pixels, image->rgba.data(), image->rgba.size());
    replacement.width = static_cast<uint16_t>(image->width);
    replacement.height = static_cast<uint16_t>(image->height);
    replacement.rgba8 = pixels;
    return true;
}

PackScan CreateScan(const char* const* keys, uint32_t keyCount) {
    PackScan scan;
    scan.requested.reserve(keyCount);
    for (uint32_t i = 0; i < keyCount; ++i) {
        scan.requested.push_back(keys[i] != nullptr ? ParseKey(keys[i]) : std::nullopt);
    }
    scan.selections.resize(keyCount);
    return scan;
}

} // namespace

extern "C" uint32_t TexturePacks_Find(const SOHModApi* api, const char* const* keys, uint32_t keyCount,
                                      WolfTextureReplacement* out) {
    if (keys == nullptr || out == nullptr) {
        return 0;
    }
    std::fill(out, out + keyCount, WolfTextureReplacement{});
    if (!SOH_MOD_API_HAS(api, ReadModsFolderFiles) || api->ReadModsFolderFiles == nullptr) {
        return 0;
    }
    PackScan scan = CreateScan(keys, keyCount);
    api->ReadModsFolderFiles(kPackExtensions, VisitPackFile, &scan);
    uint32_t found = 0;
    for (uint32_t i = 0; i < keyCount; ++i) {
        if (scan.selections[i].has_value() && StoreReplacement(*scan.selections[i], out[i])) {
            ++found;
        }
    }
    return found;
}

extern "C" void TexturePacks_Free(WolfTextureReplacement* replacements, uint32_t count) {
    if (replacements == nullptr) {
        return;
    }
    for (uint32_t i = 0; i < count; ++i) {
        std::free(replacements[i].rgba8);
        replacements[i] = WolfTextureReplacement{};
    }
}
