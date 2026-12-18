// Reads Nintendo RARC archives (.arc), Yaz0-compressed or not.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Rarc {

struct File {
    uint16_t index;
    // Relative to the root folder, e.g. "bmwr/wl.bmd".
    std::string path;
    std::vector<uint8_t> data;
};

// Data that does not start with "Yaz0" is copied through unchanged.
bool DecodeYaz0(const uint8_t* data, size_t size, std::vector<uint8_t>& out);

// Lists the files depth-first in the archive's own order.
bool ReadArchive(const std::vector<uint8_t>& archive, std::vector<File>& out);

// Null when the archive has no file at that path.
const File* FindFile(const std::vector<File>& files, const std::string& path);

} // namespace Rarc
