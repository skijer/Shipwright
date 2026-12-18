// What the extractor reads out of the player's Twilight Princess disc, before it is packed into the wolf blob.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace WolfAssets {

enum class Wrap : uint8_t { Clamp, Repeat, Mirror };

struct Texture {
    // Dusklight's and Dolphin's replacement key, without extension: tex1_{w}x{h}_{xxh64:016x}[_{tlut:016x}]_{fmt}.
    std::string key;
    uint16_t width;
    uint16_t height;
    Wrap wrapS;
    Wrap wrapT;
    std::vector<uint8_t> rgba8;
};

// The TEV of Midna's hair and hair hand: lerp(C1, K1, 4 * TEXC * sphere map) + K2 * glow, unlit.
struct EnvLerpTev {
    bool isUsed;
    // The sphere map, addressed by the view-space normal through an EnvmapOld matrix of this scale.
    int32_t envTexture;
    float envScale;
    // -1 when the material has no glow stage.
    int32_t glowTexture;
    uint8_t low[4];
    uint8_t high[4];
    uint8_t glow[4];
};

struct Material {
    std::string name;
    int32_t texture;
    uint8_t color[4];
    bool isAlphaTested;
    bool isTranslucent;
    bool isDoubleSided;
    // Drawn only when the game shows it, like TP's alternative hand shapes.
    bool isHidden;
    // Bit n: texture matrix slot n is a Maya one (J3DGetTextureMtxMaya), whose V translation runs downwards.
    uint16_t mayaTexMatrixSlots;
    EnvLerpTev envLerp;
};

struct Vertex {
    // Bind pose, model space: Y up, the wolf faces +Z.
    float position[3];
    float normal[3];
    float uv[2];
    uint8_t color[4];
    uint8_t bone[4];
    uint8_t weight[4];
};

struct Batch {
    uint32_t material;
    // Three vertices per triangle, counter-clockwise when seen from the front, as the N64 culls.
    std::vector<Vertex> triangles;
};

struct Joint {
    std::string name;
    int16_t parent;
    // Maya segment scale compensate: the joint divides out its parent's own scale.
    bool hasScaleCompensation;
    // Same layout as MtxF: mf[column][row], translation in elements 12..14.
    float inverseBind[16];
};

// One material's BTP or BTK track, sampled per frame.
struct TextureTrack {
    uint32_t material;
    bool isPattern;
    // isPattern: textures index per frame.
    std::vector<int16_t> textureByFrame;
    // Otherwise the UV offset per frame the texture matrix gives the baked UVs: u, v pairs.
    std::vector<float> offsetByFrame;
};

// A BTP (texture pattern) or BTK (texture matrix) file, e.g. Midna's eye blink "md_maba01.btp".
struct TextureAnimation {
    std::string name;
    uint16_t frameCount;
    std::vector<TextureTrack> tracks;
};

struct Model {
    std::vector<Joint> joints;
    std::vector<Texture> textures;
    std::vector<Material> materials;
    // TEX1 entry -> textures index: BTP files count textures in TEX1 order, before duplicates are merged.
    std::vector<int32_t> textureByTex1;
    std::vector<TextureAnimation> textureAnimations;
    std::vector<Batch> batches;
};

// Local matrix = T * Rz * Ry * Rx * S, angles in degrees, which is J3D's joint order.
struct BoneFrame {
    float tx;
    float ty;
    float tz;
    float rx;
    float ry;
    float rz;
    float sx;
    float sy;
    float sz;
};

// A sound the clip's embedded JAudio sound data (TP's "bas") starts when its frame passes.
struct ClipSound {
    float frame;
    // The game's name without Z2SE_, e.g. "WL_WALK_L_DUMMY".
    std::string sound;
    float pitch;
    uint8_t volume;
};

struct Clip {
    std::string name;
    uint16_t frameCount;
    std::vector<BoneFrame> framesByJoint;
    std::vector<ClipSound> sounds;
};

// J3D's TEV colour registers: tevColor[0..2] drive GX C0..C2 (J3D never loads [3]); konst[0..3] drive K0..K3.
constexpr size_t kTevColorRegisters = 4;
constexpr size_t kTevRegisters = kTevColorRegisters * 2;

// GXColorS10 values: colour registers may leave 0..255.
using TevColor = std::array<int16_t, 4>;

// J3DGetTextureMtx: uv' = R(rotation) * S(scale) * (uv - center) + center + translation.
struct TexMatrixFrame {
    float scaleU;
    float scaleV;
    float rotationDegrees;
    float translateU;
    float translateV;
};

struct TexMatrixCenter {
    float u;
    float v;
};

// A material's BRK and BTK tracks, sampled per frame; registers and texture matrices the files leave alone
// repeat the material's own values.
struct MaterialAnimation {
    // Bit n: the BRK animates register n of TevColor order (tevColor[0..3], then konst[0..3]).
    uint8_t animatedRegisterMask;
    // Frame-major: [frame * kTevRegisters + register].
    std::vector<TevColor> registersByFrame;
    // One per texture matrix slot n, which texgen matrix GX_TEXMTX0 + 3n uses.
    std::vector<TexMatrixCenter> texMatrixCenters;
    // Frame-major: [frame * texMatrixCenters.size() + slot].
    std::vector<TexMatrixFrame> texMatricesByFrame;
};

// J3D's loop modes: 0 once, 1 once and reset, 2 repeat, 3 mirror once, 4 mirror repeat.
struct MaterialAnimations {
    uint16_t colorFrameCount;
    uint16_t texMatrixFrameCount;
    uint8_t colorLoopMode;
    uint8_t texMatrixLoopMode;
    // One per model material, in material order.
    std::vector<MaterialAnimation> materials;
};

// The textures of setMidnaBindEffect's particles, appended to the dome blob in this order (WOLF_DOME_BIND_*).
constexpr std::array<const char*, 4> kBindParticleTextures = { "zl2_bindBlur01", "zl2_midonaHair03", "zl2_midonaHair01",
                                                               "zl2_firechip_ia8" };
// The senses' particle textures (WOLF_DOME_SENSE_*, all but the scent puff), appended after the bind ones.
constexpr std::array<const char*, 6> kSenseParticleTextures = { "zl2_kurowaku10", "zl2_noise2", "zl2_2ndAlpha_sense",
                                                                "zl2_star02",     "zl2_fire01", "zl2_2ndAlpha07" };

// A sound effect as JAISe starts it: its sequence and its JAUSoundTableItem.
struct SoundEffect {
    // The game's name without Z2SE_, e.g. "WL_V_DAMAGE".
    std::string name;
    // Offset of its sequence in SoundData::sequences.
    uint32_t sequenceStart;
    float volume;
    float pitch;
    // Z2SoundInfo::getSwBit: bits 4-7 raise the pitch and bits 28-31 lower the volume at random; 0 for neither.
    uint32_t randomBits;
};

// JASOscillator::Point.
struct EnvelopePoint {
    int16_t mode;
    int16_t time;
    int16_t value;
};

// JASOscillator::Data; tables index SoundData::envelope, -1 for none.
struct Oscillator {
    uint32_t target;
    float rate;
    int32_t attack;
    int32_t release;
    float scale;
    float vertex;
};

struct KeyRegion {
    uint8_t key;
    // Index into SoundData::waves, -1 when no sound the mod plays reaches this region.
    int32_t wave;
    float volume;
    float pitch;
    float pan;
    uint16_t release;
};

// A JASBasicInst (key regions up to their highest key) or JASDrumSet (one region per key).
struct Instrument {
    uint8_t bank;
    uint8_t program;
    bool isPercussion;
    float volume;
    float pitch;
    // Indices into SoundData::oscillators, -1 for none.
    std::array<int32_t, 2> oscillators;
    std::vector<KeyRegion> regions;
};

struct Wave {
    float sampleRate;
    uint8_t baseKey;
    bool isLooping;
    uint32_t loopStart;
    uint32_t loopEnd;
    std::vector<int16_t> pcm;
};

// Everything the mod's JAudio2 port plays a sound effect from.
struct SoundData {
    std::vector<SoundEffect> sounds;
    // The whole sound effect sequence collection (bsc), big-endian bytecode as on the disc.
    std::vector<uint8_t> sequences;
    std::vector<Instrument> instruments;
    std::vector<Oscillator> oscillators;
    std::vector<EnvelopePoint> envelope;
    std::vector<Wave> waves;
};

// Reads a whole file of the disc's data partition by its path, e.g. "res/Object/Wmdl.arc".
class DiscReader {
  public:
    virtual ~DiscReader() = default;
    virtual bool ReadFile(const std::string& path, std::vector<uint8_t>& out) = 0;
};

} // namespace WolfAssets
