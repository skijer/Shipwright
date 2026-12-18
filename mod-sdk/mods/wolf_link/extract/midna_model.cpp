#include "midna_model.h"

#include "j3d_anim.h"
#include "j3d_model.h"
#include "j3d_texture_anim.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <string_view>

namespace MidnaModel {
namespace {

using J3dMath::Affine;
using WolfAssets::Batch;
using WolfAssets::Model;

constexpr const char* kBodyPath = "bmdv/md.bmd";
constexpr const char* kMaskPath = "bmdr/md_mask.bmd";
constexpr const char* kHairHandPath = "bmdv/md_hair_hand.bmd";
constexpr const char* kClipPrefix = "bcks/md_";
constexpr const char* kClipExtension = ".bck";

// md.bmd's joint numbers, TP's MD_JNT_*.
constexpr uint8_t kHeadJoint = 4;
constexpr uint8_t kFirstHairJoint = 6;
constexpr uint8_t kLastHairJoint = 10;

// md_hair_hand's first shape is the small hand TP shows outside hair-grab moves; the others are the grabbing hands.
constexpr uint32_t kFirstGrabbingHairHandMaterial = 1;
constexpr uint8_t kLeftHandJoint = 15;
constexpr uint8_t kRightHandJoint = 19;
constexpr uint8_t kRootJoint = 0;
constexpr const char* kHandsPath = "bmdr/md_hands.bmd";
constexpr const char* kTextureAnimationPrefixes[] = { "btp/md_", "btk/md_" };
// daMidna_c::setBodyPartMatrix: the hair hand sits this far along hair_5.
constexpr float kHairHandOffset = 6.5f;
constexpr const char* kHairHandJointName = "md_hair_hand";
constexpr float kDegreesPerRadian = 180.0f / std::numbers::pi_v<float>;

// TP's l_hairScale: daMidna_McaMorfCB1_c squashes hair_1..hair_5 by these on top of every clip.
constexpr std::array<std::array<float, 3>, kLastHairJoint - kFirstHairJoint + 1> kHairScale = { {
    { 0.3f, 0.8f, 0.7f },
    { 0.2f, 0.8f, 0.4f },
    { 0.15f, 0.75f, 0.5f },
    { 0.1f, 0.7f, 0.7f },
    { 1.0f, 1.0f, 1.0f },
} };

// daMidna_c::setAnm sets FLG0_NO_HAIR_SCALE for these (md_waittp: through FLG0_UNK_2, under the lock dome).
constexpr std::array<std::string_view, 13> kClipsWithOwnHairScale = {
    "md_dooropc",    "md_dooropd",     "md_grab",        "md_grabed",      "md_mgncatchst",
    "md_mgncatched", "md_mgnthrowlst", "md_mgnthrowled", "md_mgnthrowrst", "md_mgnthrowred",
    "md_return",     "md_warpin",      "md_waittp",
};

// TP draws a part through its own model whose joints copy body joints' matrices (setBodyPartMatrix).
struct Part {
    const char* path;
    // Part joint n follows body joint bodyJoints[n].
    std::vector<uint8_t> bodyJoints;
    // Materials from this one on start hidden; TP shows them only for some moves.
    uint32_t firstHiddenMaterial;
};

bool HasSuffix(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool ReadBmd(const Archives& archives, const char* path, Model& model, std::string& error) {
    const Rarc::File* file = Rarc::FindFile(archives.wmdlFiles, path);
    if (file == nullptr) {
        error = std::string("Wmdl.arc has no ") + path;
        return false;
    }
    J3dModel::ScaleCompensation compensation;
    if (!J3dModel::Read(file->data, model, compensation, error)) {
        error = std::string(path) + ": " + error;
        return false;
    }
    for (size_t joint = 0; joint < model.joints.size() && joint < compensation.size(); joint++) {
        model.joints[joint].hasScaleCompensation = compensation[joint];
    }
    return true;
}

Affine GetBindWorld(const Model& model, uint8_t joint) {
    const float* inverseBind = model.joints[joint].inverseBind;
    Affine inverse;
    for (size_t row = 0; row < 3; row++) {
        for (size_t column = 0; column < 4; column++) {
            inverse.rows[row][column] = inverseBind[column * 4 + row];
        }
    }
    return J3dMath::Invert(inverse);
}

float MeasureHairPitch(const std::vector<Affine>& world) {
    const auto& root = world[kFirstHairJoint].rows;
    const auto& tip = world[kLastHairJoint].rows;
    const float x = tip[0][3] - root[0][3];
    const float y = tip[1][3] - root[1][3];
    const float z = tip[2][3] - root[2][3];
    return std::atan2(y, std::sqrt(x * x + z * z)) * kDegreesPerRadian;
}

// daMidna_c::setBodyPartMatrix: hair_5, moved along it, then turned back by the hair's pitch so the hand stays level.
WolfAssets::BoneFrame BuildHairHandFrame(float hairPitch) {
    return { kHairHandOffset, 0.0f, 0.0f, 0.0f, 0.0f, -hairPitch, 1.0f, 1.0f, 1.0f };
}

std::vector<Affine> PoseJoints(const Model& model, const WolfAssets::BoneFrame* frames) {
    std::vector<Affine> world(model.joints.size(), J3dMath::MakeIdentity());
    for (uint16_t joint : J3dModel::ListJointsParentFirst(model.joints)) {
        const int16_t parent = model.joints[joint].parent;
        const bool isCompensated = parent >= 0 && model.joints[joint].hasScaleCompensation;
        const Affine local = J3dMath::BuildJ3dLocalMatrix(frames[joint], isCompensated ? &frames[parent] : nullptr);
        world[joint] = parent >= 0 ? J3dMath::Multiply(world[parent], local) : local;
    }
    return world;
}

void StoreInverseBind(const Affine& bindWorld, float* out) {
    const Affine inverse = J3dMath::Invert(bindWorld);
    for (size_t column = 0; column < 4; column++) {
        for (size_t row = 0; row < 3; row++) {
            out[column * 4 + row] = inverse.rows[row][column];
        }
        out[column * 4 + 3] = column == 3 ? 1.0f : 0.0f;
    }
}

// TP re-aims the hair hand every frame, so it gets a joint of its own whose frames carry that aim.
void AddHairHandJoint(Midna& midna) {
    Model& model = midna.model;
    const size_t bodyJoints = model.joints.size();
    std::vector<Affine> bindWorld(bodyJoints);
    for (size_t joint = 0; joint < bodyJoints; joint++) {
        bindWorld[joint] = GetBindWorld(model, static_cast<uint8_t>(joint));
    }
    const WolfAssets::BoneFrame bindFrame = BuildHairHandFrame(MeasureHairPitch(bindWorld));
    WolfAssets::Joint hairHand{ kHairHandJointName, kLastHairJoint, false, {} };
    StoreInverseBind(J3dMath::Multiply(bindWorld[kLastHairJoint], J3dMath::BuildLocalMatrix(bindFrame)),
                     hairHand.inverseBind);

    for (WolfAssets::Clip& clip : midna.clips) {
        std::vector<WolfAssets::BoneFrame> frames;
        frames.reserve(size_t{ clip.frameCount } * (bodyJoints + 1));
        for (size_t frame = 0; frame < clip.frameCount; frame++) {
            const WolfAssets::BoneFrame* pose = &clip.framesByJoint[frame * bodyJoints];
            frames.insert(frames.end(), pose, pose + bodyJoints);
            frames.push_back(BuildHairHandFrame(MeasureHairPitch(PoseJoints(model, pose))));
        }
        clip.framesByJoint = std::move(frames);
    }
    model.joints.push_back(hairHand);
}

void TransformVertex(const Affine& matrix, WolfAssets::Vertex& vertex) {
    const auto& m = matrix.rows;
    float position[3];
    float normal[3];
    for (size_t row = 0; row < 3; row++) {
        position[row] = m[row][0] * vertex.position[0] + m[row][1] * vertex.position[1] +
                        m[row][2] * vertex.position[2] + m[row][3];
        normal[row] = m[row][0] * vertex.normal[0] + m[row][1] * vertex.normal[1] + m[row][2] * vertex.normal[2];
    }
    const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    const float inverseLength = length > 1e-6f ? 1.0f / length : 0.0f;
    for (size_t axis = 0; axis < 3; axis++) {
        vertex.position[axis] = position[axis];
        vertex.normal[axis] = normal[axis] * inverseLength;
    }
}

int32_t AddTexture(Model& body, const WolfAssets::Texture& texture) {
    for (size_t index = 0; index < body.textures.size(); index++) {
        if (body.textures[index].key == texture.key) {
            return static_cast<int32_t>(index);
        }
    }
    body.textures.push_back(texture);
    return static_cast<int32_t>(body.textures.size() - 1);
}

uint32_t AddMaterial(Model& body, const Model& part, uint32_t material, bool isHidden) {
    WolfAssets::Material copy = part.materials[material];
    for (int32_t* texture : { &copy.texture, &copy.envLerp.envTexture, &copy.envLerp.glowTexture }) {
        if (*texture >= 0) {
            *texture = AddTexture(body, part.textures[*texture]);
        }
    }
    copy.isHidden = isHidden;
    body.materials.push_back(copy);
    return static_cast<uint32_t>(body.materials.size() - 1);
}

uint8_t GetMainBone(const WolfAssets::Vertex& vertex) {
    size_t strongest = 0;
    for (size_t i = 1; i < 4; i++) {
        if (vertex.weight[i] > vertex.weight[strongest]) {
            strongest = i;
        }
    }
    return vertex.bone[strongest];
}

// Each part vertex rides the body joint its own joint follows, placed where that joint's bind pose puts it.
void AttachPart(Model& body, const Model& part, const Part& attachment) {
    std::vector<Affine> placements;
    for (size_t joint = 0; joint < part.joints.size(); joint++) {
        const uint8_t bodyJoint = joint < attachment.bodyJoints.size() ? attachment.bodyJoints[joint] : kRootJoint;
        placements.push_back(J3dMath::Multiply(GetBindWorld(body, bodyJoint),
                                               J3dMath::Invert(GetBindWorld(part, static_cast<uint8_t>(joint)))));
    }
    std::vector<int32_t> bodyMaterial(part.materials.size(), -1);
    for (const Batch& batch : part.batches) {
        if (batch.material >= part.materials.size()) {
            continue;
        }
        if (bodyMaterial[batch.material] < 0) {
            const bool isHidden = batch.material >= attachment.firstHiddenMaterial;
            bodyMaterial[batch.material] = static_cast<int32_t>(AddMaterial(body, part, batch.material, isHidden));
        }
        Batch attached{ static_cast<uint32_t>(bodyMaterial[batch.material]), batch.triangles };
        for (WolfAssets::Vertex& vertex : attached.triangles) {
            const uint8_t partJoint =
                std::min<uint8_t>(GetMainBone(vertex), static_cast<uint8_t>(placements.size() - 1));
            TransformVertex(placements[partJoint], vertex);
            std::memset(vertex.bone, 0, sizeof(vertex.bone));
            std::memset(vertex.weight, 0, sizeof(vertex.weight));
            vertex.bone[0] = partJoint < attachment.bodyJoints.size() ? attachment.bodyJoints[partJoint] : kRootJoint;
            vertex.weight[0] = 255;
        }
        body.batches.push_back(std::move(attached));
    }
}

bool AttachParts(const Archives& archives, Model& body, std::string& error) {
    const uint8_t hairHandJoint = static_cast<uint8_t>(body.joints.size() - 1);
    constexpr uint32_t kNoneHidden = UINT32_MAX;
    const std::array<Part, 3> parts = { {
        { kMaskPath, { kHeadJoint }, kNoneHidden },
        { kHairHandPath, { hairHandJoint }, kFirstGrabbingHairHandMaterial },
        { kHandsPath, { kRootJoint, kLeftHandJoint, kRightHandJoint }, 0 },
    } };
    for (const Part& part : parts) {
        Model model;
        if (!ReadBmd(archives, part.path, model, error)) {
            return false;
        }
        AttachPart(body, model, part);
    }
    return true;
}

void ReadTextureAnimations(const Archives& archives, Model& model, std::vector<std::string>& skipped) {
    for (const Rarc::File& file : archives.alAnmFiles) {
        const bool isMidnas = file.path.rfind(kTextureAnimationPrefixes[0], 0) == 0 ||
                              file.path.rfind(kTextureAnimationPrefixes[1], 0) == 0;
        if (!isMidnas) {
            continue;
        }
        const size_t nameStart = file.path.find('/') + 1;
        const std::string name = file.path.substr(nameStart);
        WolfAssets::TextureAnimation animation;
        std::string error;
        if (!J3dTextureAnim::Read(file.data, name, model, animation, error)) {
            skipped.push_back(error);
            continue;
        }
        model.textureAnimations.push_back(std::move(animation));
    }
}

bool HasOwnHairScale(const std::string& clipName) {
    return std::find(kClipsWithOwnHairScale.begin(), kClipsWithOwnHairScale.end(), clipName) !=
           kClipsWithOwnHairScale.end();
}

void SquashHair(WolfAssets::Clip& clip, size_t jointCount) {
    for (size_t frame = 0; frame < clip.frameCount; frame++) {
        for (size_t hair = 0; hair < kHairScale.size(); hair++) {
            WolfAssets::BoneFrame& bone = clip.framesByJoint[frame * jointCount + kFirstHairJoint + hair];
            bone.sx *= kHairScale[hair][0];
            bone.sy *= kHairScale[hair][1];
            bone.sz *= kHairScale[hair][2];
        }
    }
}

void ReadClips(const Archives& archives, Midna& out) {
    // The runtime compensates scale itself, so the clips keep the file's own values.
    static const J3dModel::ScaleCompensation kRawValues;
    for (const Rarc::File& file : archives.alAnmFiles) {
        if (file.path.rfind(kClipPrefix, 0) != 0 || !HasSuffix(file.path, kClipExtension)) {
            continue;
        }
        const size_t nameStart = file.path.find('/') + 1;
        const std::string name = file.path.substr(nameStart, file.path.size() - nameStart - strlen(kClipExtension));
        WolfAssets::Clip clip;
        std::string error;
        if (!J3dAnim::ReadClip({ file.data, name, out.model, kRawValues }, clip, error)) {
            out.skippedClips.push_back(error);
            continue;
        }
        if (!HasOwnHairScale(name)) {
            SquashHair(clip, out.model.joints.size());
        }
        out.clips.push_back(std::move(clip));
    }
}

} // namespace

bool Read(const Archives& archives, Midna& out, std::string& error) {
    out = {};
    if (!ReadBmd(archives, kBodyPath, out.model, error)) {
        return false;
    }
    if (out.model.joints.size() <= kLastHairJoint) {
        error = std::string(kBodyPath) + " has fewer joints than Midna's skeleton";
        return false;
    }
    ReadClips(archives, out);
    if (out.clips.empty()) {
        error = "AlAnm.arc has no clip for Midna's skeleton";
        return false;
    }
    AddHairHandJoint(out);
    if (!AttachParts(archives, out.model, error)) {
        return false;
    }
    ReadTextureAnimations(archives, out.model, out.skippedClips);
    return true;
}

} // namespace MidnaModel
