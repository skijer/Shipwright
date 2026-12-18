#include "tp_disc.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <utility>
#include <vector>

namespace TpDisc {
namespace {

constexpr size_t kAesBlockSize = 16;
constexpr size_t kAesRoundKeysSize = 176;
constexpr uint32_t kAesRounds = 10;

constexpr uint32_t kWiiMagic = 0x5D1C9EA3;
constexpr uint32_t kGameCubeMagic = 0xC2339F3D;
constexpr size_t kDiscHeaderSize = 0x440;
constexpr uint64_t kWiiMagicField = 0x18;
constexpr uint64_t kGameCubeMagicField = 0x1C;
constexpr uint64_t kNkitMagicField = 0x200;
constexpr uint64_t kFstLocationField = 0x424;
constexpr uint64_t kMaxFstSize = 0x1000000;
constexpr size_t kFstEntrySize = 12;

constexpr uint64_t kPartitionTableOffset = 0x40000;
constexpr uint32_t kPartitionGroupCount = 4;
constexpr uint32_t kMaxPartitionsPerGroup = 64;
constexpr uint32_t kDataPartitionType = 0;
constexpr size_t kPartitionHeaderSize = 0x2C0;
constexpr size_t kTitleKeyField = 0x1BF;
constexpr size_t kTitleIdField = 0x1DC;
constexpr size_t kCommonKeyIndexField = 0x1F1;
constexpr size_t kPartitionDataOffsetField = 0x2B8;
constexpr size_t kPartitionDataSizeField = 0x2BC;

constexpr uint64_t kClusterSize = 0x8000;
constexpr uint64_t kClusterHashSize = 0x400;
constexpr uint64_t kClusterDataSize = kClusterSize - kClusterHashSize;
constexpr size_t kClusterIvField = 0x3D0;
constexpr size_t kCachedClusterCount = 4;

constexpr uint64_t kWbfsHeaderSize = 0x10;
constexpr size_t kWbfsDiscHeaderCopySize = 0x100;
constexpr uint64_t kWiiDualLayerSize = 143432ull * 2 * kClusterSize;

constexpr uint64_t kCisoHeaderSize = 0x8000;
constexpr size_t kCisoMapSize = 0x7FF8;
constexpr uint32_t kCisoBlockAbsent = UINT32_MAX;

// The Wii common keys (retail, then Korean), as published by Dolphin, nod and wit; the ticket picks one.
constexpr uint8_t kWiiCommonKeys[2][kAesBlockSize] = {
    { 0xEB, 0xE4, 0x2A, 0x22, 0x5E, 0x85, 0x93, 0xE4, 0x48, 0xD9, 0xC5, 0x45, 0x73, 0x81, 0xAA, 0xF7 },
    { 0x63, 0xB8, 0x2B, 0xB4, 0xF4, 0x61, 0x4E, 0x2E, 0x13, 0xF2, 0xFE, 0xFB, 0xBA, 0x4C, 0x9B, 0x7E },
};

uint16_t ReadBe16(const uint8_t* bytes) {
    return static_cast<uint16_t>((bytes[0] << 8) | bytes[1]);
}

uint32_t ReadBe32(const uint8_t* bytes) {
    return (static_cast<uint32_t>(bytes[0]) << 24) | (static_cast<uint32_t>(bytes[1]) << 16) |
           (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
}

uint32_t ReadLe32(const uint8_t* bytes) {
    return (static_cast<uint32_t>(bytes[3]) << 24) | (static_cast<uint32_t>(bytes[2]) << 16) |
           (static_cast<uint32_t>(bytes[1]) << 8) | bytes[0];
}

uint8_t MultiplyInField(uint8_t left, uint8_t right) {
    uint8_t product = 0;
    while (right != 0) {
        if (right & 1) {
            product ^= left;
        }
        left = static_cast<uint8_t>((left << 1) ^ ((left & 0x80) ? 0x1B : 0));
        right >>= 1;
    }
    return product;
}

uint8_t InvertInField(uint8_t value) {
    uint8_t result = 1;
    uint8_t base = value;
    for (uint32_t exponent = 254; exponent != 0; exponent >>= 1) {
        if (exponent & 1) {
            result = MultiplyInField(result, base);
        }
        base = MultiplyInField(base, base);
    }
    return value == 0 ? 0 : result;
}

uint8_t RotateLeft(uint8_t value, int shift) {
    return static_cast<uint8_t>((value << shift) | (value >> (8 - shift)));
}

struct AesTables {
    std::array<uint8_t, 256> sbox;
    std::array<uint8_t, 256> inverseSbox;
    std::array<uint8_t, 256> times9;
    std::array<uint8_t, 256> times11;
    std::array<uint8_t, 256> times13;
    std::array<uint8_t, 256> times14;
};

AesTables BuildAesTables() {
    AesTables tables = {};
    for (uint32_t i = 0; i < 256; i++) {
        uint8_t value = static_cast<uint8_t>(i);
        uint8_t inverse = InvertInField(value);
        uint8_t substituted = inverse ^ RotateLeft(inverse, 1) ^ RotateLeft(inverse, 2) ^ RotateLeft(inverse, 3) ^
                              RotateLeft(inverse, 4) ^ 0x63;
        tables.sbox[i] = substituted;
        tables.inverseSbox[substituted] = value;
        tables.times9[i] = MultiplyInField(value, 9);
        tables.times11[i] = MultiplyInField(value, 11);
        tables.times13[i] = MultiplyInField(value, 13);
        tables.times14[i] = MultiplyInField(value, 14);
    }
    return tables;
}

const AesTables& GetAesTables() {
    static const AesTables tables = BuildAesTables();
    return tables;
}

class Aes128Decryptor {
  public:
    explicit Aes128Decryptor(const uint8_t* key) : tables(GetAesTables()) {
        std::copy(key, key + kAesBlockSize, roundKeys.begin());
        uint8_t roundConstant = 1;
        for (size_t i = kAesBlockSize; i < kAesRoundKeysSize; i += 4) {
            std::array<uint8_t, 4> word = { roundKeys[i - 4], roundKeys[i - 3], roundKeys[i - 2], roundKeys[i - 1] };
            if (i % kAesBlockSize == 0) {
                word = { static_cast<uint8_t>(tables.sbox[word[1]] ^ roundConstant), tables.sbox[word[2]],
                         tables.sbox[word[3]], tables.sbox[word[0]] };
                roundConstant = MultiplyInField(roundConstant, 2);
            }
            for (size_t j = 0; j < 4; j++) {
                roundKeys[i + j] = roundKeys[i - kAesBlockSize + j] ^ word[j];
            }
        }
    }

    // Assumes input and output do not overlap.
    void DecryptCbc(const uint8_t* iv, const uint8_t* input, uint8_t* output, size_t size) const {
        const uint8_t* previous = iv;
        for (size_t offset = 0; offset + kAesBlockSize <= size; offset += kAesBlockSize) {
            DecryptBlock(input + offset, output + offset);
            for (size_t i = 0; i < kAesBlockSize; i++) {
                output[offset + i] ^= previous[i];
            }
            previous = input + offset;
        }
    }

  private:
    void DecryptBlock(const uint8_t* input, uint8_t* output) const {
        std::array<uint8_t, kAesBlockSize> state;
        for (size_t i = 0; i < kAesBlockSize; i++) {
            state[i] = input[i] ^ roundKeys[kAesRounds * kAesBlockSize + i];
        }
        for (uint32_t round = kAesRounds; round-- > 0;) {
            std::array<uint8_t, kAesBlockSize> shifted;
            for (size_t row = 0; row < 4; row++) {
                for (size_t column = 0; column < 4; column++) {
                    uint8_t source = state[row + 4 * ((column + 4 - row) % 4)];
                    shifted[row + 4 * column] =
                        tables.inverseSbox[source] ^ roundKeys[round * kAesBlockSize + row + 4 * column];
                }
            }
            if (round == 0) {
                std::copy(shifted.begin(), shifted.end(), output);
                return;
            }
            MixColumnsInverse(shifted, state);
        }
    }

    void MixColumnsInverse(const std::array<uint8_t, kAesBlockSize>& input,
                           std::array<uint8_t, kAesBlockSize>& output) const {
        for (size_t column = 0; column < kAesBlockSize; column += 4) {
            uint8_t a0 = input[column];
            uint8_t a1 = input[column + 1];
            uint8_t a2 = input[column + 2];
            uint8_t a3 = input[column + 3];
            output[column] = tables.times14[a0] ^ tables.times11[a1] ^ tables.times13[a2] ^ tables.times9[a3];
            output[column + 1] = tables.times9[a0] ^ tables.times14[a1] ^ tables.times11[a2] ^ tables.times13[a3];
            output[column + 2] = tables.times13[a0] ^ tables.times9[a1] ^ tables.times14[a2] ^ tables.times11[a3];
            output[column + 3] = tables.times11[a0] ^ tables.times13[a1] ^ tables.times9[a2] ^ tables.times14[a3];
        }
    }

    const AesTables& tables;
    std::array<uint8_t, kAesRoundKeysSize> roundKeys = {};
};

class ByteSource {
  public:
    virtual ~ByteSource() = default;
    virtual bool Read(uint64_t offset, uint8_t* out, uint64_t size) = 0;
};

template <typename ReadChunk>
bool ReadInChunks(uint64_t offset, uint8_t* out, uint64_t size, uint64_t chunkSize, ReadChunk readChunk) {
    while (size > 0) {
        uint64_t inChunk = offset % chunkSize;
        uint64_t length = std::min(size, chunkSize - inChunk);
        if (!readChunk(offset / chunkSize, inChunk, out, length)) {
            return false;
        }
        offset += length;
        out += length;
        size -= length;
    }
    return true;
}

class HostImage final : public ByteSource {
  public:
    HostImage(ReadAtFunc readAt, void* context, uint64_t fileSize)
        : readAt(readAt), context(context), fileSize(fileSize) {
    }

    bool Read(uint64_t offset, uint8_t* out, uint64_t size) override {
        if (offset > fileSize || size > fileSize - offset) {
            return false;
        }
        return size == 0 || readAt(context, offset, out, size);
    }

  private:
    ReadAtFunc readAt;
    void* context;
    uint64_t fileSize;
};

class WbfsImage final : public ByteSource {
  public:
    static std::unique_ptr<ByteSource> Create(std::unique_ptr<ByteSource> file) {
        std::array<uint8_t, kWbfsHeaderSize> header;
        if (!file->Read(0, header.data(), header.size())) {
            return nullptr;
        }
        uint32_t hdSectorShift = header[0x08];
        uint32_t sectorShift = header[0x09];
        bool hasFirstDisc = header[0x0C] != 0;
        if (hdSectorShift < 9 || hdSectorShift > 30 || sectorShift < 15 || sectorShift > 30 || !hasFirstDisc) {
            return nullptr;
        }
        size_t sectorCount = static_cast<size_t>(kWiiDualLayerSize >> sectorShift);
        std::vector<uint8_t> rawTable(sectorCount * 2);
        uint64_t tableOffset = (uint64_t{ 1 } << hdSectorShift) + kWbfsDiscHeaderCopySize;
        if (!file->Read(tableOffset, rawTable.data(), rawTable.size())) {
            return nullptr;
        }
        std::vector<uint16_t> sectors(sectorCount);
        for (size_t i = 0; i < sectorCount; i++) {
            sectors[i] = ReadBe16(&rawTable[i * 2]);
        }
        return std::unique_ptr<ByteSource>(new WbfsImage(std::move(file), sectorShift, std::move(sectors)));
    }

    bool Read(uint64_t offset, uint8_t* out, uint64_t size) override {
        uint64_t sectorSize = uint64_t{ 1 } << sectorShift;
        return ReadInChunks(offset, out, size, sectorSize,
                            [this](uint64_t sector, uint64_t inSector, uint8_t* chunk, uint64_t length) {
                                if (sector >= sectors.size()) {
                                    return false;
                                }
                                uint16_t stored = sectors[sector];
                                if (stored == 0) {
                                    std::memset(chunk, 0, length);
                                    return true;
                                }
                                return file->Read((uint64_t{ stored } << sectorShift) + inSector, chunk, length);
                            });
    }

  private:
    WbfsImage(std::unique_ptr<ByteSource> file, uint32_t sectorShift, std::vector<uint16_t> sectors)
        : file(std::move(file)), sectorShift(sectorShift), sectors(std::move(sectors)) {
    }

    std::unique_ptr<ByteSource> file;
    uint32_t sectorShift;
    std::vector<uint16_t> sectors;
};

class CisoImage final : public ByteSource {
  public:
    static std::unique_ptr<ByteSource> Create(std::unique_ptr<ByteSource> file) {
        std::vector<uint8_t> header(kCisoHeaderSize);
        if (!file->Read(0, header.data(), header.size())) {
            return nullptr;
        }
        uint32_t blockSize = ReadLe32(&header[4]);
        if (blockSize == 0) {
            return nullptr;
        }
        std::vector<uint32_t> storedBlocks(kCisoMapSize, kCisoBlockAbsent);
        uint32_t storedCount = 0;
        for (size_t i = 0; i < kCisoMapSize; i++) {
            if (header[8 + i] != 0) {
                storedBlocks[i] = storedCount++;
            }
        }
        return std::unique_ptr<ByteSource>(new CisoImage(std::move(file), blockSize, std::move(storedBlocks)));
    }

    bool Read(uint64_t offset, uint8_t* out, uint64_t size) override {
        return ReadInChunks(
            offset, out, size, blockSize, [this](uint64_t block, uint64_t inBlock, uint8_t* chunk, uint64_t length) {
                if (block >= storedBlocks.size()) {
                    return false;
                }
                uint32_t stored = storedBlocks[block];
                if (stored == kCisoBlockAbsent) {
                    std::memset(chunk, 0, length);
                    return true;
                }
                return file->Read(kCisoHeaderSize + uint64_t{ stored } * blockSize + inBlock, chunk, length);
            });
    }

  private:
    CisoImage(std::unique_ptr<ByteSource> file, uint32_t blockSize, std::vector<uint32_t> storedBlocks)
        : file(std::move(file)), blockSize(blockSize), storedBlocks(std::move(storedBlocks)) {
    }

    std::unique_ptr<ByteSource> file;
    uint32_t blockSize;
    std::vector<uint32_t> storedBlocks;
};

struct CachedCluster {
    uint64_t index = UINT64_MAX;
    uint64_t lastUse = 0;
    std::array<uint8_t, kClusterDataSize> data;
};

class WiiPartition final : public ByteSource {
  public:
    WiiPartition(std::unique_ptr<ByteSource> disc, uint64_t dataOffset, uint64_t dataSize, const uint8_t* titleKey)
        : disc(std::move(disc)), dataOffset(dataOffset), clusterCount(dataSize / kClusterSize), decryptor(titleKey),
          encrypted(kClusterSize), cache(kCachedClusterCount) {
    }

    bool Read(uint64_t offset, uint8_t* out, uint64_t size) override {
        return ReadInChunks(offset, out, size, kClusterDataSize,
                            [this](uint64_t cluster, uint64_t inCluster, uint8_t* chunk, uint64_t length) {
                                const CachedCluster* cached = GetCluster(cluster);
                                if (cached == nullptr) {
                                    return false;
                                }
                                std::memcpy(chunk, cached->data.data() + inCluster, length);
                                return true;
                            });
    }

  private:
    const CachedCluster* GetCluster(uint64_t cluster) {
        useCounter++;
        auto found = std::find_if(cache.begin(), cache.end(),
                                  [cluster](const CachedCluster& cached) { return cached.index == cluster; });
        if (found != cache.end()) {
            found->lastUse = useCounter;
            return &*found;
        }
        if (cluster >= clusterCount ||
            !disc->Read(dataOffset + cluster * kClusterSize, encrypted.data(), kClusterSize)) {
            return nullptr;
        }
        auto oldest =
            std::min_element(cache.begin(), cache.end(), [](const CachedCluster& left, const CachedCluster& right) {
                return left.lastUse < right.lastUse;
            });
        decryptor.DecryptCbc(&encrypted[kClusterIvField], &encrypted[kClusterHashSize], oldest->data.data(),
                             kClusterDataSize);
        oldest->index = cluster;
        oldest->lastUse = useCounter;
        return &*oldest;
    }

    std::unique_ptr<ByteSource> disc;
    uint64_t dataOffset;
    uint64_t clusterCount;
    Aes128Decryptor decryptor;
    std::vector<uint8_t> encrypted;
    std::vector<CachedCluster> cache;
    uint64_t useCounter = 0;
};

struct FileLocation {
    uint64_t offset;
    uint32_t size;
};

using FileTable = std::unordered_map<std::string, FileLocation>;

std::string ToLowerAscii(std::string text) {
    for (char& letter : text) {
        if (letter >= 'A' && letter <= 'Z') {
            letter = static_cast<char>(letter - 'A' + 'a');
        }
    }
    return text;
}

class FstDisc final : public WolfAssets::DiscReader {
  public:
    FstDisc(std::unique_ptr<ByteSource> volume, FileTable files) : volume(std::move(volume)), files(std::move(files)) {
    }

    bool ReadFile(const std::string& path, std::vector<uint8_t>& out) override {
        size_t start = path.find_first_not_of('/');
        if (start == std::string::npos) {
            return false;
        }
        auto found = files.find(ToLowerAscii(path.substr(start)));
        if (found == files.end()) {
            return false;
        }
        out.resize(found->second.size);
        return volume->Read(found->second.offset, out.data(), out.size());
    }

  private:
    std::unique_ptr<ByteSource> volume;
    FileTable files;
};

bool ReadEntryName(const std::vector<uint8_t>& fst, size_t stringsStart, uint32_t nameOffset, std::string& name) {
    size_t start = stringsStart + nameOffset;
    if (start >= fst.size()) {
        return false;
    }
    const char* text = reinterpret_cast<const char*>(&fst[start]);
    const void* terminator = std::memchr(text, 0, fst.size() - start);
    if (terminator == nullptr) {
        return false;
    }
    name.assign(text, static_cast<const char*>(terminator));
    return true;
}

// FST entries are 12 bytes: directory flag + name offset, then file offset or parent, then size or end index.
bool BuildFileTable(const std::vector<uint8_t>& fst, uint32_t offsetShift, FileTable& files) {
    if (fst.size() < kFstEntrySize) {
        return false;
    }
    uint32_t entryCount = ReadBe32(&fst[8]);
    if (entryCount == 0 || entryCount > fst.size() / kFstEntrySize) {
        return false;
    }
    size_t stringsStart = size_t{ entryCount } * kFstEntrySize;
    struct OpenDirectory {
        uint32_t end;
        std::string prefix;
    };
    std::vector<OpenDirectory> directories = { { entryCount, "" } };
    for (uint32_t i = 1; i < entryCount; i++) {
        while (i >= directories.back().end) {
            directories.pop_back();
        }
        const uint8_t* entry = &fst[i * kFstEntrySize];
        std::string name;
        if (!ReadEntryName(fst, stringsStart, ReadBe32(entry) & 0xFFFFFF, name)) {
            return false;
        }
        std::string path = directories.back().prefix + ToLowerAscii(name);
        uint32_t sizeOrEnd = ReadBe32(entry + 8);
        bool isDirectory = entry[0] != 0;
        if (!isDirectory) {
            files[path] = { uint64_t{ ReadBe32(entry + 4) } << offsetShift, sizeOrEnd };
            continue;
        }
        if (sizeOrEnd <= i || sizeOrEnd > directories.back().end) {
            return false;
        }
        directories.push_back({ sizeOrEnd, path + "/" });
    }
    return true;
}

std::unique_ptr<WolfAssets::DiscReader> OpenFileSystem(std::unique_ptr<ByteSource> volume, uint32_t offsetShift) {
    std::array<uint8_t, 8> location;
    if (!volume->Read(kFstLocationField, location.data(), location.size())) {
        return nullptr;
    }
    uint64_t fstOffset = uint64_t{ ReadBe32(&location[0]) } << offsetShift;
    uint64_t fstSize = uint64_t{ ReadBe32(&location[4]) } << offsetShift;
    if (fstSize > kMaxFstSize) {
        return nullptr;
    }
    std::vector<uint8_t> fst(static_cast<size_t>(fstSize));
    FileTable files;
    if (!volume->Read(fstOffset, fst.data(), fst.size()) || !BuildFileTable(fst, offsetShift, files)) {
        return nullptr;
    }
    return std::make_unique<FstDisc>(std::move(volume), std::move(files));
}

bool FindDataPartition(ByteSource& disc, uint64_t& partitionOffset) {
    std::array<uint8_t, kPartitionGroupCount * 8> groups;
    if (!disc.Read(kPartitionTableOffset, groups.data(), groups.size())) {
        return false;
    }
    for (uint32_t group = 0; group < kPartitionGroupCount; group++) {
        uint32_t count = std::min(ReadBe32(&groups[group * 8]), kMaxPartitionsPerGroup);
        std::vector<uint8_t> entries(size_t{ count } * 8);
        if (!disc.Read(uint64_t{ ReadBe32(&groups[group * 8 + 4]) } << 2, entries.data(), entries.size())) {
            return false;
        }
        for (uint32_t i = 0; i < count; i++) {
            if (ReadBe32(&entries[i * 8 + 4]) == kDataPartitionType) {
                partitionOffset = uint64_t{ ReadBe32(&entries[i * 8]) } << 2;
                return true;
            }
        }
    }
    return false;
}

std::unique_ptr<ByteSource> OpenDataPartition(std::unique_ptr<ByteSource> disc) {
    uint64_t partitionOffset = 0;
    std::array<uint8_t, kPartitionHeaderSize> header;
    if (!FindDataPartition(*disc, partitionOffset) || !disc->Read(partitionOffset, header.data(), header.size())) {
        return nullptr;
    }
    uint8_t commonKeyIndex = header[kCommonKeyIndexField];
    if (commonKeyIndex >= std::size(kWiiCommonKeys)) {
        return nullptr;
    }
    std::array<uint8_t, kAesBlockSize> iv = {};
    std::copy_n(&header[kTitleIdField], 8, iv.begin());
    std::array<uint8_t, kAesBlockSize> titleKey;
    Aes128Decryptor(kWiiCommonKeys[commonKeyIndex])
        .DecryptCbc(iv.data(), &header[kTitleKeyField], titleKey.data(), titleKey.size());
    uint64_t dataOffset = partitionOffset + (uint64_t{ ReadBe32(&header[kPartitionDataOffsetField]) } << 2);
    uint64_t dataSize = uint64_t{ ReadBe32(&header[kPartitionDataSizeField]) } << 2;
    return std::make_unique<WiiPartition>(std::move(disc), dataOffset, dataSize, titleKey.data());
}

bool HasMagic(const uint8_t* bytes, const char* magic) {
    return std::memcmp(bytes, magic, 4) == 0;
}

OpenError UnwrapContainer(std::unique_ptr<ByteSource>& image) {
    std::array<uint8_t, 4> magic;
    if (!image->Read(0, magic.data(), magic.size())) {
        return OpenError::NotADisc;
    }
    bool isUnsupported = HasMagic(magic.data(), "RVZ\x01") || HasMagic(magic.data(), "WIA\x01") ||
                         HasMagic(magic.data(), "\x01\xC0\x0B\xB1");
    if (isUnsupported) {
        return OpenError::UnsupportedFormat;
    }
    if (HasMagic(magic.data(), "WBFS")) {
        image = WbfsImage::Create(std::move(image));
    } else if (HasMagic(magic.data(), "CISO")) {
        image = CisoImage::Create(std::move(image));
    }
    return image == nullptr ? OpenError::Damaged : OpenError::None;
}

bool IsTwilightPrincess(const std::string& gameId, bool isWii) {
    return gameId.compare(0, 3, isWii ? "RZD" : "GZ2") == 0;
}

} // namespace

std::unique_ptr<WolfAssets::DiscReader> Open(ReadAtFunc readAt, void* context, uint64_t fileSize, std::string& gameId,
                                             OpenError& error) {
    gameId.clear();
    error = OpenError::NotADisc;
    if (readAt == nullptr) {
        return nullptr;
    }
    std::unique_ptr<ByteSource> image = std::make_unique<HostImage>(readAt, context, fileSize);
    error = UnwrapContainer(image);
    if (error != OpenError::None) {
        return nullptr;
    }
    std::array<uint8_t, kDiscHeaderSize> header;
    if (!image->Read(0, header.data(), header.size())) {
        error = OpenError::NotADisc;
        return nullptr;
    }
    bool isWii = ReadBe32(&header[kWiiMagicField]) == kWiiMagic;
    bool isGameCube = ReadBe32(&header[kGameCubeMagicField]) == kGameCubeMagic;
    if (!isWii && !isGameCube) {
        error = OpenError::NotADisc;
        return nullptr;
    }
    gameId.assign(reinterpret_cast<const char*>(header.data()), 6);
    if (isWii && HasMagic(&header[kNkitMagicField], "NKIT")) {
        error = OpenError::UnsupportedFormat;
        return nullptr;
    }
    if (!IsTwilightPrincess(gameId, isWii)) {
        error = OpenError::WrongGame;
        return nullptr;
    }
    std::unique_ptr<ByteSource> volume = isWii ? OpenDataPartition(std::move(image)) : std::move(image);
    std::unique_ptr<WolfAssets::DiscReader> reader =
        volume ? OpenFileSystem(std::move(volume), isWii ? 2 : 0) : nullptr;
    error = reader ? OpenError::None : OpenError::Damaged;
    return reader;
}

} // namespace TpDisc
