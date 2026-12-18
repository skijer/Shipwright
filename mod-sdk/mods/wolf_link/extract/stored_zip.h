#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace StoredZip {

struct Entry {
    std::string path;
    std::vector<uint8_t> data;
};

// An uncompressed zip, which Ship mounts as an .o2r archive.
std::vector<uint8_t> Build(const std::vector<Entry>& entries);

} // namespace StoredZip
