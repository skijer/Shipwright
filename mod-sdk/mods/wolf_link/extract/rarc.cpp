#include "rarc.h"

#include <algorithm>
#include <cstring>

namespace Rarc {
namespace {

constexpr size_t kYaz0HeaderSize = 0x10;
constexpr size_t kRarcHeaderSize = 0x20;
constexpr size_t kInfoBlockSize = 0x18;
constexpr size_t kNodeSize = 0x10;
constexpr size_t kEntrySize = 0x14;
constexpr uint8_t kEntryIsDirectory = 0x02;
constexpr int kMaxDirectoryDepth = 64;

struct ArchiveView {
    const uint8_t* data;
    size_t size;
    size_t nodes;
    uint32_t nodeCount;
    size_t entries;
    uint32_t entryCount;
    size_t strings;
    size_t stringsSize;
    size_t fileData;
};

uint16_t ReadBe16(const uint8_t* bytes) {
    return static_cast<uint16_t>((bytes[0] << 8) | bytes[1]);
}

uint32_t ReadBe32(const uint8_t* bytes) {
    return (static_cast<uint32_t>(bytes[0]) << 24) | (static_cast<uint32_t>(bytes[1]) << 16) |
           (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
}

bool HasMagic(const uint8_t* data, size_t size, const char* magic) {
    return size >= 4 && std::memcmp(data, magic, 4) == 0;
}

bool IsRangeInside(size_t offset, size_t length, size_t size) {
    return offset <= size && length <= size - offset;
}

bool ReadName(const ArchiveView& view, uint32_t offset, std::string& name) {
    if (offset >= view.stringsSize) {
        return false;
    }
    const char* start = reinterpret_cast<const char*>(view.data + view.strings + offset);
    size_t limit = view.stringsSize - offset;
    const void* terminator = std::memchr(start, 0, limit);
    if (terminator == nullptr) {
        return false;
    }
    name.assign(start, static_cast<const char*>(terminator));
    return true;
}

bool CollectDirectory(const ArchiveView& view, uint32_t nodeIndex, const std::string& prefix, int depth,
                      std::vector<File>& out) {
    if (depth > kMaxDirectoryDepth || nodeIndex >= view.nodeCount) {
        return false;
    }
    const uint8_t* node = view.data + view.nodes + nodeIndex * kNodeSize;
    uint32_t count = ReadBe16(node + 0x0A);
    uint32_t first = ReadBe32(node + 0x0C);
    if (first > view.entryCount || count > view.entryCount - first) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t* entry = view.data + view.entries + (first + i) * kEntrySize;
        uint32_t typeAndName = ReadBe32(entry + 0x04);
        uint32_t offset = ReadBe32(entry + 0x08);
        uint32_t size = ReadBe32(entry + 0x0C);
        std::string name;
        if (!ReadName(view, typeAndName & 0xFFFFFF, name)) {
            return false;
        }
        if (name == "." || name == "..") {
            continue;
        }
        bool isDirectory = ((typeAndName >> 24) & kEntryIsDirectory) != 0;
        if (isDirectory) {
            if (!CollectDirectory(view, offset, prefix + name + "/", depth + 1, out)) {
                return false;
            }
            continue;
        }
        size_t start = view.fileData + offset;
        if (offset > view.size || !IsRangeInside(start, size, view.size)) {
            return false;
        }
        const uint8_t* bytes = view.data + start;
        out.push_back({ ReadBe16(entry), prefix + name, std::vector<uint8_t>(bytes, bytes + size) });
    }
    return true;
}

bool ParseArchive(const uint8_t* data, size_t size, std::vector<File>& out) {
    if (!HasMagic(data, size, "RARC") || size < kRarcHeaderSize + kInfoBlockSize) {
        return false;
    }
    const uint8_t* info = data + kRarcHeaderSize;
    ArchiveView view = {};
    view.data = data;
    view.size = size;
    view.fileData = kRarcHeaderSize + size_t{ ReadBe32(data + 0x0C) };
    view.nodeCount = ReadBe32(info + 0x00);
    view.nodes = kRarcHeaderSize + size_t{ ReadBe32(info + 0x04) };
    view.entryCount = ReadBe32(info + 0x08);
    view.entries = kRarcHeaderSize + size_t{ ReadBe32(info + 0x0C) };
    view.stringsSize = ReadBe32(info + 0x10);
    view.strings = kRarcHeaderSize + size_t{ ReadBe32(info + 0x14) };
    bool hasValidTables = IsRangeInside(view.nodes, size_t{ view.nodeCount } * kNodeSize, size) &&
                          IsRangeInside(view.entries, size_t{ view.entryCount } * kEntrySize, size) &&
                          IsRangeInside(view.strings, view.stringsSize, size) && view.fileData <= size;
    if (!hasValidTables) {
        return false;
    }
    out.clear();
    return CollectDirectory(view, 0, "", 0, out);
}

} // namespace

bool DecodeYaz0(const uint8_t* data, size_t size, std::vector<uint8_t>& out) {
    if (!HasMagic(data, size, "Yaz0")) {
        out.assign(data, data + size);
        return true;
    }
    if (size < kYaz0HeaderSize) {
        return false;
    }
    size_t decodedSize = ReadBe32(data + 4);
    out.assign(decodedSize, 0);
    size_t source = kYaz0HeaderSize;
    size_t written = 0;
    while (written < decodedSize) {
        if (source >= size) {
            return false;
        }
        uint8_t codes = data[source++];
        for (int bit = 7; bit >= 0 && written < decodedSize; bit--) {
            if ((codes >> bit) & 1) {
                if (source >= size) {
                    return false;
                }
                out[written++] = data[source++];
                continue;
            }
            if (source + 2 > size) {
                return false;
            }
            uint8_t high = data[source];
            uint8_t low = data[source + 1];
            source += 2;
            size_t distance = (size_t{ high & 0x0Fu } << 8 | low) + 1;
            size_t length = high >> 4;
            if (length == 0) {
                if (source >= size) {
                    return false;
                }
                length = size_t{ data[source++] } + 0x12;
            } else {
                length += 2;
            }
            if (distance > written) {
                return false;
            }
            length = std::min(length, decodedSize - written);
            // Byte by byte on purpose: a copy may overlap its own output to repeat a short run.
            for (size_t i = 0; i < length; i++) {
                out[written] = out[written - distance];
                written++;
            }
        }
    }
    return true;
}

bool ReadArchive(const std::vector<uint8_t>& archive, std::vector<File>& out) {
    if (!HasMagic(archive.data(), archive.size(), "Yaz0")) {
        return ParseArchive(archive.data(), archive.size(), out);
    }
    std::vector<uint8_t> decoded;
    if (!DecodeYaz0(archive.data(), archive.size(), decoded)) {
        return false;
    }
    return ParseArchive(decoded.data(), decoded.size(), out);
}

const File* FindFile(const std::vector<File>& files, const std::string& path) {
    for (const File& file : files) {
        if (file.path == path) {
            return &file;
        }
    }
    return nullptr;
}

} // namespace Rarc
