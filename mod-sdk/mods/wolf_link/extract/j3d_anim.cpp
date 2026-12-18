#include "j3d_anim.h"

#include "rarc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace J3dAnim {

namespace {

using J3dFile::Reader;
using J3dMath::Affine;
using WolfAssets::BoneFrame;
using Matrix3 = std::array<std::array<double, 3>, 3>;

constexpr float kDegreesPerUnit = 180.0f / 32768.0f;
constexpr double kRadiansToDegrees = 180.0 / 3.14159265358979323846;
constexpr size_t kAxisTableSize = 0x12;
constexpr int kPolarIterations = 40;

// The C fallback of J3DHermiteInterpolation, kept term for term so results match the game.
float InterpolateHermite(float frame, const std::array<float, 6>& keys) {
    float time1 = keys[0];
    float value1 = keys[1];
    float tangent1 = keys[2];
    float time2 = keys[3];
    float value2 = keys[4];
    float tangent2 = keys[5];
    float duration = time2 - time1;
    float t = (frame - time1) / duration;
    float t2 = t * t;
    float rise = (value2 - value1) - duration * tangent1;
    float curve = (tangent2 * duration + value1 - value2 - rise) * t2;
    float result = (duration * tangent1 + curve) * t + value1;
    return rise * t2 + result - curve;
}

float ReadKeyValue(const Reader& file, const KeyValues& values, size_t index) {
    return values.isFloat ? file.ReadF32(values.offset + index * 4) : file.ReadS16(values.offset + index * 2);
}

// Follows J3DGetKeyFrameInterpolation: keys are (time, value, tangent) or (time, value, in, out).
float InterpolateKeys(const Reader& file, const KeyTable& table, const KeyValues& values, float frame) {
    size_t stride = table.tangentMode == 0 ? 3 : 4;
    size_t outTangent = table.tangentMode == 0 ? 2 : 3;
    auto readKey = [&](size_t key, size_t field) {
        return ReadKeyValue(file, values, table.offset + key * stride + field);
    };
    if (frame < readKey(0, 0)) {
        return readKey(0, 1);
    }
    size_t last = table.count - 1u;
    if (readKey(last, 0) <= frame) {
        return readKey(last, 1);
    }
    size_t key = 0;
    while (key + 1 < last && readKey(key + 1, 0) <= frame) {
        key++;
    }
    return InterpolateHermite(frame, { readKey(key, 0), readKey(key, 1), readKey(key, outTangent), readKey(key + 1, 0),
                                       readKey(key + 1, 1), readKey(key + 1, 2) });
}

class ClipSampler {
  public:
    ClipSampler(const Reader& file, size_t block) : mFile(file) {
        mRotationShift = mFile.ReadU8(block + 0x09);
        mJointTables = block + mFile.ReadU32(block + 0x14);
        mScales = { block + mFile.ReadU32(block + 0x18), true };
        mRotations = { block + mFile.ReadU32(block + 0x1C), false };
        mTranslations = { block + mFile.ReadU32(block + 0x20), true };
    }

    BoneFrame SampleJoint(uint16_t joint, float frame) const {
        std::array<float, 9> values{};
        for (size_t axis = 0; axis < 3; axis++) {
            size_t table = mJointTables + (joint * 3 + axis) * kAxisTableSize;
            values[6 + axis] = SampleKeys(mFile, ReadKeyTable(mFile, table), mScales, frame, 1.0f);
            values[3 + axis] = SampleDegrees(ReadKeyTable(mFile, table + 6), frame);
            values[axis] = SampleKeys(mFile, ReadKeyTable(mFile, table + 12), mTranslations, frame, 0.0f);
        }
        return { values[0], values[1], values[2], values[3], values[4], values[5], values[6], values[7], values[8] };
    }

  private:
    float SampleDegrees(const KeyTable& table, float frame) const {
        return ShiftToDegrees(SampleKeys(mFile, table, mRotations, frame, 0.0f), mRotationShift);
    }

    const Reader& mFile;
    uint8_t mRotationShift;
    size_t mJointTables;
    KeyValues mScales;
    KeyValues mRotations;
    KeyValues mTranslations;
};

bool HasUnitScale(const BoneFrame& frame) {
    return frame.sx == 1.0f && frame.sy == 1.0f && frame.sz == 1.0f;
}

double GetDeterminant(const Matrix3& m) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) + m[0][1] * (m[1][2] * m[2][0] - m[1][0] * m[2][2]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

Matrix3 InvertTranspose(const Matrix3& m) {
    double scale = 1.0 / GetDeterminant(m);
    Matrix3 result{};
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 3; column++) {
            size_t r1 = (row + 1) % 3;
            size_t r2 = (row + 2) % 3;
            size_t c1 = (column + 1) % 3;
            size_t c2 = (column + 2) % 3;
            result[row][column] = (m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1]) * scale;
        }
    }
    return result;
}

// Polar decomposition by Newton iteration: the rotation nearest to a matrix with positive determinant.
bool FindNearestRotation(const Matrix3& matrix, Matrix3& rotation) {
    if (GetDeterminant(matrix) < 1e-12) {
        return false;
    }
    rotation = matrix;
    for (int iteration = 0; iteration < kPolarIterations; iteration++) {
        Matrix3 inverseTranspose = InvertTranspose(rotation);
        for (size_t row = 0; row < 3; row++) {
            for (size_t column = 0; column < 3; column++) {
                rotation[row][column] = 0.5 * (rotation[row][column] + inverseTranspose[row][column]);
            }
        }
    }
    return true;
}

double WrapDegrees(double degrees) {
    return degrees - 360.0 * std::floor((degrees + 180.0) / 360.0);
}

// At Ry = +-90 degrees only Rx -+ Rz is defined, so Rx keeps the hint's value.
std::array<double, 3> ExtractGimbalLockedDegrees(const Matrix3& r, const std::array<double, 3>& hinted) {
    double rx = hinted[0] / kRadiansToDegrees;
    bool isLookingUp = -r[2][0] > 0.0;
    double rz = isLookingUp ? rx - std::atan2(r[0][1], r[1][1]) : std::atan2(-r[0][1], r[1][1]) - rx;
    return { hinted[0], isLookingUp ? 90.0 : -90.0, rz * kRadiansToDegrees };
}

// Of the two Rz * Ry * Rx angle triples that give this rotation, returns the one nearest to the hint.
std::array<double, 3> ExtractEulerDegrees(const Matrix3& r, const BoneFrame& hint) {
    constexpr double kGimbalCosine = 1e-3;
    std::array<double, 3> hinted = { hint.rx, hint.ry, hint.rz };
    double ry = std::asin(std::clamp(-r[2][0], -1.0, 1.0));
    std::array<double, 3> first{};
    std::array<double, 3> second{};
    if (std::abs(std::cos(ry)) < kGimbalCosine) {
        first = ExtractGimbalLockedDegrees(r, hinted);
        second = first;
    } else {
        first = { std::atan2(r[2][1], r[2][2]) * kRadiansToDegrees, ry * kRadiansToDegrees,
                  std::atan2(r[1][0], r[0][0]) * kRadiansToDegrees };
        second = { first[0] + 180.0, 180.0 - first[1], first[2] + 180.0 };
    }
    auto measureDistance = [&](const std::array<double, 3>& angles) {
        double distance = 0.0;
        for (size_t axis = 0; axis < 3; axis++) {
            distance += std::abs(WrapDegrees(angles[axis] - hinted[axis]));
        }
        return distance;
    };
    std::array<double, 3> chosen = measureDistance(first) <= measureDistance(second) ? first : second;
    for (size_t axis = 0; axis < 3; axis++) {
        chosen[axis] = hinted[axis] + WrapDegrees(chosen[axis] - hinted[axis]);
    }
    return chosen;
}

// Best T * R * S for a local matrix the runtime cannot express exactly (it carries shear).
bool FitBoneFrame(const Affine& target, const BoneFrame& hint, BoneFrame& out) {
    Matrix3 linear{};
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 3; column++) {
            linear[row][column] = target.rows[row][column];
        }
    }
    Matrix3 rotation{};
    if (!FindNearestRotation(linear, rotation)) {
        return false;
    }
    std::array<double, 3> scale{};
    for (size_t column = 0; column < 3; column++) {
        for (size_t row = 0; row < 3; row++) {
            scale[column] += rotation[row][column] * linear[row][column];
        }
    }
    std::array<double, 3> degrees = ExtractEulerDegrees(rotation, hint);
    out = { target.rows[0][3],
            target.rows[1][3],
            target.rows[2][3],
            static_cast<float>(degrees[0]),
            static_cast<float>(degrees[1]),
            static_cast<float>(degrees[2]),
            static_cast<float>(scale[0]),
            static_cast<float>(scale[1]),
            static_cast<float>(scale[2]) };
    return true;
}

// The runtime has no scale compensation: below a scaled parent, each joint gets the frame whose runtime
// world matrix comes closest to the game's; every other joint keeps the file's values untouched.
class PoseFitter {
  public:
    PoseFitter(const ClipSource& source, std::vector<uint16_t> order)
        : mSource(source), mOrder(std::move(order)), mGameWorld(mOrder.size()), mRuntimeWorld(mOrder.size()),
          mIsFitted(mOrder.size()) {
    }

    void AppendFrame(const std::vector<BoneFrame>& sampled, std::vector<BoneFrame>& out) {
        std::vector<BoneFrame> fitted = sampled;
        bool hasCompensation = mSource.compensation.size() == sampled.size();
        for (uint16_t joint : mOrder) {
            int16_t parent = mSource.model.joints[joint].parent;
            bool isCompensated = hasCompensation && parent >= 0 && mSource.compensation[joint];
            Affine gameLocal = J3dMath::BuildJ3dLocalMatrix(sampled[joint], isCompensated ? &sampled[parent] : nullptr);
            mIsFitted[joint] = false;
            if (parent < 0) {
                mGameWorld[joint] = gameLocal;
                mRuntimeWorld[joint] = gameLocal;
                continue;
            }
            mGameWorld[joint] = J3dMath::Multiply(mGameWorld[parent], gameLocal);
            if (mIsFitted[parent] || (isCompensated && !HasUnitScale(sampled[parent]))) {
                const BoneFrame* compensated = isCompensated ? &sampled[parent] : nullptr;
                fitted[joint] = ChooseClosestFrame(joint, sampled[joint], compensated);
                mIsFitted[joint] = true;
            }
            mRuntimeWorld[joint] = J3dMath::Multiply(mRuntimeWorld[parent], J3dMath::BuildLocalMatrix(fitted[joint]));
        }
        out.insert(out.end(), fitted.begin(), fitted.end());
    }

  private:
    float MeasureWorldError(uint16_t joint, const BoneFrame& candidate) const {
        int16_t parent = mSource.model.joints[joint].parent;
        Affine world = J3dMath::Multiply(mRuntimeWorld[parent], J3dMath::BuildLocalMatrix(candidate));
        float error = 0.0f;
        for (size_t row = 0; row < 3; row++) {
            for (size_t column = 0; column < 4; column++) {
                float difference = world.rows[row][column] - mGameWorld[joint].rows[row][column];
                error += difference * difference;
            }
        }
        return error;
    }

    // Candidates keep the exact joint origin; judged in world space, where the parent's scale shrinks errors.
    BoneFrame ChooseClosestFrame(uint16_t joint, const BoneFrame& sampled, const BoneFrame* compensatedParent) const {
        int16_t parent = mSource.model.joints[joint].parent;
        Affine wanted = J3dMath::Multiply(J3dMath::Invert(mRuntimeWorld[parent]), mGameWorld[joint]);
        BoneFrame best = sampled;
        best.tx = wanted.rows[0][3];
        best.ty = wanted.rows[1][3];
        best.tz = wanted.rows[2][3];
        std::vector<BoneFrame> candidates = { best };
        if (compensatedParent != nullptr) {
            BoneFrame folded = best;
            folded.sx /= compensatedParent->sx;
            folded.sy /= compensatedParent->sy;
            folded.sz /= compensatedParent->sz;
            candidates.push_back(folded);
        }
        BoneFrame polar{};
        if (FitBoneFrame(wanted, sampled, polar)) {
            candidates.push_back(polar);
        }
        float bestError = MeasureWorldError(joint, best);
        for (const BoneFrame& candidate : candidates) {
            float error = MeasureWorldError(joint, candidate);
            if (std::isfinite(error) && error < bestError) {
                bestError = error;
                best = candidate;
            }
        }
        return best;
    }

    const ClipSource& mSource;
    std::vector<uint16_t> mOrder;
    std::vector<Affine> mGameWorld;
    std::vector<Affine> mRuntimeWorld;
    std::vector<bool> mIsFitted;
};

} // namespace

KeyTable ReadKeyTable(const Reader& file, size_t offset) {
    return { file.ReadU16(offset), file.ReadU16(offset + 2), file.ReadU16(offset + 4) };
}

float SampleKeys(const Reader& file, const KeyTable& table, const KeyValues& values, float frame, float absentValue) {
    switch (table.count) {
        case 0:
            return absentValue;
        case 1:
            return ReadKeyValue(file, values, table.offset);
        default:
            return InterpolateKeys(file, table, values, frame);
    }
}

float ShiftToDegrees(float units, uint8_t shift) {
    auto wrapped = static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(static_cast<int>(units)) << shift));
    return wrapped * kDegreesPerUnit;
}

bool ReadClip(const ClipSource& source, WolfAssets::Clip& out, std::string& error) {
    std::vector<uint8_t> decoded;
    if (!Rarc::DecodeYaz0(source.bck.data(), source.bck.size(), decoded)) {
        error = "BCK " + source.name + ": broken Yaz0 data";
        return false;
    }
    Reader file(decoded);
    size_t block = J3dFile::FindBlock(file, "ANK1");
    if (block == 0) {
        error = "BCK " + source.name + ": no ANK1 block";
        return false;
    }
    int16_t duration = file.ReadS16(block + 0x0A);
    uint16_t jointCount = file.ReadU16(block + 0x0C);
    if (jointCount != source.model.joints.size() || duration < 0) {
        error = "BCK " + source.name + ": animates " + std::to_string(jointCount) + " joints, the model has " +
                std::to_string(source.model.joints.size());
        return false;
    }
    std::vector<uint16_t> order = J3dModel::ListJointsParentFirst(source.model.joints);
    if (order.size() != jointCount) {
        error = "BCK " + source.name + ": the model's joint hierarchy has a cycle";
        return false;
    }

    ClipSampler sampler(file, block);
    PoseFitter fitter(source, std::move(order));
    out.name = source.name;
    out.frameCount = static_cast<uint16_t>(duration + 1);
    out.framesByJoint.clear();
    out.framesByJoint.reserve(size_t{ out.frameCount } * jointCount);
    std::vector<BoneFrame> sampled(jointCount);
    for (uint16_t frame = 0; frame < out.frameCount; frame++) {
        for (uint16_t joint = 0; joint < jointCount; joint++) {
            sampled[joint] = sampler.SampleJoint(joint, frame);
        }
        fitter.AppendFrame(sampled, out.framesByJoint);
    }
    if (file.HasFailed()) {
        error = "BCK " + source.name + ": a key table points outside the file";
        return false;
    }
    return true;
}

} // namespace J3dAnim
