#include "dome_model.h"

#include "gx_texture.h"
#include "j3d_anim.h"
#include "j3d_model.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace DomeModel {
namespace {

using J3dFile::Reader;
using WolfAssets::MaterialAnimation;
using WolfAssets::MaterialAnimations;
using WolfAssets::TevColor;
using WolfAssets::TexMatrixCenter;
using WolfAssets::TexMatrixFrame;

constexpr const char* kModelPath = "bmdr/s_ball_yami.bmd";
constexpr const char* kColorPath = "brk/s_ball_yami.brk";
constexpr const char* kTexMatrixPath = "btk/s_ball_yami.btk";
constexpr const char* kClipName = "s_ball_yami";
constexpr size_t kParticleTexturesField = 0x0C;
constexpr size_t kParticleTextureName = 0x0C;
constexpr size_t kParticleTextureHeader = 0x20;

constexpr size_t kJointEntrySize = 0x40;
constexpr size_t kMaterialEntrySize = 0x14C;
constexpr size_t kTexMatrixEntrySize = 0x64;
constexpr size_t kTexMatrixSlots = 10;
constexpr size_t kColorTrackEntrySize = 0x1C;
constexpr size_t kTexMatrixAxisSize = 0x12;
constexpr uint16_t kNoIndex = 0xFFFF;

// J3DAnmTevRegKey clamps animated colour registers to GXColorS10's range and konst colours to u8.
constexpr float kMinColorRegister = -0x400;
constexpr float kMaxColorRegister = 0x3FF;
constexpr float kMaxKonst = 0xFF;

struct MaterialSetup {
    std::string name;
    std::array<TevColor, WolfAssets::kTevRegisters> registers;
    std::vector<TexMatrixCenter> centers;
    std::vector<TexMatrixFrame> texMatrices;
};

// A BRK block holds two parallel track sets, one for the colour registers and one for the konst colours.
struct ColorTrackSet {
    uint16_t count;
    size_t entries;
    size_t names;
    std::array<size_t, 4> channels;
    size_t firstRegister;
    float minValue;
    float maxValue;
};

bool ReadDecoded(const std::vector<Rarc::File>& files, const char* path, std::vector<uint8_t>& out,
                 std::string& error) {
    const Rarc::File* file = Rarc::FindFile(files, path);
    if (file == nullptr) {
        error = std::string("AlAnm.arc has no ") + path;
        return false;
    }
    if (!Rarc::DecodeYaz0(file->data.data(), file->data.size(), out)) {
        error = std::string(path) + ": broken Yaz0 data";
        return false;
    }
    return true;
}

// J3D's ResNTAB: u16 count, u16 pad, then per name a u16 hash and a u16 offset from the table.
std::vector<std::string> ReadNameTable(const Reader& file, size_t table) {
    std::vector<std::string> names(file.ReadU16(table));
    for (size_t i = 0; i < names.size(); i++) {
        names[i] = file.ReadString(table + file.ReadU16(table + 4 + i * 4 + 2));
    }
    return names;
}

size_t GetTable(const Reader& file, size_t block, size_t field) {
    return block + file.ReadU32(block + field);
}

WolfAssets::BoneFrame ReadBindFrame(const Reader& file, size_t entry) {
    auto readDegrees = [&](size_t offset) { return J3dAnim::ShiftToDegrees(file.ReadS16(offset), 0); };
    return { file.ReadF32(entry + 0x18), file.ReadF32(entry + 0x1C), file.ReadF32(entry + 0x20),
             readDegrees(entry + 0x10),  readDegrees(entry + 0x12),  readDegrees(entry + 0x14),
             file.ReadF32(entry + 0x04), file.ReadF32(entry + 0x08), file.ReadF32(entry + 0x0C) };
}

// The skinned-model loader wants at least one clip, so the dome gets its JNT1 rest pose as one.
bool ReadBindClip(const Reader& file, Dome& out, std::string& error) {
    const size_t block = J3dFile::FindBlock(file, "JNT1");
    if (block == 0 || file.ReadU16(block + 8) != out.model.joints.size()) {
        error = std::string(kModelPath) + ": its JNT1 block does not match its joints";
        return false;
    }
    const size_t entries = GetTable(file, block, 0x0C);
    const size_t remap = GetTable(file, block, 0x10);
    WolfAssets::Clip clip{ kClipName, 1, {} };
    for (size_t joint = 0; joint < out.model.joints.size(); joint++) {
        clip.framesByJoint.push_back(ReadBindFrame(file, entries + file.ReadU16(remap + joint * 2) * kJointEntrySize));
    }
    out.clips.push_back(std::move(clip));
    return true;
}

TexMatrixFrame ReadTexMatrix(const Reader& file, size_t entry) {
    return { file.ReadF32(entry + 0x10), file.ReadF32(entry + 0x14),
             J3dAnim::ShiftToDegrees(file.ReadS16(entry + 0x18), 0), file.ReadF32(entry + 0x1C),
             file.ReadF32(entry + 0x20) };
}

void ReadTexMatrices(const Reader& file, size_t block, size_t init, MaterialSetup& setup) {
    const size_t texMatrices = GetTable(file, block, 0x40);
    size_t slotCount = 0;
    for (size_t slot = 0; slot < kTexMatrixSlots; slot++) {
        if (file.ReadU16(init + 0x48 + slot * 2) != kNoIndex) {
            slotCount = slot + 1;
        }
    }
    setup.centers.assign(slotCount, { 0.5f, 0.5f });
    setup.texMatrices.assign(slotCount, { 1.0f, 1.0f, 0.0f, 0.0f, 0.0f });
    for (size_t slot = 0; slot < slotCount; slot++) {
        const uint16_t index = file.ReadU16(init + 0x48 + slot * 2);
        if (index == kNoIndex) {
            continue;
        }
        const size_t entry = texMatrices + index * kTexMatrixEntrySize;
        setup.centers[slot] = { file.ReadF32(entry + 0x04), file.ReadF32(entry + 0x08) };
        setup.texMatrices[slot] = ReadTexMatrix(file, entry);
    }
}

void ReadRegisters(const Reader& file, size_t block, size_t init, MaterialSetup& setup) {
    const size_t tevColors = GetTable(file, block, 0x50);
    const size_t konstColors = GetTable(file, block, 0x54);
    setup.registers.fill({ 0, 0, 0, 0 });
    for (size_t slot = 0; slot < WolfAssets::kTevColorRegisters; slot++) {
        const uint16_t tevColor = file.ReadU16(init + 0xDC + slot * 2);
        const uint16_t konstColor = file.ReadU16(init + 0x94 + slot * 2);
        for (size_t channel = 0; channel < 4; channel++) {
            if (tevColor != kNoIndex) {
                setup.registers[slot][channel] = file.ReadS16(tevColors + tevColor * 8 + channel * 2);
            }
            if (konstColor != kNoIndex) {
                setup.registers[WolfAssets::kTevColorRegisters + slot][channel] =
                    file.ReadU8(konstColors + konstColor * 4 + channel);
            }
        }
    }
}

bool ReadMaterialSetups(const Reader& file, std::vector<MaterialSetup>& setups, std::string& error) {
    const size_t block = J3dFile::FindBlock(file, "MAT3");
    if (block == 0) {
        error = std::string(kModelPath) + " has no MAT3 block";
        return false;
    }
    const std::vector<std::string> names = ReadNameTable(file, GetTable(file, block, 0x14));
    setups.resize(file.ReadU16(block + 8));
    for (size_t material = 0; material < setups.size(); material++) {
        const size_t init =
            GetTable(file, block, 0x0C) + file.ReadU16(GetTable(file, block, 0x10) + material * 2) * kMaterialEntrySize;
        setups[material].name = material < names.size() ? names[material] : std::string();
        ReadRegisters(file, block, init, setups[material]);
        ReadTexMatrices(file, block, init, setups[material]);
    }
    return true;
}

// Frames the file does not touch keep the material's own values, so every frame is complete on its own.
void FillStaticTracks(const std::vector<MaterialSetup>& setups, MaterialAnimations& animations) {
    animations.materials.resize(setups.size());
    for (size_t material = 0; material < setups.size(); material++) {
        const MaterialSetup& setup = setups[material];
        MaterialAnimation& animation = animations.materials[material];
        animation.animatedRegisterMask = 0;
        animation.texMatrixCenters = setup.centers;
        for (uint16_t frame = 0; frame < animations.colorFrameCount; frame++) {
            animation.registersByFrame.insert(animation.registersByFrame.end(), setup.registers.begin(),
                                              setup.registers.end());
        }
        for (uint16_t frame = 0; frame < animations.texMatrixFrameCount; frame++) {
            animation.texMatricesByFrame.insert(animation.texMatricesByFrame.end(), setup.texMatrices.begin(),
                                                setup.texMatrices.end());
        }
    }
}

int32_t FindMaterial(const std::vector<MaterialSetup>& setups, const std::string& name) {
    for (size_t material = 0; material < setups.size(); material++) {
        if (setups[material].name == name) {
            return static_cast<int32_t>(material);
        }
    }
    return -1;
}

void ApplyColorTracks(const Reader& file, const ColorTrackSet& set, const std::vector<MaterialSetup>& setups,
                      MaterialAnimations& animations) {
    const std::vector<std::string> names = ReadNameTable(file, set.names);
    for (size_t track = 0; track < set.count && track < names.size(); track++) {
        const int32_t material = FindMaterial(setups, names[track]);
        const size_t entry = set.entries + track * kColorTrackEntrySize;
        const size_t reg = set.firstRegister + file.ReadU8(entry + 0x18);
        if (material < 0 || reg >= WolfAssets::kTevRegisters) {
            continue;
        }
        MaterialAnimation& animation = animations.materials[material];
        animation.animatedRegisterMask |= static_cast<uint8_t>(1u << reg);
        for (uint16_t frame = 0; frame < animations.colorFrameCount; frame++) {
            TevColor& color = animation.registersByFrame[frame * WolfAssets::kTevRegisters + reg];
            for (size_t channel = 0; channel < 4; channel++) {
                const float value = J3dAnim::SampleKeys(file, J3dAnim::ReadKeyTable(file, entry + channel * 6),
                                                        { set.channels[channel], false }, frame, 0.0f);
                color[channel] = static_cast<int16_t>(std::clamp(value, set.minValue, set.maxValue));
            }
        }
    }
}

// TRK1 keeps its colour-register fields first and the matching konst fields 4 bytes later.
ColorTrackSet ReadColorTrackSet(const Reader& file, size_t block, bool isKonst) {
    const size_t shift = isKonst ? 4 : 0;
    ColorTrackSet set{ file.ReadU16(block + 0x0C + (isKonst ? 2 : 0)),
                       GetTable(file, block, 0x20 + shift),
                       GetTable(file, block, 0x30 + shift),
                       {},
                       isKonst ? WolfAssets::kTevColorRegisters : 0,
                       isKonst ? 0.0f : kMinColorRegister,
                       isKonst ? kMaxKonst : kMaxColorRegister };
    for (size_t channel = 0; channel < 4; channel++) {
        set.channels[channel] = GetTable(file, block, 0x38 + (isKonst ? 0x10 : 0) + channel * 4);
    }
    return set;
}

TexMatrixFrame SampleTexMatrix(const Reader& file, size_t block, size_t axes, uint16_t frame) {
    const J3dAnim::KeyValues scales{ GetTable(file, block, 0x28), true };
    const J3dAnim::KeyValues rotations{ GetTable(file, block, 0x2C), false };
    const J3dAnim::KeyValues translations{ GetTable(file, block, 0x30), true };
    auto sample = [&](size_t axis, size_t channel, const J3dAnim::KeyValues& values, float absentValue) {
        const size_t table = axes + axis * kTexMatrixAxisSize + channel * 6;
        return J3dAnim::SampleKeys(file, J3dAnim::ReadKeyTable(file, table), values, frame, absentValue);
    };
    return { sample(0, 0, scales, 1.0f), sample(1, 0, scales, 1.0f),
             J3dAnim::ShiftToDegrees(sample(2, 1, rotations, 0.0f), file.ReadU8(block + 0x09)),
             sample(0, 2, translations, 0.0f), sample(1, 2, translations, 0.0f) };
}

// J3DAnmTextureSRTKey::calcTransform: U gives scale and translation u, V the v ones, W the rotation.
void ApplyTexMatrixTracks(const Reader& file, size_t block, const std::vector<MaterialSetup>& setups,
                          MaterialAnimations& animations) {
    const std::vector<std::string> names = ReadNameTable(file, GetTable(file, block, 0x1C));
    const size_t trackCount = std::min<size_t>(file.ReadU16(block + 0x0C) / 3, names.size());
    for (size_t track = 0; track < trackCount; track++) {
        const int32_t material = FindMaterial(setups, names[track]);
        const size_t slot = file.ReadU8(GetTable(file, block, 0x20) + track);
        if (material < 0 || slot >= setups[material].centers.size()) {
            continue;
        }
        MaterialAnimation& animation = animations.materials[material];
        const size_t centers = GetTable(file, block, 0x24) + track * 12;
        animation.texMatrixCenters[slot] = { file.ReadF32(centers), file.ReadF32(centers + 4) };
        const size_t axes = GetTable(file, block, 0x14) + track * 3 * kTexMatrixAxisSize;
        const size_t slotCount = animation.texMatrixCenters.size();
        for (uint16_t frame = 0; frame < animations.texMatrixFrameCount; frame++) {
            animation.texMatricesByFrame[frame * slotCount + slot] = SampleTexMatrix(file, block, axes, frame);
        }
    }
}

bool ReadMaterialAnimations(const Reader& brk, const Reader& btk, const std::vector<MaterialSetup>& setups,
                            MaterialAnimations& out, std::string& error) {
    const size_t colorBlock = J3dFile::FindBlock(brk, "TRK1");
    const size_t texMatrixBlock = J3dFile::FindBlock(btk, "TTK1");
    if (colorBlock == 0 || texMatrixBlock == 0) {
        error = "s_ball_yami: its BRK has no TRK1 block or its BTK no TTK1 block";
        return false;
    }
    out.colorLoopMode = brk.ReadU8(colorBlock + 0x08);
    out.colorFrameCount = static_cast<uint16_t>(brk.ReadU16(colorBlock + 0x0A) + 1);
    out.texMatrixLoopMode = btk.ReadU8(texMatrixBlock + 0x08);
    out.texMatrixFrameCount = static_cast<uint16_t>(btk.ReadU16(texMatrixBlock + 0x0A) + 1);
    FillStaticTracks(setups, out);
    ApplyColorTracks(brk, ReadColorTrackSet(brk, colorBlock, false), setups, out);
    ApplyColorTracks(brk, ReadColorTrackSet(brk, colorBlock, true), setups, out);
    ApplyTexMatrixTracks(btk, texMatrixBlock, setups, out);
    if (brk.HasFailed() || btk.HasFailed()) {
        error = "s_ball_yami: a material track points outside its file";
        return false;
    }
    return true;
}

WolfAssets::Wrap ConvertWrap(uint8_t gxWrap) {
    switch (gxWrap) {
        case 1:
            return WolfAssets::Wrap::Repeat;
        case 2:
            return WolfAssets::Wrap::Mirror;
        default:
            return WolfAssets::Wrap::Clamp;
    }
}

// A BTI header, alone in a .bti file or in front of each JPC texture: format, size, wraps, data offset.
bool DecodeBti(const Reader& file, size_t header, WolfAssets::Texture& out, std::string& error) {
    GxTexture::Image image{};
    image.format = static_cast<GxTexture::Format>(file.ReadU8(header));
    image.width = file.ReadU16(header + 2);
    image.height = file.ReadU16(header + 4);
    if (GxTexture::IsPaletteFormat(image.format)) {
        error = "a particle texture is paletted";
        return false;
    }
    image.data = file.GetSlice(header + file.ReadU32(header + 0x1C),
                               GxTexture::GetBaseLevelSize(image.format, image.width, image.height));
    out.key = GxTexture::MakeReplacementKey(image);
    out.width = image.width;
    out.height = image.height;
    out.wrapS = ConvertWrap(file.ReadU8(header + 6));
    out.wrapT = ConvertWrap(file.ReadU8(header + 7));
    return !file.HasFailed() && GxTexture::Decode(image, out.rgba8, error);
}

// The JPC's textures follow its resources: per texture a TEX1 block, its name, then a BTI header and its data.
template <size_t Count>
bool ReadParticleTextures(const Reader& jpc, const std::array<const char*, Count>& names, WolfAssets::Model& model,
                          std::string& error) {
    std::vector<WolfAssets::Texture> found(names.size());
    std::vector<bool> isFound(found.size(), false);
    size_t block = jpc.ReadU32(kParticleTexturesField);
    for (uint16_t i = 0; i < jpc.ReadU16(0x0A) && !jpc.HasFailed(); i++) {
        const std::string name = jpc.ReadString(block + kParticleTextureName);
        for (size_t wanted = 0; wanted < found.size(); wanted++) {
            if (name != names[wanted]) {
                continue;
            }
            if (!DecodeBti(jpc, block + kParticleTextureHeader, found[wanted], error)) {
                return false;
            }
            isFound[wanted] = true;
        }
        block += jpc.ReadU32(block + 4);
    }
    if (jpc.HasFailed() || std::find(isFound.begin(), isFound.end(), false) != isFound.end()) {
        error = "the common particles lack a bind or sense texture";
        return false;
    }
    model.textures.insert(model.textures.end(), found.begin(), found.end());
    return true;
}

bool ReadScentTexture(const std::vector<uint8_t>& bti, WolfAssets::Model& model, std::string& error) {
    WolfAssets::Texture texture;
    if (!DecodeBti(Reader(bti), 0, texture, error)) {
        error = "moya.bti: " + error;
        return false;
    }
    model.textures.push_back(std::move(texture));
    return true;
}

} // namespace

bool Read(const Sources& sources, Dome& out, std::string& error) {
    out = {};
    std::vector<uint8_t> bmd;
    std::vector<uint8_t> brk;
    std::vector<uint8_t> btk;
    const bool isDecoded = ReadDecoded(sources.alAnmFiles, kModelPath, bmd, error) &&
                           ReadDecoded(sources.alAnmFiles, kColorPath, brk, error) &&
                           ReadDecoded(sources.alAnmFiles, kTexMatrixPath, btk, error);
    if (!isDecoded) {
        return false;
    }
    J3dModel::ScaleCompensation compensation;
    if (!J3dModel::Read(bmd, out.model, compensation, error)) {
        error = std::string(kModelPath) + ": " + error;
        return false;
    }
    const Reader model(bmd);
    std::vector<MaterialSetup> setups;
    const bool isRead = ReadBindClip(model, out, error) && ReadMaterialSetups(model, setups, error) &&
                        ReadMaterialAnimations(Reader(brk), Reader(btk), setups, out.materialAnimations, error);
    if (isRead && model.HasFailed()) {
        error = std::string(kModelPath) + ": a material table points outside the file";
        return false;
    }
    const Reader jpc(sources.particles);
    return isRead && ReadParticleTextures(jpc, WolfAssets::kBindParticleTextures, out.model, error) &&
           ReadParticleTextures(jpc, WolfAssets::kSenseParticleTextures, out.model, error) &&
           ReadScentTexture(sources.scentTexture, out.model, error);
}

} // namespace DomeModel
