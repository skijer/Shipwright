#include "stored_zip.h"

namespace StoredZip {
namespace {

constexpr uint32_t kLocalHeaderSignature = 0x04034B50;
constexpr uint32_t kDirectoryHeaderSignature = 0x02014B50;
constexpr uint32_t kDirectoryEndSignature = 0x06054B50;
constexpr uint16_t kZipVersion = 20;
constexpr uint16_t kDosDateOf1980 = 0x21;

void AppendU16(std::vector<uint8_t>& bytes, uint32_t value) {
    bytes.push_back(static_cast<uint8_t>(value));
    bytes.push_back(static_cast<uint8_t>(value >> 8));
}

void AppendU32(std::vector<uint8_t>& bytes, uint32_t value) {
    AppendU16(bytes, value & 0xFFFF);
    AppendU16(bytes, value >> 16);
}

uint32_t CalculateCrc32(const std::vector<uint8_t>& bytes) {
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320 & (0 - (crc & 1)));
        }
    }
    return ~crc;
}

void AppendEntryFields(std::vector<uint8_t>& zip, uint32_t crc, uint32_t size, size_t pathLength) {
    AppendU16(zip, kZipVersion);
    AppendU16(zip, 0);
    AppendU16(zip, 0);
    AppendU16(zip, 0);
    AppendU16(zip, kDosDateOf1980);
    AppendU32(zip, crc);
    AppendU32(zip, size);
    AppendU32(zip, size);
    AppendU16(zip, static_cast<uint32_t>(pathLength));
    AppendU16(zip, 0);
}

} // namespace

std::vector<uint8_t> Build(const std::vector<Entry>& entries) {
    std::vector<uint8_t> zip;
    std::vector<uint8_t> directory;
    for (const Entry& entry : entries) {
        const uint32_t crc = CalculateCrc32(entry.data);
        const uint32_t size = static_cast<uint32_t>(entry.data.size());
        const uint32_t localOffset = static_cast<uint32_t>(zip.size());

        AppendU32(zip, kLocalHeaderSignature);
        AppendEntryFields(zip, crc, size, entry.path.size());
        zip.insert(zip.end(), entry.path.begin(), entry.path.end());
        zip.insert(zip.end(), entry.data.begin(), entry.data.end());

        AppendU32(directory, kDirectoryHeaderSignature);
        AppendU16(directory, kZipVersion);
        AppendEntryFields(directory, crc, size, entry.path.size());
        AppendU16(directory, 0);
        AppendU16(directory, 0);
        AppendU16(directory, 0);
        AppendU32(directory, 0);
        AppendU32(directory, localOffset);
        directory.insert(directory.end(), entry.path.begin(), entry.path.end());
    }
    const uint32_t directoryOffset = static_cast<uint32_t>(zip.size());
    zip.insert(zip.end(), directory.begin(), directory.end());
    AppendU32(zip, kDirectoryEndSignature);
    AppendU16(zip, 0);
    AppendU16(zip, 0);
    AppendU16(zip, static_cast<uint32_t>(entries.size()));
    AppendU16(zip, static_cast<uint32_t>(entries.size()));
    AppendU32(zip, static_cast<uint32_t>(directory.size()));
    AppendU32(zip, directoryOffset);
    AppendU16(zip, 0);
    return zip;
}

} // namespace StoredZip
