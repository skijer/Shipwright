#include "j3d_texture_anim.h"

#include "j3d_anim.h"
#include "j3d_model.h"
#include "rarc.h"

#include <algorithm>

namespace J3dTextureAnim {
namespace {

using J3dFile::Reader;

constexpr size_t kPatternEntrySize = 8;
constexpr size_t kMatrixAxisSize = 0x12;
constexpr size_t kMatrixTrackSize = 3 * kMatrixAxisSize;
// J3D files keep the offset of their JAudio sound data in the header's last word; all ones means none.
constexpr size_t kSoundDataField = 0x1C;
constexpr uint32_t kNoSoundData = 0xFFFFFFFF;
constexpr size_t kSoundHeaderSize = 8;
constexpr size_t kSoundEntrySize = 0x20;

size_t GetTable(const Reader& file, size_t block, size_t field) {
    return block + file.ReadU32(block + field);
}

std::vector<std::string> ReadNameTable(const Reader& file, size_t table) {
    std::vector<std::string> names(file.ReadU16(table));
    for (size_t i = 0; i < names.size(); i++) {
        names[i] = file.ReadString(table + file.ReadU16(table + 4 + i * 4 + 2));
    }
    return names;
}

int32_t FindMaterial(const WolfAssets::Model& model, const std::string& name) {
    for (size_t material = 0; material < model.materials.size(); material++) {
        if (model.materials[material].name == name) {
            return static_cast<int32_t>(material);
        }
    }
    return -1;
}

// J3DAnmTexPattern: per material a run of TEX1 numbers, one per frame, the last one held.
void ReadPatterns(const Reader& file, size_t block, const WolfAssets::Model& model, WolfAssets::TextureAnimation& out) {
    const std::vector<std::string> names = ReadNameTable(file, GetTable(file, block, 0x1C));
    const size_t entries = GetTable(file, block, 0x10);
    const size_t values = GetTable(file, block, 0x14);
    const size_t count = std::min<size_t>(file.ReadU16(block + 0x0C), names.size());
    for (size_t track = 0; track < count; track++) {
        const int32_t material = FindMaterial(model, names[track]);
        const size_t entry = entries + track * kPatternEntrySize;
        const uint16_t keyCount = file.ReadU16(entry);
        if (material < 0 || keyCount == 0) {
            continue;
        }
        WolfAssets::TextureTrack animated{ static_cast<uint32_t>(material), true, {}, {} };
        for (uint16_t frame = 0; frame < out.frameCount; frame++) {
            const uint16_t key = std::min<uint16_t>(frame, static_cast<uint16_t>(keyCount - 1));
            const uint16_t tex1 = file.ReadU16(values + (file.ReadU16(entry + 2) + key) * 2);
            const int32_t texture = tex1 < model.textureByTex1.size() ? model.textureByTex1[tex1] : -1;
            animated.textureByFrame.push_back(static_cast<int16_t>(texture));
        }
        out.tracks.push_back(std::move(animated));
    }
}

// Only translation moves the eyes; a Maya matrix (J3DGetTextureMtxMaya) runs its V translation downwards.
void ReadMatrices(const Reader& file, size_t block, const WolfAssets::Model& model, WolfAssets::TextureAnimation& out) {
    const std::vector<std::string> names = ReadNameTable(file, GetTable(file, block, 0x1C));
    const size_t count = std::min<size_t>(file.ReadU16(block + 0x0C) / 3, names.size());
    const J3dAnim::KeyValues translations{ GetTable(file, block, 0x30), true };
    for (size_t track = 0; track < count; track++) {
        const int32_t material = FindMaterial(model, names[track]);
        if (material < 0) {
            continue;
        }
        const uint8_t slot = file.ReadU8(GetTable(file, block, 0x20) + track);
        const bool isMaya = slot < 16 && (model.materials[material].mayaTexMatrixSlots & (1u << slot));
        const size_t axes = GetTable(file, block, 0x14) + track * kMatrixTrackSize;
        WolfAssets::TextureTrack animated{ static_cast<uint32_t>(material), false, {}, {} };
        for (uint16_t frame = 0; frame < out.frameCount; frame++) {
            const float u =
                J3dAnim::SampleKeys(file, J3dAnim::ReadKeyTable(file, axes + 12), translations, frame, 0.0f);
            const float v = J3dAnim::SampleKeys(file, J3dAnim::ReadKeyTable(file, axes + kMatrixAxisSize + 12),
                                                translations, frame, 0.0f);
            animated.offsetByFrame.push_back(u);
            animated.offsetByFrame.push_back(isMaya ? -v : v);
        }
        out.tracks.push_back(std::move(animated));
    }
}

} // namespace

bool Read(std::span<const uint8_t> data, const std::string& name, const WolfAssets::Model& model,
          WolfAssets::TextureAnimation& out, std::string& error) {
    std::vector<uint8_t> decoded;
    if (!Rarc::DecodeYaz0(data.data(), data.size(), decoded)) {
        error = name + ": broken Yaz0 data";
        return false;
    }
    const Reader file(decoded);
    const size_t pattern = J3dFile::FindBlock(file, "TPT1");
    const size_t matrix = J3dFile::FindBlock(file, "TTK1");
    const size_t block = pattern != 0 ? pattern : matrix;
    if (block == 0) {
        error = name + ": neither a BTP nor a BTK";
        return false;
    }
    out = { name, static_cast<uint16_t>(file.ReadU16(block + 0x0A) + 1), {} };
    if (pattern != 0) {
        ReadPatterns(file, block, model, out);
    } else {
        ReadMatrices(file, block, model, out);
    }
    if (file.HasFailed()) {
        error = name + ": a track points outside the file";
        return false;
    }
    return true;
}

void ReadClipSounds(std::span<const uint8_t> bck, const std::map<uint32_t, std::string>& soundNames,
                    std::vector<WolfAssets::ClipSound>& out) {
    std::vector<uint8_t> decoded;
    if (!Rarc::DecodeYaz0(bck.data(), bck.size(), decoded)) {
        return;
    }
    const Reader file(decoded);
    const uint32_t sounds = file.ReadU32(kSoundDataField);
    if (sounds == kNoSoundData) {
        return;
    }
    const uint16_t count = file.ReadU16(sounds);
    for (uint16_t i = 0; i < count && !file.HasFailed(); i++) {
        const size_t entry = sounds + kSoundHeaderSize + i * kSoundEntrySize;
        const auto found = soundNames.find(file.ReadU32(entry));
        if (found == soundNames.end()) {
            continue;
        }
        out.push_back(
            { file.ReadF32(entry + 4), found->second, file.ReadF32(entry + 0x0C), file.ReadU8(entry + 0x14) });
    }
}

} // namespace J3dTextureAnim
