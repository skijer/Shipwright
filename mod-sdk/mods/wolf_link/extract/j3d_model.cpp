#include "j3d_model.h"

#include "gx_texture.h"
#include "rarc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <numbers>

namespace J3dFile {

Reader::Reader(std::span<const uint8_t> bytes) : mBytes(bytes) {
}

bool Reader::HasRange(size_t offset, size_t length) const {
    if (offset > mBytes.size() || length > mBytes.size() - offset) {
        mHasFailed = true;
        return false;
    }
    return true;
}

uint8_t Reader::ReadU8(size_t offset) const {
    return HasRange(offset, 1) ? mBytes[offset] : 0;
}

uint16_t Reader::ReadU16(size_t offset) const {
    if (!HasRange(offset, 2)) {
        return 0;
    }
    return static_cast<uint16_t>((mBytes[offset] << 8) | mBytes[offset + 1]);
}

int16_t Reader::ReadS16(size_t offset) const {
    return static_cast<int16_t>(ReadU16(offset));
}

uint32_t Reader::ReadU32(size_t offset) const {
    return (static_cast<uint32_t>(ReadU16(offset)) << 16) | ReadU16(offset + 2);
}

float Reader::ReadF32(size_t offset) const {
    uint32_t bits = ReadU32(offset);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

std::span<const uint8_t> Reader::GetSlice(size_t offset, size_t length) const {
    if (!HasRange(offset, length)) {
        return {};
    }
    return mBytes.subspan(offset, length);
}

std::string Reader::ReadString(size_t offset) const {
    std::string text;
    while (HasRange(offset, 1) && mBytes[offset] != 0) {
        text.push_back(static_cast<char>(mBytes[offset]));
        offset++;
    }
    return text;
}

size_t Reader::GetSize() const {
    return mBytes.size();
}

bool Reader::HasFailed() const {
    return mHasFailed;
}

size_t FindBlock(const Reader& file, const char* tag) {
    size_t offset = 0x20;
    while (offset + 8 <= file.GetSize()) {
        std::span<const uint8_t> name = file.GetSlice(offset, 4);
        uint32_t size = file.ReadU32(offset + 4);
        if (std::equal(name.begin(), name.end(), tag)) {
            return offset;
        }
        if (size < 8) {
            return 0;
        }
        offset += size;
    }
    return 0;
}

} // namespace J3dFile

namespace J3dMath {

Affine MakeIdentity() {
    Affine identity{};
    identity.rows[0][0] = 1.0f;
    identity.rows[1][1] = 1.0f;
    identity.rows[2][2] = 1.0f;
    return identity;
}

Affine Multiply(const Affine& left, const Affine& right) {
    Affine product{};
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 4; column++) {
            float sum = column == 3 ? left.rows[row][3] : 0.0f;
            for (size_t k = 0; k < 3; k++) {
                sum += left.rows[row][k] * right.rows[k][column];
            }
            product.rows[row][column] = sum;
        }
    }
    return product;
}

float GetDeterminant(const Affine& matrix) {
    const auto& m = matrix.rows;
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) + m[0][1] * (m[1][2] * m[2][0] - m[1][0] * m[2][2]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

Affine Invert(const Affine& matrix) {
    const auto& m = matrix.rows;
    float determinant = GetDeterminant(matrix);
    float scale = std::abs(determinant) > 1e-12f ? 1.0f / determinant : 0.0f;
    Affine inverse{};
    auto& r = inverse.rows;
    r[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) * scale;
    r[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) * scale;
    r[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) * scale;
    r[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * scale;
    r[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * scale;
    r[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * scale;
    r[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * scale;
    r[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * scale;
    r[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * scale;
    for (size_t row = 0; row < 3; row++) {
        r[row][3] = -(r[row][0] * m[0][3] + r[row][1] * m[1][3] + r[row][2] * m[2][3]);
    }
    return inverse;
}

Affine BuildLocalMatrix(const WolfAssets::BoneFrame& frame) {
    constexpr float kRadiansPerDegree = std::numbers::pi_v<float> / 180.0f;
    float sx = std::sin(frame.rx * kRadiansPerDegree);
    float cx = std::cos(frame.rx * kRadiansPerDegree);
    float sy = std::sin(frame.ry * kRadiansPerDegree);
    float cy = std::cos(frame.ry * kRadiansPerDegree);
    float sz = std::sin(frame.rz * kRadiansPerDegree);
    float cz = std::cos(frame.rz * kRadiansPerDegree);
    Affine local{};
    auto& m = local.rows;
    m[0] = { cz * cy * frame.sx, (sx * cz * sy - cx * sz) * frame.sy, (cx * cz * sy + sx * sz) * frame.sz, frame.tx };
    m[1] = { sz * cy * frame.sx, (sx * sz * sy + cx * cz) * frame.sy, (cx * sz * sy - sx * cz) * frame.sz, frame.ty };
    m[2] = { -sy * frame.sx, cy * sx * frame.sy, cy * cx * frame.sz, frame.tz };
    return local;
}

Affine BuildJ3dLocalMatrix(const WolfAssets::BoneFrame& frame, const WolfAssets::BoneFrame* compensatedParent) {
    Affine local = BuildLocalMatrix(frame);
    if (compensatedParent == nullptr) {
        return local;
    }
    std::array<float, 3> parentScale = { compensatedParent->sx, compensatedParent->sy, compensatedParent->sz };
    for (size_t row = 0; row < 3; row++) {
        float inverse = std::abs(parentScale[row]) > 1e-6f ? 1.0f / parentScale[row] : 1.0f;
        for (size_t column = 0; column < 3; column++) {
            local.rows[row][column] *= inverse;
        }
    }
    return local;
}

} // namespace J3dMath

namespace J3dModel {

namespace {

using J3dFile::Reader;

enum GxAttribute : uint32_t {
    kAttributeMatrixIndex = 0,
    kAttributeTexture7MatrixIndex = 8,
    kAttributePosition = 9,
    kAttributeNormal = 10,
    kAttributeColor0 = 11,
    kAttributeTexture0 = 13,
    kAttributeTexture7 = 20,
    kAttributeEnd = 0xFF,
};

enum GxInputType : uint32_t { kInputNone = 0, kInputDirect = 1, kInputIndex8 = 2, kInputIndex16 = 3 };

enum GxComponentType : uint32_t { kTypeU8 = 0, kTypeS8 = 1, kTypeU16 = 2, kTypeS16 = 3, kTypeF32 = 4 };

enum GxColorType : uint32_t { kRgb565 = 0, kRgb8 = 1, kRgbx8 = 2, kRgba4 = 3, kRgba6 = 4, kRgba8 = 5 };

enum HierarchyNode : uint16_t {
    kNodeEnd = 0x00,
    kNodeBeginChildren = 0x01,
    kNodeEndChildren = 0x02,
    kNodeJoint = 0x10,
    kNodeMaterial = 0x11,
    kNodeShape = 0x12,
};

constexpr uint32_t kMayaMatrixCalc = 2;
constexpr uint8_t kShapeMultiMatrix = 3;
constexpr uint16_t kNoMatrix = 0xFFFF;
constexpr size_t kMatrixSlots = 10;
constexpr size_t kMaxInfluences = 4;
constexpr size_t kTexMatrixSlots = 10;
constexpr size_t kTexMatrixEntrySize = 0x64;
// J3DTexMtxInfo::mInfo: the high bit selects J3DGetTextureMtxMaya.
constexpr uint8_t kMayaTexMatrix = 0x80;
constexpr float kDegreesPerAngleUnit = 180.0f / 32768.0f;
constexpr size_t kTevStageEntrySize = 20;
constexpr uint8_t kTexGenFromNormal = 1;
constexpr uint8_t kFirstTexGenMatrix = 30;
constexpr uint8_t kTexMatrixModeMask = 0x3F;
constexpr uint8_t kTexMatrixEnvmapOld = 6;
constexpr uint8_t kTevScale4 = 2;
constexpr uint8_t kFirstKonstSelect = 0x0C;

// GX_CC_* colour inputs a TEV stage combines as lerp(a, b, c) + d.
enum TevColorInput : uint8_t {
    kTevPrevious = 0x0,
    kTevC1 = 0x4,
    kTevC2 = 0x6,
    kTevTexture = 0x8,
    kTevKonst = 0xE,
    kTevZero = 0xF,
};

struct TevStage {
    std::array<uint8_t, 4> color;
    uint8_t scale;
    uint8_t texCoord;
    uint8_t konstSelect;
};

using J3dMath::Affine;

struct Vec3 {
    float x;
    float y;
    float z;
};

struct Influence {
    uint16_t joint;
    float weight;
};

struct DrawMatrix {
    bool isEnvelope;
    uint16_t index;
};

struct VertexArray {
    bool isPresent;
    uint32_t componentCount;
    uint32_t componentType;
    uint8_t fraction;
    size_t offset;
    size_t length;
};

struct VertexAttribute {
    uint32_t attribute;
    uint32_t inputType;
};

struct RawVertex {
    uint8_t matrixSlot;
    std::array<uint32_t, 4> arrayIndex;
};

Vec3 TransformDirection(const Affine& matrix, const Vec3& v) {
    const auto& m = matrix.rows;
    return { m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
             m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z };
}

Vec3 TransformPoint(const Affine& matrix, const Vec3& v) {
    Vec3 turned = TransformDirection(matrix, v);
    return { turned.x + matrix.rows[0][3], turned.y + matrix.rows[1][3], turned.z + matrix.rows[2][3] };
}

void StoreAsMtxF(const Affine& matrix, float* out) {
    for (size_t column = 0; column < 4; column++) {
        for (size_t row = 0; row < 3; row++) {
            out[column * 4 + row] = matrix.rows[row][column];
        }
        out[column * 4 + 3] = column == 3 ? 1.0f : 0.0f;
    }
}

uint32_t GetComponentSize(uint32_t componentType) {
    switch (componentType) {
        case kTypeU8:
        case kTypeS8:
            return 1;
        case kTypeU16:
        case kTypeS16:
            return 2;
        case kTypeF32:
            return 4;
        default:
            return 0;
    }
}

uint32_t GetColorSize(uint32_t colorType) {
    switch (colorType) {
        case kRgb565:
        case kRgba4:
            return 2;
        case kRgb8:
        case kRgba6:
            return 3;
        case kRgbx8:
        case kRgba8:
            return 4;
        default:
            return 0;
    }
}

uint32_t GetComponentCount(uint32_t attribute, uint32_t countKind) {
    if (attribute == kAttributePosition) {
        return countKind == 0 ? 2 : 3;
    }
    if (attribute == kAttributeNormal) {
        return countKind == 0 ? 3 : 9;
    }
    return countKind == 0 ? 1 : 2;
}

size_t GetArraySlot(uint32_t attribute) {
    switch (attribute) {
        case kAttributePosition:
            return 0;
        case kAttributeNormal:
            return 1;
        case kAttributeColor0:
            return 2;
        case kAttributeTexture0:
            return 3;
        default:
            return 4;
    }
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

bool IsAlphaCompareAlwaysPassing(uint8_t compare0, uint8_t operation, uint8_t compare1) {
    constexpr uint8_t kAlways = 7;
    constexpr uint8_t kAnd = 0;
    constexpr uint8_t kOr = 1;
    if (operation == kAnd) {
        return compare0 == kAlways && compare1 == kAlways;
    }
    if (operation == kOr) {
        return compare0 == kAlways || compare1 == kAlways;
    }
    return false;
}

uint8_t ExpandBits(uint32_t value, int bits) {
    uint32_t maximum = (1u << bits) - 1;
    return static_cast<uint8_t>((value & maximum) * 255 / maximum);
}

void AppendTriangle(std::vector<std::array<size_t, 3>>& triangles, size_t a, size_t b, size_t c) {
    triangles.push_back({ a, b, c });
}

// GX primitives, in GX's clockwise front-face winding.
bool ListPrimitiveTriangles(uint8_t primitive, size_t count, std::vector<std::array<size_t, 3>>& triangles) {
    switch (primitive) {
        case 0x80:
            for (size_t i = 0; i + 3 < count; i += 4) {
                AppendTriangle(triangles, i, i + 1, i + 2);
                AppendTriangle(triangles, i, i + 2, i + 3);
            }
            return true;
        case 0x90:
            for (size_t i = 0; i + 2 < count; i += 3) {
                AppendTriangle(triangles, i, i + 1, i + 2);
            }
            return true;
        case 0x98:
            for (size_t i = 0; i + 2 < count; i++) {
                if (i % 2 == 0) {
                    AppendTriangle(triangles, i, i + 1, i + 2);
                } else {
                    AppendTriangle(triangles, i + 1, i, i + 2);
                }
            }
            return true;
        case 0xA0:
            for (size_t i = 1; i + 1 < count; i++) {
                AppendTriangle(triangles, 0, i, i + 1);
            }
            return true;
        case 0xA8:
        case 0xB0:
        case 0xB8:
            return true;
        default:
            return false;
    }
}

class ModelReader {
  public:
    ModelReader(const Reader& file, WolfAssets::Model& out, ScaleCompensation& compensation)
        : mFile(file), mOut(out), mCompensation(compensation) {
    }

    bool Run(std::string& error);

  private:
    bool Fail(std::string message);
    size_t GetTable(size_t block, size_t field) const;
    bool LocateBlocks();
    bool ReadJoints();
    bool ReadHierarchy();
    bool ComputeBindPose();
    bool ReadEnvelopes();
    bool ReadDrawMatrices();
    bool ReadVertexArrays();
    bool ReadTextures();
    bool ReadMaterials();
    uint8_t FindBaseTextureMap(size_t init, size_t tevOrders);
    WolfAssets::EnvLerpTev ReadEnvLerpTev(size_t init) const;
    int32_t GetStageTexture(size_t init, size_t stage) const;
    bool ReadShapes();
    bool ReadShape(uint16_t shapeNumber);
    bool ReadDisplayList(size_t offset, size_t size, const std::array<uint16_t, kMatrixSlots>& matrices,
                         WolfAssets::Batch& batch);
    bool ReadRawVertex(size_t& cursor, RawVertex& raw);
    bool BuildVertex(const RawVertex& raw, uint16_t drawIndex, WolfAssets::Vertex& out);
    float ReadComponent(const VertexArray& array, uint32_t element, uint32_t component);
    void ReadColor(uint32_t element, uint8_t* out);
    void AssignEnvelopeWeights(const std::vector<Influence>& influences, WolfAssets::Vertex& out) const;

    const Reader& mFile;
    WolfAssets::Model& mOut;
    ScaleCompensation& mCompensation;
    std::string mError;
    size_t mInformation = 0;
    size_t mVertices = 0;
    size_t mEnvelopeBlock = 0;
    size_t mDrawBlock = 0;
    size_t mJointBlock = 0;
    size_t mShapeBlock = 0;
    size_t mMaterialBlock = 0;
    size_t mTextureBlock = 0;
    std::vector<WolfAssets::BoneFrame> mRests;
    std::vector<Affine> mBindWorld;
    std::vector<std::vector<Influence>> mEnvelopes;
    std::vector<DrawMatrix> mDrawMatrices;
    std::array<VertexArray, 4> mArrays{};
    std::vector<int32_t> mTextureByTex1;
    std::vector<int32_t> mShapeMaterial;
    std::vector<VertexAttribute> mAttributes;
};

bool ModelReader::Fail(std::string message) {
    mError = std::move(message);
    return false;
}

size_t ModelReader::GetTable(size_t block, size_t field) const {
    uint32_t offset = mFile.ReadU32(block + field);
    return offset == 0 ? 0 : block + offset;
}

bool ModelReader::Run(std::string& error) {
    mOut = {};
    bool isRead = LocateBlocks() && ReadJoints() && ReadHierarchy() && ComputeBindPose() && ReadEnvelopes() &&
                  ReadDrawMatrices() && ReadVertexArrays() && ReadTextures() && ReadMaterials() && ReadShapes();
    if (isRead && mFile.HasFailed()) {
        isRead = Fail("a table points outside the file");
    }
    if (!isRead) {
        error = "BMD: " + mError;
    }
    return isRead;
}

bool ModelReader::LocateBlocks() {
    mInformation = J3dFile::FindBlock(mFile, "INF1");
    mVertices = J3dFile::FindBlock(mFile, "VTX1");
    mEnvelopeBlock = J3dFile::FindBlock(mFile, "EVP1");
    mDrawBlock = J3dFile::FindBlock(mFile, "DRW1");
    mJointBlock = J3dFile::FindBlock(mFile, "JNT1");
    mShapeBlock = J3dFile::FindBlock(mFile, "SHP1");
    mMaterialBlock = J3dFile::FindBlock(mFile, "MAT3");
    mTextureBlock = J3dFile::FindBlock(mFile, "TEX1");
    if (mInformation == 0 || mVertices == 0 || mDrawBlock == 0 || mJointBlock == 0 || mShapeBlock == 0 ||
        mMaterialBlock == 0) {
        return Fail("missing INF1, VTX1, DRW1, JNT1, SHP1 or MAT3 block");
    }
    return true;
}

bool ModelReader::ReadJoints() {
    uint16_t count = mFile.ReadU16(mJointBlock + 8);
    size_t initData = GetTable(mJointBlock, 0x0C);
    size_t indexTable = GetTable(mJointBlock, 0x10);
    size_t names = GetTable(mJointBlock, 0x14);
    if (count == 0 || count > 255) {
        return Fail("joint count " + std::to_string(count) + " does not fit the wolf's 8-bit bone indices");
    }
    bool isMaya = (mFile.ReadU16(mInformation + 8) & 0xF) == kMayaMatrixCalc;
    mOut.joints.resize(count);
    mRests.resize(count);
    mCompensation.assign(count, false);

    for (uint16_t joint = 0; joint < count; joint++) {
        size_t entry = initData + mFile.ReadU16(indexTable + joint * 2) * 0x40;
        WolfAssets::BoneFrame& rest = mRests[joint];
        rest.sx = mFile.ReadF32(entry + 0x04);
        rest.sy = mFile.ReadF32(entry + 0x08);
        rest.sz = mFile.ReadF32(entry + 0x0C);
        rest.rx = mFile.ReadS16(entry + 0x10) * kDegreesPerAngleUnit;
        rest.ry = mFile.ReadS16(entry + 0x12) * kDegreesPerAngleUnit;
        rest.rz = mFile.ReadS16(entry + 0x14) * kDegreesPerAngleUnit;
        rest.tx = mFile.ReadF32(entry + 0x18);
        rest.ty = mFile.ReadF32(entry + 0x1C);
        rest.tz = mFile.ReadF32(entry + 0x20);
        mCompensation[joint] = isMaya && mFile.ReadU8(entry + 2) == 1;
        if (names != 0) {
            mOut.joints[joint].name = mFile.ReadString(names + mFile.ReadU16(names + 4 + joint * 4 + 2));
        }
        mOut.joints[joint].parent = -1;
    }
    return true;
}

bool ModelReader::ReadHierarchy() {
    size_t node = GetTable(mInformation, 0x14);
    std::vector<int16_t> openJoints;
    int16_t lastJoint = -1;
    int32_t material = -1;
    mShapeMaterial.assign(mFile.ReadU16(mShapeBlock + 8), -1);

    for (; !mFile.HasFailed(); node += 4) {
        uint16_t type = mFile.ReadU16(node);
        uint16_t value = mFile.ReadU16(node + 2);
        switch (type) {
            case kNodeEnd:
                return true;
            case kNodeBeginChildren:
                openJoints.push_back(lastJoint);
                break;
            case kNodeEndChildren:
                if (openJoints.empty()) {
                    return Fail("unbalanced INF1 hierarchy");
                }
                lastJoint = openJoints.back();
                openJoints.pop_back();
                break;
            case kNodeJoint:
                if (value >= mOut.joints.size()) {
                    return Fail("INF1 names a joint JNT1 does not have");
                }
                mOut.joints[value].parent = openJoints.empty() ? -1 : openJoints.back();
                lastJoint = static_cast<int16_t>(value);
                break;
            case kNodeMaterial:
                material = value;
                break;
            case kNodeShape:
                if (value < mShapeMaterial.size()) {
                    mShapeMaterial[value] = material;
                }
                break;
            default:
                return Fail("unknown INF1 node type " + std::to_string(type));
        }
    }
    return Fail("INF1 hierarchy runs past the file");
}

bool ModelReader::ComputeBindPose() {
    std::vector<uint16_t> order = ListJointsParentFirst(mOut.joints);
    if (order.size() != mOut.joints.size()) {
        return Fail("the joint hierarchy has a cycle");
    }
    mBindWorld.assign(order.size(), J3dMath::MakeIdentity());
    for (uint16_t joint : order) {
        int16_t parent = mOut.joints[joint].parent;
        const WolfAssets::BoneFrame* compensated = parent >= 0 && mCompensation[joint] ? &mRests[parent] : nullptr;
        Affine local = J3dMath::BuildJ3dLocalMatrix(mRests[joint], compensated);
        mBindWorld[joint] = parent >= 0 ? J3dMath::Multiply(mBindWorld[parent], local) : local;
        StoreAsMtxF(J3dMath::Invert(mBindWorld[joint]), mOut.joints[joint].inverseBind);
    }
    return true;
}

bool ModelReader::ReadEnvelopes() {
    if (mEnvelopeBlock == 0) {
        return true;
    }
    uint16_t count = mFile.ReadU16(mEnvelopeBlock + 8);
    size_t mixCounts = GetTable(mEnvelopeBlock, 0x0C);
    size_t joints = GetTable(mEnvelopeBlock, 0x10);
    size_t weights = GetTable(mEnvelopeBlock, 0x14);
    size_t next = 0;
    mEnvelopes.resize(count);

    for (uint16_t envelope = 0; envelope < count; envelope++) {
        uint8_t mixCount = mFile.ReadU8(mixCounts + envelope);
        for (uint8_t i = 0; i < mixCount; i++, next++) {
            uint16_t joint = mFile.ReadU16(joints + next * 2);
            if (joint >= mOut.joints.size()) {
                return Fail("EVP1 names a joint JNT1 does not have");
            }
            mEnvelopes[envelope].push_back({ joint, mFile.ReadF32(weights + next * 4) });
        }
    }
    return true;
}

bool ModelReader::ReadDrawMatrices() {
    uint16_t count = mFile.ReadU16(mDrawBlock + 8);
    size_t flags = GetTable(mDrawBlock, 0x0C);
    size_t indices = GetTable(mDrawBlock, 0x10);
    mDrawMatrices.resize(count);
    for (uint16_t i = 0; i < count; i++) {
        DrawMatrix& matrix = mDrawMatrices[i];
        matrix.isEnvelope = mFile.ReadU8(flags + i) == 1;
        matrix.index = mFile.ReadU16(indices + i * 2);
        size_t limit = matrix.isEnvelope ? mEnvelopes.size() : mOut.joints.size();
        if (matrix.index >= limit) {
            return Fail("DRW1 entry " + std::to_string(i) + " points past its table");
        }
    }
    return true;
}

bool ModelReader::ReadVertexArrays() {
    constexpr std::array<size_t, 4> kArrayField = { 0, 1, 3, 5 };
    size_t blockSize = mFile.ReadU32(mVertices + 4);
    std::array<uint32_t, 13> offsets{};
    for (size_t i = 0; i < offsets.size(); i++) {
        offsets[i] = mFile.ReadU32(mVertices + 0x0C + i * 4);
    }

    for (size_t format = GetTable(mVertices, 0x08); !mFile.HasFailed(); format += 16) {
        uint32_t attribute = mFile.ReadU32(format);
        if (attribute == kAttributeEnd) {
            return true;
        }
        size_t slot = GetArraySlot(attribute);
        if (slot >= mArrays.size()) {
            continue;
        }
        uint32_t start = offsets[kArrayField[slot]];
        uint32_t end = static_cast<uint32_t>(blockSize);
        for (uint32_t other : offsets) {
            if (other > start && other < end) {
                end = other;
            }
        }
        VertexArray& array = mArrays[slot];
        array.isPresent = start != 0;
        array.componentCount = GetComponentCount(attribute, mFile.ReadU32(format + 4));
        array.componentType = mFile.ReadU32(format + 8);
        array.fraction = mFile.ReadU8(format + 12);
        array.offset = mVertices + start;
        array.length = end - start;
    }
    return Fail("VTX1 format list runs past the file");
}

bool ModelReader::ReadTextures() {
    if (mTextureBlock == 0) {
        return true;
    }
    uint16_t count = mFile.ReadU16(mTextureBlock + 8);
    size_t headers = GetTable(mTextureBlock, 0x0C);
    std::map<std::string, int32_t> textureByKey;

    for (uint16_t i = 0; i < count; i++) {
        size_t header = headers + i * 0x20;
        GxTexture::Image image{};
        image.format = static_cast<GxTexture::Format>(mFile.ReadU8(header));
        image.width = mFile.ReadU16(header + 2);
        image.height = mFile.ReadU16(header + 4);
        uint32_t size = GxTexture::GetBaseLevelSize(image.format, image.width, image.height);
        image.data = mFile.GetSlice(header + mFile.ReadU32(header + 0x1C), size);
        if (GxTexture::IsPaletteFormat(image.format)) {
            image.palette.format = static_cast<GxTexture::PaletteFormat>(mFile.ReadU8(header + 9));
            image.palette.entries =
                mFile.GetSlice(header + mFile.ReadU32(header + 0x0C), mFile.ReadU16(header + 0x0A) * 2u);
        }

        std::string key = GxTexture::MakeReplacementKey(image);
        auto known = textureByKey.find(key);
        if (known != textureByKey.end()) {
            mTextureByTex1.push_back(known->second);
            continue;
        }
        WolfAssets::Texture texture{};
        texture.key = key;
        texture.width = image.width;
        texture.height = image.height;
        texture.wrapS = ConvertWrap(mFile.ReadU8(header + 6));
        texture.wrapT = ConvertWrap(mFile.ReadU8(header + 7));
        std::string error;
        if (!GxTexture::Decode(image, texture.rgba8, error)) {
            return Fail("texture " + std::to_string(i) + ": " + error);
        }
        int32_t index = static_cast<int32_t>(mOut.textures.size());
        textureByKey.emplace(key, index);
        mTextureByTex1.push_back(index);
        mOut.textures.push_back(std::move(texture));
    }
    return true;
}

int32_t ModelReader::GetStageTexture(size_t init, size_t stage) const {
    const uint16_t order = mFile.ReadU16(init + 0xBC + stage * 2);
    const uint8_t map = order == 0xFFFF ? 0xFF : mFile.ReadU8(GetTable(mMaterialBlock, 0x4C) + order * 4 + 1);
    const uint16_t slot = map < 8 ? mFile.ReadU16(init + 0x84 + map * 2) : 0xFFFF;
    if (slot == 0xFFFF) {
        return -1;
    }
    const uint16_t tex1 = mFile.ReadU16(GetTable(mMaterialBlock, 0x48) + slot * 2);
    return tex1 < mTextureByTex1.size() ? mTextureByTex1[tex1] : -1;
}

// Recognises md_hair's stages: TEXC, then x4 by a normal-addressed sphere map, then lerp(C1, K1, CPREV), and
// md_hair_hand's extra lerp(C2, K2, glow) + CPREV.
WolfAssets::EnvLerpTev ModelReader::ReadEnvLerpTev(size_t init) const {
    WolfAssets::EnvLerpTev out{};
    out.envTexture = -1;
    out.glowTexture = -1;
    const size_t stageCount = mFile.ReadU8(GetTable(mMaterialBlock, 0x58) + mFile.ReadU8(init + 4));
    if (stageCount < 3 || stageCount > 4) {
        return out;
    }
    std::array<TevStage, 4> stages{};
    for (size_t i = 0; i < stageCount; i++) {
        const size_t entry = GetTable(mMaterialBlock, 0x5C) + mFile.ReadU16(init + 0xE4 + i * 2) * kTevStageEntrySize;
        for (size_t input = 0; input < 4; input++) {
            stages[i].color[input] = mFile.ReadU8(entry + 1 + input);
        }
        stages[i].scale = mFile.ReadU8(entry + 7);
        const uint16_t order = mFile.ReadU16(init + 0xBC + i * 2);
        stages[i].texCoord = order == 0xFFFF ? 0xFF : mFile.ReadU8(GetTable(mMaterialBlock, 0x4C) + order * 4);
        stages[i].konstSelect = mFile.ReadU8(init + 0x9C + i);
    }
    const bool isEnvStage =
        stages[1].color == std::array<uint8_t, 4>{ kTevZero, kTevPrevious, kTevTexture, kTevZero } &&
        stages[1].scale == kTevScale4;
    const bool isLerpStage = stages[2].color == std::array<uint8_t, 4>{ kTevC1, kTevKonst, kTevPrevious, kTevZero };
    const bool hasGlowStage =
        stageCount == 4 && stages[3].color == std::array<uint8_t, 4>{ kTevC2, kTevKonst, kTevTexture, kTevPrevious };
    if (!isEnvStage || !isLerpStage || (stageCount == 4 && !hasGlowStage) || stages[1].texCoord >= 8) {
        return out;
    }
    const uint16_t texGen = mFile.ReadU16(init + 0x28 + stages[1].texCoord * 2);
    const size_t texGenEntry = GetTable(mMaterialBlock, 0x38) + texGen * 4;
    const uint8_t matrix = mFile.ReadU8(texGenEntry + 2);
    if (texGen == 0xFFFF || mFile.ReadU8(texGenEntry + 1) != kTexGenFromNormal || matrix < kFirstTexGenMatrix) {
        return out;
    }
    const uint16_t texMatrix = mFile.ReadU16(init + 0x48 + (matrix - kFirstTexGenMatrix) / 3 * 2);
    const size_t texMatrixEntry = GetTable(mMaterialBlock, 0x40) + texMatrix * kTexMatrixEntrySize;
    if (texMatrix == 0xFFFF || (mFile.ReadU8(texMatrixEntry + 1) & kTexMatrixModeMask) != kTexMatrixEnvmapOld) {
        return out;
    }
    auto readKonst = [&](uint8_t select, uint8_t* color) {
        const uint16_t konst = mFile.ReadU16(init + 0x94 + (select - kFirstKonstSelect) * 2);
        for (size_t channel = 0; channel < 4; channel++) {
            color[channel] =
                konst == 0xFFFF ? 0xFF : mFile.ReadU8(GetTable(mMaterialBlock, 0x54) + konst * 4 + channel);
        }
    };
    const uint16_t low = mFile.ReadU16(init + 0xDC + 1 * 2);
    for (size_t channel = 0; channel < 4; channel++) {
        const int16_t value = low == 0xFFFF ? 0 : mFile.ReadS16(GetTable(mMaterialBlock, 0x50) + low * 8 + channel * 2);
        out.low[channel] = static_cast<uint8_t>(std::clamp<int16_t>(value, 0, 255));
    }
    readKonst(stages[2].konstSelect, out.high);
    if (hasGlowStage) {
        readKonst(stages[3].konstSelect, out.glow);
        out.glowTexture = GetStageTexture(init, 3);
    }
    out.envTexture = GetStageTexture(init, 1);
    out.envScale = mFile.ReadF32(texMatrixEntry + 0x10);
    out.isUsed = out.envTexture >= 0 && (!hasGlowStage || out.glowTexture >= 0);
    return out;
}

// The base texture is the first TEV stage's that samples the mesh UVs (texcoord 0): the wolf's eyeball starts with
// a generated-coordinate highlight mask, and its iris texture comes in a later stage.
uint8_t ModelReader::FindBaseTextureMap(size_t init, size_t tevOrders) {
    const size_t stageCount = mFile.ReadU8(GetTable(mMaterialBlock, 0x58) + mFile.ReadU8(init + 4));
    uint8_t firstMap = 0xFF;
    for (size_t stage = 0; stage < stageCount && stage < 16; stage++) {
        const uint16_t order = mFile.ReadU16(init + 0xBC + stage * 2);
        if (order == 0xFFFF) {
            continue;
        }
        const uint8_t texCoord = mFile.ReadU8(tevOrders + order * 4);
        const uint8_t map = mFile.ReadU8(tevOrders + order * 4 + 1);
        if (stage == 0) {
            firstMap = map;
        }
        if (texCoord == 0 && map < 8) {
            return map;
        }
    }
    return firstMap;
}

bool ModelReader::ReadMaterials() {
    constexpr uint32_t kCullNone = 0;
    constexpr uint8_t kBlendModeBlend = 1;
    constexpr uint8_t kBlendFactorZero = 0;
    uint16_t count = mFile.ReadU16(mMaterialBlock + 8);
    size_t initData = GetTable(mMaterialBlock, 0x0C);
    size_t ids = GetTable(mMaterialBlock, 0x10);
    size_t cullModes = GetTable(mMaterialBlock, 0x1C);
    size_t colors = GetTable(mMaterialBlock, 0x20);
    size_t textureNumbers = GetTable(mMaterialBlock, 0x48);
    size_t tevOrders = GetTable(mMaterialBlock, 0x4C);
    size_t alphaCompares = GetTable(mMaterialBlock, 0x6C);
    size_t blends = GetTable(mMaterialBlock, 0x70);
    size_t names = GetTable(mMaterialBlock, 0x14);
    size_t texMatrices = GetTable(mMaterialBlock, 0x40);
    mOut.materials.resize(count);
    mOut.textureByTex1 = mTextureByTex1;

    for (uint16_t number = 0; number < count; number++) {
        size_t init = initData + mFile.ReadU16(ids + number * 2) * 0x14C;
        WolfAssets::Material& material = mOut.materials[number];
        material.name = number < mFile.ReadU16(names) ? mFile.ReadString(names + mFile.ReadU16(names + 6 + number * 4))
                                                      : std::string();
        material.mayaTexMatrixSlots = 0;
        for (size_t slot = 0; slot < kTexMatrixSlots; slot++) {
            uint16_t texMatrix = mFile.ReadU16(init + 0x48 + slot * 2);
            if (texMatrix != 0xFFFF &&
                (mFile.ReadU8(texMatrices + texMatrix * kTexMatrixEntrySize + 1) & kMayaTexMatrix)) {
                material.mayaTexMatrixSlots |= static_cast<uint16_t>(1u << slot);
            }
        }
        material.isDoubleSided = mFile.ReadU32(cullModes + mFile.ReadU8(init + 1) * 4) == kCullNone;

        uint16_t colorIndex = mFile.ReadU16(init + 0x08);
        for (size_t channel = 0; channel < 4; channel++) {
            material.color[channel] = colorIndex == 0xFFFF ? 0xFF : mFile.ReadU8(colors + colorIndex * 4 + channel);
        }

        material.texture = -1;
        uint8_t textureMap = FindBaseTextureMap(init, tevOrders);
        uint16_t textureSlot = textureMap < 8 ? mFile.ReadU16(init + 0x84 + textureMap * 2) : 0xFFFF;
        if (textureSlot != 0xFFFF) {
            uint16_t tex1 = mFile.ReadU16(textureNumbers + textureSlot * 2);
            material.texture = tex1 < mTextureByTex1.size() ? mTextureByTex1[tex1] : -1;
        }

        size_t alpha = alphaCompares + mFile.ReadU16(init + 0x146) * 8;
        material.isAlphaTested =
            !IsAlphaCompareAlwaysPassing(mFile.ReadU8(alpha), mFile.ReadU8(alpha + 2), mFile.ReadU8(alpha + 3));
        size_t blend = blends + mFile.ReadU16(init + 0x148) * 4;
        material.isTranslucent = mFile.ReadU8(blend) == kBlendModeBlend && mFile.ReadU8(blend + 2) != kBlendFactorZero;
        material.envLerp = ReadEnvLerpTev(init);
    }
    return true;
}

bool ModelReader::ReadShapes() {
    uint16_t count = mFile.ReadU16(mShapeBlock + 8);
    for (uint16_t shape = 0; shape < count; shape++) {
        if (!ReadShape(shape)) {
            return false;
        }
    }
    return true;
}

bool ModelReader::ReadShape(uint16_t shapeNumber) {
    size_t init = GetTable(mShapeBlock, 0x0C) + mFile.ReadU16(GetTable(mShapeBlock, 0x10) + shapeNumber * 2) * 0x28;
    bool isMultiMatrix = mFile.ReadU8(init) == kShapeMultiMatrix;
    uint16_t groupCount = mFile.ReadU16(init + 2);
    size_t matrixGroups = GetTable(mShapeBlock, 0x24) + mFile.ReadU16(init + 6) * 8;
    size_t drawGroups = GetTable(mShapeBlock, 0x28) + mFile.ReadU16(init + 8) * 8;
    size_t matrixTable = GetTable(mShapeBlock, 0x1C);
    size_t displayLists = GetTable(mShapeBlock, 0x20);
    if (mShapeMaterial[shapeNumber] < 0) {
        return Fail("shape " + std::to_string(shapeNumber) + " has no material in INF1");
    }

    mAttributes.clear();
    for (size_t entry = GetTable(mShapeBlock, 0x18) + mFile.ReadU16(init + 4); !mFile.HasFailed(); entry += 8) {
        uint32_t attribute = mFile.ReadU32(entry);
        if (attribute == kAttributeEnd) {
            break;
        }
        mAttributes.push_back({ attribute, mFile.ReadU32(entry + 4) });
    }

    WolfAssets::Batch batch{};
    batch.material = static_cast<uint32_t>(mShapeMaterial[shapeNumber]);
    std::array<uint16_t, kMatrixSlots> matrices{};
    matrices.fill(kNoMatrix);
    for (uint16_t group = 0; group < groupCount; group++) {
        size_t matrixGroup = matrixGroups + group * 8;
        if (!isMultiMatrix) {
            matrices[0] = mFile.ReadU16(matrixGroup);
        }
        uint16_t used = mFile.ReadU16(matrixGroup + 2);
        uint32_t first = mFile.ReadU32(matrixGroup + 4);
        for (uint16_t slot = 0; isMultiMatrix && slot < used && slot < kMatrixSlots; slot++) {
            uint16_t drawIndex = mFile.ReadU16(matrixTable + (first + slot) * 2);
            if (drawIndex != kNoMatrix) {
                matrices[slot] = drawIndex;
            }
        }
        size_t drawGroup = drawGroups + group * 8;
        if (!ReadDisplayList(displayLists + mFile.ReadU32(drawGroup + 4), mFile.ReadU32(drawGroup), matrices, batch)) {
            return false;
        }
    }
    mOut.batches.push_back(std::move(batch));
    return true;
}

bool ModelReader::ReadRawVertex(size_t& cursor, RawVertex& raw) {
    raw = {};
    for (const VertexAttribute& attribute : mAttributes) {
        uint32_t value = 0;
        switch (attribute.inputType) {
            case kInputNone:
                continue;
            case kInputDirect:
                if (attribute.attribute > kAttributeTexture7MatrixIndex) {
                    return Fail("direct vertex data is not supported");
                }
                value = mFile.ReadU8(cursor++);
                break;
            case kInputIndex8:
                value = mFile.ReadU8(cursor++);
                break;
            case kInputIndex16:
                value = mFile.ReadU16(cursor);
                cursor += 2;
                break;
            default:
                return Fail("unknown vertex input type " + std::to_string(attribute.inputType));
        }
        if (attribute.attribute == kAttributeMatrixIndex) {
            raw.matrixSlot = static_cast<uint8_t>(value / 3);
        }
        size_t slot = GetArraySlot(attribute.attribute);
        if (slot < raw.arrayIndex.size()) {
            raw.arrayIndex[slot] = value;
        }
    }
    return true;
}

bool ModelReader::ReadDisplayList(size_t offset, size_t size, const std::array<uint16_t, kMatrixSlots>& matrices,
                                  WolfAssets::Batch& batch) {
    size_t cursor = offset;
    size_t end = offset + size;
    while (cursor < end && !mFile.HasFailed()) {
        uint8_t command = mFile.ReadU8(cursor++);
        if (command == 0) {
            continue;
        }
        uint16_t count = mFile.ReadU16(cursor);
        cursor += 2;
        std::vector<std::array<size_t, 3>> triangles;
        if (!ListPrimitiveTriangles(command & 0xF8, count, triangles)) {
            break;
        }
        std::vector<RawVertex> raws(count);
        std::vector<WolfAssets::Vertex> vertices(count);
        for (uint16_t i = 0; i < count; i++) {
            if (!ReadRawVertex(cursor, raws[i])) {
                return false;
            }
            uint8_t slot = raws[i].matrixSlot;
            uint16_t drawIndex = slot < kMatrixSlots ? matrices[slot] : kNoMatrix;
            if (!BuildVertex(raws[i], drawIndex, vertices[i])) {
                return false;
            }
        }
        for (const auto& triangle : triangles) {
            uint32_t a = raws[triangle[0]].arrayIndex[0];
            uint32_t b = raws[triangle[1]].arrayIndex[0];
            uint32_t c = raws[triangle[2]].arrayIndex[0];
            if (a == b || b == c || a == c) {
                continue;
            }
            batch.triangles.push_back(vertices[triangle[0]]);
            batch.triangles.push_back(vertices[triangle[2]]);
            batch.triangles.push_back(vertices[triangle[1]]);
        }
    }
    return !mFile.HasFailed() || Fail("display list runs past the file");
}

float ModelReader::ReadComponent(const VertexArray& array, uint32_t element, uint32_t component) {
    uint32_t componentSize = GetComponentSize(array.componentType);
    size_t local = (size_t{ element } * array.componentCount + component) * componentSize;
    if (componentSize == 0 || local + componentSize > array.length) {
        Fail("vertex index points past its array");
        return 0.0f;
    }
    size_t at = array.offset + local;
    float unit = 1.0f / static_cast<float>(1u << array.fraction);
    switch (array.componentType) {
        case kTypeU8:
            return mFile.ReadU8(at) * unit;
        case kTypeS8:
            return static_cast<int8_t>(mFile.ReadU8(at)) * unit;
        case kTypeU16:
            return mFile.ReadU16(at) * unit;
        case kTypeS16:
            return mFile.ReadS16(at) * unit;
        default:
            return mFile.ReadF32(at);
    }
}

void ModelReader::ReadColor(uint32_t element, uint8_t* out) {
    const VertexArray& array = mArrays[2];
    uint32_t size = GetColorSize(array.componentType);
    size_t at = array.offset + size_t{ element } * size;
    if (size == 0 || size_t{ element + 1 } * size > array.length) {
        Fail("color index points past its array");
        return;
    }
    uint32_t packed = 0;
    for (uint32_t i = 0; i < size; i++) {
        packed = (packed << 8) | mFile.ReadU8(at + i);
    }
    switch (array.componentType) {
        case kRgb565:
            out[0] = ExpandBits(packed >> 11, 5);
            out[1] = ExpandBits(packed >> 5, 6);
            out[2] = ExpandBits(packed, 5);
            out[3] = 0xFF;
            return;
        case kRgba4:
            for (int channel = 0; channel < 4; channel++) {
                out[channel] = ExpandBits(packed >> (12 - channel * 4), 4);
            }
            return;
        case kRgba6:
            for (int channel = 0; channel < 4; channel++) {
                out[channel] = ExpandBits(packed >> (18 - channel * 6), 6);
            }
            return;
        case kRgba8:
            for (int channel = 0; channel < 4; channel++) {
                out[channel] = static_cast<uint8_t>(packed >> (24 - channel * 8));
            }
            return;
        default:
            out[0] = static_cast<uint8_t>(packed >> (size * 8 - 8));
            out[1] = static_cast<uint8_t>(packed >> (size * 8 - 16));
            out[2] = static_cast<uint8_t>(packed >> (size * 8 - 24));
            out[3] = 0xFF;
            return;
    }
}

// Keeps the four heaviest joints and rescales them to sum to 255, heaviest first.
void ModelReader::AssignEnvelopeWeights(const std::vector<Influence>& influences, WolfAssets::Vertex& out) const {
    std::vector<Influence> sorted = influences;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Influence& a, const Influence& b) { return a.weight > b.weight; });
    sorted.resize(std::min(sorted.size(), kMaxInfluences));
    float total = 0.0f;
    for (const Influence& influence : sorted) {
        total += influence.weight;
    }
    int remaining = 255;
    for (size_t i = 0; i < sorted.size(); i++) {
        int weight = static_cast<int>(std::lround(sorted[i].weight / total * 255.0f));
        weight = std::clamp(weight, 0, remaining);
        out.bone[i] = static_cast<uint8_t>(sorted[i].joint);
        out.weight[i] = static_cast<uint8_t>(weight);
        remaining -= weight;
    }
    out.weight[0] = static_cast<uint8_t>(out.weight[0] + remaining);
}

bool ModelReader::BuildVertex(const RawVertex& raw, uint16_t drawIndex, WolfAssets::Vertex& out) {
    if (drawIndex >= mDrawMatrices.size()) {
        return Fail("a vertex uses a matrix slot its shape never loaded");
    }
    out = {};
    const VertexArray& positions = mArrays[0];
    const VertexArray& normals = mArrays[1];
    const VertexArray& uvs = mArrays[3];
    Vec3 position = { ReadComponent(positions, raw.arrayIndex[0], 0), ReadComponent(positions, raw.arrayIndex[0], 1),
                      positions.componentCount == 3 ? ReadComponent(positions, raw.arrayIndex[0], 2) : 0.0f };
    Vec3 normal = { 0.0f, 1.0f, 0.0f };
    if (normals.isPresent && normals.componentCount >= 3) {
        normal = { ReadComponent(normals, raw.arrayIndex[1], 0), ReadComponent(normals, raw.arrayIndex[1], 1),
                   ReadComponent(normals, raw.arrayIndex[1], 2) };
    }
    if (uvs.isPresent) {
        out.uv[0] = ReadComponent(uvs, raw.arrayIndex[3], 0);
        out.uv[1] = uvs.componentCount == 2 ? ReadComponent(uvs, raw.arrayIndex[3], 1) : 0.0f;
    }
    std::fill(std::begin(out.color), std::end(out.color), uint8_t{ 0xFF });
    if (mArrays[2].isPresent) {
        ReadColor(raw.arrayIndex[2], out.color);
    }

    const DrawMatrix& matrix = mDrawMatrices[drawIndex];
    if (matrix.isEnvelope) {
        AssignEnvelopeWeights(mEnvelopes[matrix.index], out);
    } else {
        // Rigidly bound vertices are stored in their joint's space; envelope vertices already are in model space.
        position = TransformPoint(mBindWorld[matrix.index], position);
        normal = TransformDirection(mBindWorld[matrix.index], normal);
        out.bone[0] = static_cast<uint8_t>(matrix.index);
        out.weight[0] = 255;
    }
    float length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    float inverseLength = length > 1e-6f ? 1.0f / length : 0.0f;
    out.position[0] = position.x;
    out.position[1] = position.y;
    out.position[2] = position.z;
    out.normal[0] = normal.x * inverseLength;
    out.normal[1] = normal.y * inverseLength;
    out.normal[2] = normal.z * inverseLength;
    return mError.empty();
}

} // namespace

std::vector<uint16_t> ListJointsParentFirst(const std::vector<WolfAssets::Joint>& joints) {
    std::vector<uint16_t> order;
    std::vector<bool> isPlaced(joints.size(), false);
    while (order.size() < joints.size()) {
        size_t before = order.size();
        for (size_t joint = 0; joint < joints.size(); joint++) {
            int16_t parent = joints[joint].parent;
            bool isParentPlaced = parent < 0 || (static_cast<size_t>(parent) < joints.size() && isPlaced[parent]);
            if (isPlaced[joint] || !isParentPlaced) {
                continue;
            }
            order.push_back(static_cast<uint16_t>(joint));
            isPlaced[joint] = true;
        }
        if (order.size() == before) {
            break;
        }
    }
    return order;
}

bool Read(std::span<const uint8_t> bmd, WolfAssets::Model& out, ScaleCompensation& compensation, std::string& error) {
    std::vector<uint8_t> decoded;
    if (!Rarc::DecodeYaz0(bmd.data(), bmd.size(), decoded)) {
        error = "BMD: broken Yaz0 data";
        return false;
    }
    Reader file(decoded);
    ModelReader reader(file, out, compensation);
    return reader.Run(error);
}

} // namespace J3dModel
