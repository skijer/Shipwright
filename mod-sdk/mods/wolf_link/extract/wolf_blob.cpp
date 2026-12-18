#include "wolf_blob.h"

#include "wolf_blob_layout.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>

namespace WolfBlob {
namespace {

using WolfAssets::Batch;
using WolfAssets::Clip;
using WolfAssets::Model;
using WolfAssets::SoundData;
using WolfAssets::Vertex;

constexpr size_t kResourceHeaderSize = 0x40;

class Writer {
  public:
    size_t Size() const {
        return mBytes.size();
    }

    void Align() {
        mBytes.resize((mBytes.size() + 3) & ~static_cast<size_t>(3));
    }

    void PutU8(uint8_t value) {
        mBytes.push_back(value);
    }

    void PutU16(uint16_t value) {
        PutU8(static_cast<uint8_t>(value));
        PutU8(static_cast<uint8_t>(value >> 8));
    }

    void PutU32(uint32_t value) {
        PutU16(static_cast<uint16_t>(value));
        PutU16(static_cast<uint16_t>(value >> 16));
    }

    void PutF32(float value) {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        PutU32(bits);
    }

    void PutBytes(const void* data, size_t size) {
        const auto* bytes = static_cast<const uint8_t*>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
    }

    void SetU32(size_t offset, uint32_t value) {
        for (size_t i = 0; i < 4; i++) {
            mBytes[offset + i] = static_cast<uint8_t>(value >> (i * 8));
        }
    }

    std::vector<uint8_t> Take() {
        return std::move(mBytes);
    }

  private:
    std::vector<uint8_t> mBytes;
};

class NameTable {
  public:
    uint32_t Add(const std::string& name) {
        const uint32_t offset = static_cast<uint32_t>(mBytes.size());
        mBytes.insert(mBytes.end(), name.begin(), name.end());
        mBytes.push_back('\0');
        return offset;
    }

    const std::vector<uint8_t>& Bytes() const {
        return mBytes;
    }

  private:
    std::vector<uint8_t> mBytes;
};

int8_t QuantizeNormal(float component) {
    return static_cast<int8_t>(std::lround(std::fmax(-1.0f, std::fmin(1.0f, component)) * 127.0f));
}

// Draws each material once: its triangles end up contiguous whatever batch order the model had.
std::vector<const Vertex*> GroupVerticesByMaterial(const Model& model, std::vector<uint32_t>& firstByMaterial) {
    std::vector<const Vertex*> ordered;
    firstByMaterial.assign(model.materials.size() + 1, 0);
    for (uint32_t material = 0; material < model.materials.size(); material++) {
        firstByMaterial[material] = static_cast<uint32_t>(ordered.size());
        for (const Batch& batch : model.batches) {
            if (batch.material != material) {
                continue;
            }
            for (const Vertex& vertex : batch.triangles) {
                ordered.push_back(&vertex);
            }
        }
    }
    firstByMaterial[model.materials.size()] = static_cast<uint32_t>(ordered.size());
    return ordered;
}

void WriteVertices(Writer& out, const std::vector<const Vertex*>& vertices) {
    for (const Vertex* vertex : vertices) {
        out.PutF32(vertex->position[0]);
        out.PutF32(vertex->position[1]);
        out.PutF32(vertex->position[2]);
        out.PutU8(static_cast<uint8_t>(QuantizeNormal(vertex->normal[0])));
        out.PutU8(static_cast<uint8_t>(QuantizeNormal(vertex->normal[1])));
        out.PutU8(static_cast<uint8_t>(QuantizeNormal(vertex->normal[2])));
        out.PutU8(vertex->color[3]);
        out.PutF32(vertex->uv[0]);
        out.PutF32(vertex->uv[1]);
    }
}

void WriteWeights(Writer& out, const std::vector<const Vertex*>& vertices) {
    for (const Vertex* vertex : vertices) {
        out.PutBytes(vertex->bone, sizeof(vertex->bone));
        out.PutBytes(vertex->weight, sizeof(vertex->weight));
    }
}

void WriteMaterials(Writer& out, const Model& model, const std::vector<uint32_t>& firstByMaterial, NameTable& names) {
    for (uint32_t material = 0; material < model.materials.size(); material++) {
        const WolfAssets::Material& source = model.materials[material];
        uint32_t flags = 0;
        flags |= source.isAlphaTested ? WOLF_MATERIAL_ALPHA_TEST : 0;
        flags |= source.isTranslucent ? WOLF_MATERIAL_TRANSLUCENT : 0;
        flags |= source.isDoubleSided ? WOLF_MATERIAL_DOUBLE_SIDED : 0;
        flags |= source.isHidden ? WOLF_MATERIAL_HIDDEN : 0;
        flags |= (source.mayaTexMatrixSlots & 1) ? WOLF_MATERIAL_MAYA_TEX_MATRIX : 0;
        out.PutU32(firstByMaterial[material]);
        out.PutU32(firstByMaterial[material + 1] - firstByMaterial[material]);
        out.PutU32(static_cast<uint32_t>(source.texture));
        out.PutBytes(source.color, sizeof(source.color));
        out.PutU32(flags);
        out.PutU32(names.Add(source.name));
    }
}

// Texture entries point at RGBA8 written after them, so their offsets are patched once known.
void WriteTextures(Writer& out, const Model& model, NameTable& names) {
    const size_t entries = out.Size();
    for (const WolfAssets::Texture& texture : model.textures) {
        out.PutU32(names.Add(texture.key));
        out.PutU16(texture.width);
        out.PutU16(texture.height);
        out.PutU8(static_cast<uint8_t>(texture.wrapS));
        out.PutU8(static_cast<uint8_t>(texture.wrapT));
        out.PutU16(0);
        out.PutU32(0);
    }
    for (size_t i = 0; i < model.textures.size(); i++) {
        out.Align();
        out.SetU32(entries + i * WOLF_BLOB_TEXTURE_SIZE + 12, static_cast<uint32_t>(out.Size()));
        out.PutBytes(model.textures[i].rgba8.data(), model.textures[i].rgba8.size());
    }
}

void WriteClips(Writer& out, const std::vector<Clip>& clips, NameTable& names) {
    const size_t entries = out.Size();
    for (const Clip& clip : clips) {
        out.PutU32(names.Add(clip.name));
        out.PutU16(clip.frameCount);
        out.PutU16(0);
        out.PutU32(0);
    }
    for (size_t i = 0; i < clips.size(); i++) {
        out.SetU32(entries + i * WOLF_BLOB_CLIP_SIZE + 8, static_cast<uint32_t>(out.Size()));
        for (const WolfAssets::BoneFrame& frame : clips[i].framesByJoint) {
            for (float value :
                 { frame.tx, frame.ty, frame.tz, frame.rx, frame.ry, frame.rz, frame.sx, frame.sy, frame.sz }) {
                out.PutF32(value);
            }
        }
    }
}

void WriteSoundEffects(Writer& out, const SoundData& data) {
    for (const WolfAssets::SoundEffect& sound : data.sounds) {
        std::array<char, WOLF_BLOB_SOUND_NAME_SIZE> name{};
        std::memcpy(name.data(), sound.name.data(), std::min(sound.name.size(), name.size() - 1));
        out.PutBytes(name.data(), name.size());
        out.PutU32(sound.sequenceStart);
        out.PutF32(sound.volume);
        out.PutF32(sound.pitch);
        out.PutU32(sound.randomBits);
    }
}

// Regions follow all instruments, so each instrument's region offset is patched once they are written.
void WriteInstruments(Writer& out, size_t section, const SoundData& data) {
    const size_t first = out.Size();
    for (const WolfAssets::Instrument& instrument : data.instruments) {
        out.PutU8(instrument.bank);
        out.PutU8(instrument.program);
        out.PutU8(instrument.isPercussion ? 1 : 0);
        out.PutU8(0);
        out.PutF32(instrument.volume);
        out.PutF32(instrument.pitch);
        out.PutU32(static_cast<uint32_t>(instrument.oscillators[0]));
        out.PutU32(static_cast<uint32_t>(instrument.oscillators[1]));
        out.PutU32(static_cast<uint32_t>(instrument.regions.size()));
        out.PutU32(0);
    }
    for (size_t i = 0; i < data.instruments.size(); i++) {
        out.SetU32(first + i * WOLF_BLOB_INSTRUMENT_SIZE + 24, static_cast<uint32_t>(out.Size() - section));
        for (const WolfAssets::KeyRegion& region : data.instruments[i].regions) {
            out.PutU8(region.key);
            out.PutU8(0);
            out.PutU16(region.release);
            out.PutU32(static_cast<uint32_t>(region.wave));
            out.PutF32(region.volume);
            out.PutF32(region.pitch);
            out.PutF32(region.pan);
        }
    }
}

void WriteOscillators(Writer& out, const SoundData& data) {
    for (const WolfAssets::Oscillator& oscillator : data.oscillators) {
        out.PutU32(oscillator.target);
        out.PutF32(oscillator.rate);
        out.PutU32(static_cast<uint32_t>(oscillator.attack));
        out.PutU32(static_cast<uint32_t>(oscillator.release));
        out.PutF32(oscillator.scale);
        out.PutF32(oscillator.vertex);
    }
}

void WriteEnvelope(Writer& out, const SoundData& data) {
    for (const WolfAssets::EnvelopePoint& point : data.envelope) {
        out.PutU16(static_cast<uint16_t>(point.mode));
        out.PutU16(static_cast<uint16_t>(point.time));
        out.PutU16(static_cast<uint16_t>(point.value));
    }
}

// PCM follows the wave table, so each wave's PCM offset is patched once its samples are written.
void WriteWaves(Writer& out, size_t section, const SoundData& data) {
    const size_t first = out.Size();
    for (const WolfAssets::Wave& wave : data.waves) {
        out.PutF32(wave.sampleRate);
        out.PutU8(wave.baseKey);
        out.PutU8(wave.isLooping ? 1 : 0);
        out.PutU16(0);
        out.PutU32(wave.loopStart);
        out.PutU32(wave.loopEnd);
        out.PutU32(static_cast<uint32_t>(wave.pcm.size()));
        out.PutU32(0);
    }
    for (size_t i = 0; i < data.waves.size(); i++) {
        out.SetU32(first + i * WOLF_BLOB_WAVE_SIZE + 20, static_cast<uint32_t>(out.Size() - section));
        for (int16_t sample : data.waves[i].pcm) {
            out.PutU16(static_cast<uint16_t>(sample));
        }
    }
}

void PatchAudioTable(Writer& out, size_t section, int table, size_t count) {
    out.Align();
    out.SetU32(section + table * 8, static_cast<uint32_t>(count));
    out.SetU32(section + table * 8 + 4, static_cast<uint32_t>(out.Size() - section));
}

void WriteSounds(Writer& out, const SoundData& data) {
    const size_t section = out.Size();
    for (int i = 0; i < WOLF_BLOB_AUDIO_TABLE_COUNT * 2; i++) {
        out.PutU32(0);
    }
    if (data.sounds.empty()) {
        return;
    }
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_SOUNDS, data.sounds.size());
    WriteSoundEffects(out, data);
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_SEQUENCES, data.sequences.size());
    out.PutBytes(data.sequences.data(), data.sequences.size());
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_INSTRUMENTS, data.instruments.size());
    WriteInstruments(out, section, data);
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_OSCILLATORS, data.oscillators.size());
    WriteOscillators(out, data);
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_ENVELOPE, data.envelope.size());
    WriteEnvelope(out, data);
    PatchAudioTable(out, section, WOLF_BLOB_AUDIO_WAVES, data.waves.size());
    WriteWaves(out, section, data);
}

void WriteMaterialAnimation(Writer& out, size_t entry, const WolfAssets::MaterialAnimation& animation) {
    out.SetU32(entry + 4, static_cast<uint32_t>(out.Size()));
    for (const WolfAssets::TevColor& color : animation.registersByFrame) {
        for (int16_t channel : color) {
            out.PutU16(static_cast<uint16_t>(channel));
        }
    }
    out.SetU32(entry + 8, static_cast<uint32_t>(out.Size()));
    for (const WolfAssets::TexMatrixCenter& center : animation.texMatrixCenters) {
        out.PutF32(center.u);
        out.PutF32(center.v);
    }
    out.SetU32(entry + 12, static_cast<uint32_t>(out.Size()));
    for (const WolfAssets::TexMatrixFrame& frame : animation.texMatricesByFrame) {
        for (float value : { frame.scaleU, frame.scaleV, frame.rotationDegrees, frame.translateU, frame.translateV }) {
            out.PutF32(value);
        }
    }
}

void WriteTextureTrackValues(Writer& out, const WolfAssets::TextureTrack& track) {
    for (int16_t texture : track.textureByFrame) {
        out.PutU16(static_cast<uint16_t>(texture));
    }
    for (float offset : track.offsetByFrame) {
        out.PutF32(offset);
    }
    out.Align();
}

// Entries point at tracks and values written after them, so their offsets are patched once known.
void WriteTextureAnimations(Writer& out, const std::vector<WolfAssets::TextureAnimation>& animations,
                            NameTable& names) {
    out.PutU32(static_cast<uint32_t>(animations.size()));
    const size_t entries = out.Size();
    for (const WolfAssets::TextureAnimation& animation : animations) {
        out.PutU32(names.Add(animation.name));
        out.PutU16(animation.frameCount);
        out.PutU16(static_cast<uint16_t>(animation.tracks.size()));
        out.PutU32(0);
    }
    for (size_t i = 0; i < animations.size(); i++) {
        out.SetU32(entries + i * WOLF_BLOB_TEXTURE_ANIMATION_SIZE + 8, static_cast<uint32_t>(out.Size()));
        const size_t tracks = out.Size();
        for (const WolfAssets::TextureTrack& track : animations[i].tracks) {
            out.PutU16(static_cast<uint16_t>(track.material));
            out.PutU8(track.isPattern ? WOLF_TEXTURE_TRACK_PATTERN : WOLF_TEXTURE_TRACK_OFFSET);
            out.PutU8(0);
            out.PutU32(0);
        }
        for (size_t t = 0; t < animations[i].tracks.size(); t++) {
            out.SetU32(tracks + t * WOLF_BLOB_TEXTURE_TRACK_SIZE + 4, static_cast<uint32_t>(out.Size()));
            WriteTextureTrackValues(out, animations[i].tracks[t]);
        }
    }
}

void WriteClipSounds(Writer& out, const std::vector<Clip>& clips, NameTable& names) {
    const size_t countField = out.Size();
    uint32_t count = 0;
    out.PutU32(0);
    for (size_t clip = 0; clip < clips.size(); clip++) {
        for (const WolfAssets::ClipSound& sound : clips[clip].sounds) {
            out.PutU16(static_cast<uint16_t>(clip));
            out.PutU8(sound.volume);
            out.PutU8(0);
            out.PutF32(sound.frame);
            out.PutF32(sound.pitch);
            out.PutU32(names.Add(sound.sound));
            count++;
        }
    }
    out.SetU32(countField, count);
}

void WriteMaterialTevs(Writer& out, const Model& model) {
    for (const WolfAssets::Material& material : model.materials) {
        const WolfAssets::EnvLerpTev& tev = material.envLerp;
        out.PutU8(tev.isUsed ? WOLF_TEV_ENV_LERP : WOLF_TEV_PLAIN);
        out.PutU8(0);
        out.PutU16(static_cast<uint16_t>(tev.isUsed ? tev.envTexture : -1));
        out.PutU16(static_cast<uint16_t>(tev.isUsed ? tev.glowTexture : -1));
        out.PutU16(0);
        out.PutF32(tev.isUsed ? tev.envScale : 0.0f);
        out.PutBytes(tev.low, sizeof(tev.low));
        out.PutBytes(tev.high, sizeof(tev.high));
        out.PutBytes(tev.glow, sizeof(tev.glow));
    }
}

// Entries point at tracks written after them, so their offsets are patched once known.
void WriteMaterialAnimations(Writer& out, const WolfAssets::MaterialAnimations& animations) {
    out.PutU16(animations.colorFrameCount);
    out.PutU16(animations.texMatrixFrameCount);
    out.PutU8(animations.colorLoopMode);
    out.PutU8(animations.texMatrixLoopMode);
    out.PutU16(0);
    const size_t entries = out.Size();
    for (const WolfAssets::MaterialAnimation& animation : animations.materials) {
        out.PutU8(animation.animatedRegisterMask);
        out.PutU8(static_cast<uint8_t>(animation.texMatrixCenters.size()));
        out.PutU16(0);
        out.PutU32(0);
        out.PutU32(0);
        out.PutU32(0);
    }
    for (size_t i = 0; i < animations.materials.size(); i++) {
        WriteMaterialAnimation(out, entries + i * WOLF_BLOB_MATERIAL_ANIMATION_SIZE, animations.materials[i]);
    }
}

} // namespace

std::vector<uint8_t> Build(const Contents& contents) {
    const Model& model = *contents.model;
    std::vector<uint32_t> firstByMaterial;
    const std::vector<const Vertex*> vertices = GroupVerticesByMaterial(model, firstByMaterial);
    std::array<uint32_t, WOLF_BLOB_FIELD_COUNT> fields{};
    NameTable names;
    Writer out;

    out.PutBytes(WOLF_BLOB_MAGIC, 8);
    out.PutU32(WOLF_BLOB_VERSION);
    out.PutBytes(fields.data(), sizeof(fields));
    fields[WOLF_BLOB_VERTEX_COUNT] = static_cast<uint32_t>(vertices.size());
    fields[WOLF_BLOB_BONE_COUNT] = static_cast<uint32_t>(model.joints.size());
    fields[WOLF_BLOB_CLIP_COUNT] = static_cast<uint32_t>(contents.clips->size());
    fields[WOLF_BLOB_MATERIAL_COUNT] = static_cast<uint32_t>(model.materials.size());
    fields[WOLF_BLOB_TEXTURE_COUNT] = static_cast<uint32_t>(model.textures.size());

    fields[WOLF_BLOB_VERTICES] = static_cast<uint32_t>(out.Size());
    WriteVertices(out, vertices);
    fields[WOLF_BLOB_WEIGHTS] = static_cast<uint32_t>(out.Size());
    WriteWeights(out, vertices);
    fields[WOLF_BLOB_JOINTS] = static_cast<uint32_t>(out.Size());
    for (const WolfAssets::Joint& joint : model.joints) {
        out.PutU16(static_cast<uint16_t>(joint.parent));
        out.PutU16(joint.hasScaleCompensation ? WOLF_JOINT_SCALE_COMPENSATION : 0);
    }
    fields[WOLF_BLOB_INVERSE_BINDS] = static_cast<uint32_t>(out.Size());
    for (const WolfAssets::Joint& joint : model.joints) {
        for (float value : joint.inverseBind) {
            out.PutF32(value);
        }
    }
    fields[WOLF_BLOB_MATERIALS] = static_cast<uint32_t>(out.Size());
    WriteMaterials(out, model, firstByMaterial, names);
    fields[WOLF_BLOB_TEXTURES] = static_cast<uint32_t>(out.Size());
    WriteTextures(out, model, names);
    out.Align();
    fields[WOLF_BLOB_CLIPS] = static_cast<uint32_t>(out.Size());
    WriteClips(out, *contents.clips, names);
    fields[WOLF_BLOB_AUDIO] = static_cast<uint32_t>(out.Size());
    WriteSounds(out, *contents.sounds);
    out.Align();
    if (contents.materialAnimations != nullptr) {
        fields[WOLF_BLOB_MATERIAL_ANIMATIONS] = static_cast<uint32_t>(out.Size());
        WriteMaterialAnimations(out, *contents.materialAnimations);
        out.Align();
    }
    fields[WOLF_BLOB_TEXTURE_ANIMATIONS] = static_cast<uint32_t>(out.Size());
    WriteTextureAnimations(out, model.textureAnimations, names);
    fields[WOLF_BLOB_CLIP_SOUNDS] = static_cast<uint32_t>(out.Size());
    WriteClipSounds(out, *contents.clips, names);
    fields[WOLF_BLOB_MATERIAL_TEVS] = static_cast<uint32_t>(out.Size());
    WriteMaterialTevs(out, model);
    fields[WOLF_BLOB_NAMES] = static_cast<uint32_t>(out.Size());
    fields[WOLF_BLOB_NAMES_SIZE] = static_cast<uint32_t>(names.Bytes().size());
    out.PutBytes(names.Bytes().data(), names.Bytes().size());
    out.Align();
    fields[WOLF_BLOB_TOTAL_SIZE] = static_cast<uint32_t>(out.Size());

    for (size_t field = 0; field < fields.size(); field++) {
        out.SetU32(WOLF_BLOB_FIELDS_OFFSET + field * 4, fields[field]);
    }
    return out.Take();
}

// The header the SDK's packer gives a Blob resource: little-endian, custom, version 0, id 0xDEADBEEFDEADBEEF.
std::vector<uint8_t> WrapAsResource(const std::vector<uint8_t>& blob) {
    static const uint8_t kHeaderStart[] = { 0x00, 0x01, 0x00, 0x00, 'B',  'L',  'B',  'O',  0x00, 0x00,
                                            0x00, 0x00, 0xEF, 0xBE, 0xAD, 0xDE, 0xEF, 0xBE, 0xAD, 0xDE };
    Writer out;
    out.PutBytes(kHeaderStart, sizeof(kHeaderStart));
    while (out.Size() < kResourceHeaderSize) {
        out.PutU8(0);
    }
    out.PutU32(static_cast<uint32_t>(blob.size()));
    out.PutBytes(blob.data(), blob.size());
    return out.Take();
}

} // namespace WolfBlob
