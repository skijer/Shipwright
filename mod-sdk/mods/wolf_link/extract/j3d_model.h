// Converts a J3D model (BMD/BDL) into the wolf's skinned mesh, with the file and matrix helpers J3D data shares.
#pragma once

#include "wolf_assets.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace J3dFile {

// Reads big-endian values; an out-of-range read returns zero and marks the reader as failed.
class Reader {
  public:
    explicit Reader(std::span<const uint8_t> bytes);
    uint8_t ReadU8(size_t offset) const;
    uint16_t ReadU16(size_t offset) const;
    int16_t ReadS16(size_t offset) const;
    uint32_t ReadU32(size_t offset) const;
    float ReadF32(size_t offset) const;
    std::span<const uint8_t> GetSlice(size_t offset, size_t length) const;
    std::string ReadString(size_t offset) const;
    size_t GetSize() const;
    bool HasFailed() const;

  private:
    bool HasRange(size_t offset, size_t length) const;

    std::span<const uint8_t> mBytes;
    mutable bool mHasFailed = false;
};

// Offset of the first block with this four-character tag after the 0x20-byte file header, or 0 when absent.
size_t FindBlock(const Reader& file, const char* tag);

} // namespace J3dFile

namespace J3dMath {

// GX layout: rows[row][column], translation in column 3.
struct Affine {
    std::array<std::array<float, 4>, 3> rows;
};

Affine MakeIdentity();
Affine Multiply(const Affine& left, const Affine& right);
float GetDeterminant(const Affine& matrix);
Affine Invert(const Affine& matrix);
// T * Rz * Ry * Rx * S, the runtime's BuildLocalMatrix.
Affine BuildLocalMatrix(const WolfAssets::BoneFrame& frame);
// The game's Maya rule: a compensating joint's rotation rows are divided by its parent's own local scale.
Affine BuildJ3dLocalMatrix(const WolfAssets::BoneFrame& frame, const WolfAssets::BoneFrame* compensatedParent);

} // namespace J3dMath

namespace J3dModel {

// Per joint, in JNT1 order: true when the joint ignores its parent's scale (Maya segment scale compensate).
using ScaleCompensation = std::vector<bool>;

// Empty when the parent links form a cycle.
std::vector<uint16_t> ListJointsParentFirst(const std::vector<WolfAssets::Joint>& joints);
// Accepts the file raw or Yaz0-compressed.
bool Read(std::span<const uint8_t> bmd, WolfAssets::Model& out, ScaleCompensation& compensation, std::string& error);

} // namespace J3dModel
