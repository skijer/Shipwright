// Samples a J3D joint animation (BCK, ANK1 block) into one BoneFrame per joint per frame.
#pragma once

#include "j3d_model.h"
#include "wolf_assets.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace J3dAnim {

struct ClipSource {
    // Raw or Yaz0-compressed.
    std::span<const uint8_t> bck;
    std::string name;
    const WolfAssets::Model& model;
    // From J3dModel::Read: frames are refitted for a runtime without scale compensation.
    // Empty keeps the file's values, for a runtime that compensates itself.
    const J3dModel::ScaleCompensation& compensation;
};

// One channel's keys in a J3D animation: count 0 means the default value, 1 a constant.
struct KeyTable {
    uint16_t count;
    uint16_t offset;
    uint16_t tangentMode;
};

// Where a channel's key values live: f32 or s16, indexed from offset.
struct KeyValues {
    size_t offset;
    bool isFloat;
};

KeyTable ReadKeyTable(const J3dFile::Reader& file, size_t offset);
// J3DGetKeyFrameInterpolation at this frame; absentValue when the table has no key.
float SampleKeys(const J3dFile::Reader& file, const KeyTable& table, const KeyValues& values, float frame,
                 float absentValue);
// A sampled J3D angle: truncated, shifted by the file's rotation scale and wrapped to s16 like the game does.
float ShiftToDegrees(float units, uint8_t shift);

// Samples frames 0..duration inclusive; framesByJoint is frame-major: [frame * jointCount + joint].
bool ReadClip(const ClipSource& source, WolfAssets::Clip& out, std::string& error);

} // namespace J3dAnim
