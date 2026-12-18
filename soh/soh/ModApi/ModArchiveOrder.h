#pragma once

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

// Mounting order decides custom item ids, and with them the seed a mod set generates. File systems list a
// folder in their own order, so this walks it the way NTFS does: by upper-cased name, a subfolder in its place.
namespace ModArchiveOrder {

// Folds ASCII only, whatever the locale, and reads the name as UTF-8 so that no code page can refuse it.
inline std::string FoldName(const std::filesystem::path& path) {
    const auto name = path.filename().u8string();
    std::string folded(name.begin(), name.end());
    std::transform(folded.begin(), folded.end(), folded.begin(), [](char character) {
        const bool isLowerCase = character >= 'a' && character <= 'z';
        return isLowerCase ? static_cast<char>(character - 'a' + 'A') : character;
    });
    return folded;
}

inline bool IsListedBefore(const std::filesystem::path& first, const std::filesystem::path& second) {
    const std::string firstName = FoldName(first);
    const std::string secondName = FoldName(second);
    if (firstName != secondName) {
        return firstName < secondName;
    }
    return first.filename() < second.filename();
}

inline void CollectFiles(const std::filesystem::path& folder, std::vector<std::filesystem::path>& files) {
    std::error_code error;
    std::vector<std::filesystem::path> children;
    auto child = std::filesystem::directory_iterator(folder, error);
    for (; !error && child != std::filesystem::directory_iterator(); child.increment(error)) {
        children.push_back(child->path());
    }
    std::sort(children.begin(), children.end(), IsListedBefore);
    for (const std::filesystem::path& path : children) {
        std::error_code ignored;
        if (std::filesystem::is_directory(path, ignored)) {
            CollectFiles(path, files);
        } else if (std::filesystem::is_regular_file(path, ignored)) {
            files.push_back(path);
        }
    }
}

inline std::vector<std::filesystem::path> ListFiles(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> files;
    CollectFiles(folder, files);
    return files;
}

} // namespace ModArchiveOrder
