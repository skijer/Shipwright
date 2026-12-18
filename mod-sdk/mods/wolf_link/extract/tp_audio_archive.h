// The parts of a JAudio2 audio archive (.baa) a sound effect needs: its sequence, table entry, instruments and waves.
#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace TpAudio::Detail {

// Big-endian reads that yield 0 past the end, so malformed data never reads out of bounds.
class ByteView {
  public:
    ByteView() = default;
    ByteView(const uint8_t* data, size_t size) : data_(data), size_(size) {
    }

    size_t GetSize() const {
        return size_;
    }

    const uint8_t* GetData() const {
        return data_;
    }

    bool Contains(size_t offset, size_t length) const {
        return offset <= size_ && length <= size_ - offset;
    }

    ByteView Slice(size_t offset, size_t length) const {
        if (!Contains(offset, length)) {
            return {};
        }
        return { data_ + offset, length };
    }

    uint8_t ReadU8(size_t offset) const {
        return static_cast<uint8_t>(ReadBigEndian(offset, 1));
    }

    uint16_t ReadU16(size_t offset) const {
        return static_cast<uint16_t>(ReadBigEndian(offset, 2));
    }

    uint32_t ReadU24(size_t offset) const {
        return ReadBigEndian(offset, 3);
    }

    uint32_t ReadU32(size_t offset) const {
        return ReadBigEndian(offset, 4);
    }

    float ReadF32(size_t offset) const;
    std::string ReadString(size_t offset, size_t maxLength) const;

  private:
    uint32_t ReadBigEndian(size_t offset, size_t length) const {
        if (!Contains(offset, length)) {
            return 0;
        }
        uint32_t value = 0;
        for (size_t i = 0; i < length; i++) {
            value = (value << 8) | data_[offset + i];
        }
        return value;
    }

    const uint8_t* data_ = nullptr;
    size_t size_ = 0;
};

struct SoundId {
    uint8_t group;
    uint16_t index;
};

struct WaveKey {
    uint8_t waveSystem;
    uint16_t waveId;

    auto operator<=>(const WaveKey&) const = default;
};

struct Note {
    uint8_t bank;
    uint8_t program;
    int32_t key;
};

// JASOscillator::Point.
struct EnvelopePoint {
    int16_t mode;
    int16_t time;
    int16_t value;
};

// JASOscillator::Data; a table is an offset into the bank's ENVT chunk.
struct Oscillator {
    uint32_t target;
    float rate;
    uint32_t attackOffset;
    uint32_t releaseOffset;
    float scale;
    float vertex;
};

// JASBasicInst::TKeymap (highest key of the region) or JASDrumSet::TPerc (exact key), with its first velocity
// region: JASBNKParser keeps no other.
struct KeyRegion {
    uint8_t key;
    uint16_t waveId;
    float volume = 1.0f;
    float pitch = 1.0f;
    float pan = 0.5f;
    uint16_t release = 0;
};

struct Instrument {
    bool isPercussion = false;
    float volume = 1.0f;
    float pitch = 1.0f;
    // Indices into Bank::oscillators, -1 for none.
    std::array<int32_t, 2> oscillators = { -1, -1 };
    std::vector<KeyRegion> regions;
};

struct Bank {
    uint8_t waveSystem = 0;
    std::vector<Instrument> programs;
    std::vector<Oscillator> oscillators;
    ByteView envelopes;
};

enum class WaveFormat : uint8_t { Adpcm4 = 0, Adpcm2 = 1, Pcm8 = 2, Pcm16 = 3 };

struct WaveInfo {
    uint16_t archive;
    WaveFormat format;
    uint8_t baseKey;
    float sampleRate;
    uint32_t offset;
    uint32_t size;
    bool isLooping;
    uint32_t loopStart;
    uint32_t loopEnd;
    uint32_t sampleCount;
};

// JAUSoundTableItem with the type byte its group gives it.
struct SoundTableEntry {
    uint8_t type;
    uint8_t volume;
    uint32_t randomBits;
    float pitch;
};

struct SoundArchive {
    std::map<std::string, SoundId> soundEffects;
    // Keyed by (group << 16) | index, as the sound effect section of the BST holds them.
    std::map<uint32_t, SoundTableEntry> soundTable;
    ByteView soundEffectSequences;
    std::map<uint8_t, Bank> banks;
    std::vector<std::string> waveArchives;
    std::map<WaveKey, WaveInfo> waves;
};

// Assumes baa outlives archive: the sequence and envelope views point into it.
bool ParseSoundArchive(ByteView baa, SoundArchive& archive, std::string& error);
bool FindSequenceStart(const SoundArchive& archive, const std::string& soundName, uint32_t& start);
bool FindNoteWave(const SoundArchive& archive, const Note& note, WaveKey& wave);
// JASBNKParser::Ver0::getOscTableEndPtr: a table ends after its first point whose mode is past 10.
std::vector<EnvelopePoint> ReadEnvelope(ByteView envelopes, uint32_t offset);

} // namespace TpAudio::Detail
