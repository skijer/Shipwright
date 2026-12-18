// Sound name -> BSTN id -> sound effect sequence and BST entry; its notes -> IBNK instruments -> WSYS waves -> .aw.
#include "tp_audio.h"

#include "tp_audio_archive.h"
#include "tp_audio_sequence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace TpAudio {

namespace {

using Detail::ByteView;
using Detail::Note;
using Detail::SoundArchive;
using Detail::WaveFormat;
using Detail::WaveInfo;
using Detail::WaveKey;

constexpr const char* SoundArchivePath = "Audiores/Z2Sound.baa";
constexpr const char* WaveArchiveFolder = "Audiores/Waves/";
constexpr const char* SoundEffectPrefix = "Z2SE_";
// Z2SoundInfo: a type with bit 0x40 carries its volume, type 81 also its pitch and random bits.
constexpr uint8_t VolumeTypeBit = 0x40;
constexpr uint8_t FullSoundType = 81;
constexpr uint32_t UsedRandomBits = 0xF00000F0;

constexpr std::array<const char*, 69> WolfSoundNames = {
    "AL_TRANSFORM_A_TO_W",
    "AL_TRANSFORM_W_TO_A",
    "HIT_WOLFBITE",
    "WL_DIG_GROUND",
    "WL_INTO_WATER",
    "WL_OUTOF_WATER",
    "WL_RUN_L_DUMMY",
    "WL_RUN_R_DUMMY",
    "WL_SWIM",
    "WL_SWIM_DASH",
    "WL_V_ATTACK_L",
    "WL_V_ATTACK_POU_BITE",
    "WL_V_ATTACK_POU_ST",
    "WL_V_ATTACK_S",
    "WL_V_ATTACK_SPIN",
    "WL_V_ATTACK_THRUST",
    "WL_V_BITE_ATTACK",
    "WL_V_BITE_HANG",
    "WL_V_BITE_THROAT",
    "WL_V_BREATH_JUMP",
    "WL_V_BREATH_RUN",
    "WL_V_BREATH_SIT",
    "WL_V_BREATH_TIRED",
    "WL_V_BREATH_WAIT",
    "WL_V_BREATH_WALK",
    "WL_V_CATCHED",
    "WL_V_CATCHED_LOOP",
    "WL_V_DAMAGE",
    "WL_V_DAMAGE_ELEC",
    "WL_V_DAMAGE_FREEZE",
    "WL_V_DASH",
    "WL_V_DIE_WATER",
    "WL_V_DIE",
    "WL_V_ENTRANCE",
    "WL_V_FAILED",
    "WL_V_FALL_MAGMA",
    "WL_V_FALL_QUICKSAND",
    "WL_V_FALL_TO_RESTART",
    "WL_V_FOOTMISS",
    "WL_V_HOLD_MOUTH",
    "WL_V_HOLD_THROW",
    "WL_V_HOWL",
    "WL_V_LAND_DAMAGE",
    "WL_V_LOCK_JUMP",
    "WL_V_MD_SHOCK",
    "WL_V_NOSE",
    "WL_V_PUSH_ROCK",
    "WL_V_RESTART",
    "WL_V_ROAR",
    "WL_V_SLIP_CLIMB",
    "WL_V_SLIP_ROLL",
    "WL_V_SNIFF",
    "WL_V_TERRORED",
    "WL_V_THREAT",
    "WL_V_TURN_BACK",
    "WL_V_TW_PULL",
    "WL_V_YAWN",
    "WL_WALK_L_DUMMY",
    "WL_WALK_R_DUMMY",
    "WOLFATTACK_WIND_L",
    "WOLFATTACK_WIND_RUSH",
    "WOLFATTACK_WIND_S",
    "WOLFATTACK_WIND_SCREW",
    "WOLFATTACK_WIND_TAIL",
    "WOLF_BODYATTACK",
    "WOLF_SENSE_CLOSE",
    "WOLF_SENSE_OPEN",
    "WOLF_SENSE_OPEN_START",
    "WOLF_WIPE_OFF_WATER",
};

// daMidna_c's voices and foley, the sounds of her appearing and warping, and of her binding dome.
constexpr std::array<const char*, 48> MidnaSoundNames = {
    "MDN_HAND",
    "MDN_HAND_WTR",
    "MDN_HIP",
    "MDN_HIP_WTR",
    "MDN_LAND",
    "MDN_LAND_WTR",
    "MDN_LEG",
    "MDN_LEG_WTR",
    "MDN_HAIR_CL",
    "MDN_HAIR_LEAD",
    "MDN_HAIR_OP",
    "MDN_MV",
    "MDN_V_CLINGST",
    "MDN_V_DOOROP",
    "MDN_V_ENTRANCE",
    "MDN_V_FLY_OUT",
    "MDN_V_HIP",
    "MDN_V_HIT",
    "MDN_V_LEADSWAIT",
    "MDN_V_LOOKABOUT_1",
    "MDN_V_LV_PANIC",
    "MDN_V_MGN_CATCH",
    "MDN_V_MGN_TAME",
    "MDN_V_MGN_THROW",
    "MDN_V_ROPEFALTER",
    "MDN_V_ROPEWAIT_1",
    "MDN_V_ROPEWAIT_2",
    "MDN_V_SWAITA",
    "MDN_V_SWAITB_1",
    "MDN_V_SWAITB_3",
    "MDN_V_SWAITC",
    "MDN_V_SWAITD",
    "MDN_V_WAITD",
    "MDN_V_WAITTP",
    "MDN_V_WARP_LIFTUP",
    "MDN_V_WLDIEA",
    "MDN_V_WLSWIMDIE",
    "MDN_WARP_IN_TATE",
    "MDN_WARP_IN_YOKO",
    "MIDNA_APPEAR",
    "MIDNA_DISAPPEAR",
    "MIDNA_JUMP",
    "MIDNA_JUMP_FINISH",
    "MIDNA_V_APPEAR",
    "MDN_WARP_MAGIC",
    "MIDNA_BIND_AREA_OPEN",
    "MIDNA_BIND_AREA_SUS",
    "MIDNA_BIND_LOCK_ON",
};

// JAudio's fixed ADPCM predictor pairs, as Dusklight's dusk::audio::Adpcm4ToPcm16 decodes them.
constexpr std::array<int32_t, 16> AdpcmCoefficients1 = {
    0, 0x0800, 0, 0x0400, 0x1000, 0x0E00, 0x0C00, 0x1200, 0x1068, 0x12C0, 0x1400, 0x0800, 0x0400, -0x400, -0x400, -0x800
};
constexpr std::array<int32_t, 16> AdpcmCoefficients2 = { 0,      0,      0x0800, 0x0400, -0x0800, -0x0600,
                                                         -0x400, -0xA00, -0x8C8, -0x8FC, -0x0C00, -0x0800,
                                                         -0x400, 0x0400, 0,      0 };
constexpr uint32_t AdpcmFrameSize = 9;
constexpr uint32_t AdpcmFrameSamples = 16;

class WaveArchiveCache {
  public:
    WaveArchiveCache(WolfAssets::DiscReader& disc, const SoundArchive& archive) : disc_(disc), archive_(archive) {
    }

    const std::vector<uint8_t>* ReadArchive(uint16_t index) {
        auto cached = files_.find(index);
        if (cached != files_.end()) {
            return cached->second.empty() ? nullptr : &cached->second;
        }
        std::vector<uint8_t>& file = files_[index];
        if (index >= archive_.waveArchives.size() ||
            !disc_.ReadFile(WaveArchiveFolder + archive_.waveArchives[index], file)) {
            file.clear();
            return nullptr;
        }
        return file.empty() ? nullptr : &file;
    }

  private:
    WolfAssets::DiscReader& disc_;
    const SoundArchive& archive_;
    std::map<uint16_t, std::vector<uint8_t>> files_;
};

// A looping wave is stored only up to its loop end, so decoding stops where its frames do.
bool DecodeAdpcm4(ByteView data, uint32_t sampleCount, std::vector<int16_t>& pcm) {
    int32_t previous = 0;
    int32_t beforePrevious = 0;
    for (size_t frame = 0; pcm.size() < sampleCount; frame += AdpcmFrameSize) {
        if (!data.Contains(frame, AdpcmFrameSize)) {
            return !pcm.empty();
        }
        uint8_t header = data.ReadU8(frame);
        int32_t scale = 1 << (header >> 4);
        int32_t coefficient1 = AdpcmCoefficients1[header & 0xF];
        int32_t coefficient2 = AdpcmCoefficients2[header & 0xF];
        for (uint32_t i = 0; i < AdpcmFrameSamples && pcm.size() < sampleCount; i++) {
            uint8_t packed = data.ReadU8(frame + 1 + i / 2);
            int32_t nibble = (i % 2 == 0) ? packed >> 4 : packed & 0xF;
            if (nibble >= 8) {
                nibble -= 16;
            }
            int32_t predicted = nibble * scale * 2048 + coefficient1 * previous + coefficient2 * beforePrevious;
            int32_t sample = std::clamp(predicted >> 11, -32768, 32767);
            beforePrevious = previous;
            previous = sample;
            pcm.push_back(static_cast<int16_t>(sample));
        }
    }
    return true;
}

bool DecodePcm16(ByteView data, uint32_t sampleCount, std::vector<int16_t>& pcm) {
    if (!data.Contains(0, static_cast<size_t>(sampleCount) * 2)) {
        return false;
    }
    for (uint32_t i = 0; i < sampleCount; i++) {
        pcm.push_back(static_cast<int16_t>(data.ReadU16(2 * i)));
    }
    return true;
}

bool DecodeWave(const std::vector<uint8_t>& file, const WaveInfo& wave, std::vector<int16_t>& pcm) {
    ByteView data = ByteView(file.data(), file.size()).Slice(wave.offset, wave.size);
    switch (wave.format) {
        case WaveFormat::Adpcm4:
            return DecodeAdpcm4(data, wave.sampleCount, pcm);
        case WaveFormat::Pcm16:
            return DecodePcm16(data, wave.sampleCount, pcm);
        default:
            return false;
    }
}

using InstrumentKey = std::pair<uint8_t, uint8_t>;

// Collects the instruments and waves a sound's notes can reach, whatever its random draws turn out to be.
class SoundCollector {
  public:
    explicit SoundCollector(const SoundArchive& archive) : archive_(archive) {
    }

    bool AddSound(const std::string& soundName, WolfAssets::SoundData& out) {
        uint32_t start = 0;
        auto id = archive_.soundEffects.find(SoundEffectPrefix + soundName);
        if (id == archive_.soundEffects.end() || !Detail::FindSequenceStart(archive_, id->first, start)) {
            return false;
        }
        for (const Note& note : Detail::CollectSoundNotes(archive_.soundEffectSequences, start)) {
            AddNote(note);
        }
        out.sounds.push_back(DescribeSound(soundName, start, (id->second.group << 16) | id->second.index));
        return true;
    }

    const std::set<InstrumentKey>& Instruments() const {
        return instruments_;
    }

    const std::set<WaveKey>& Waves() const {
        return waves_;
    }

  private:
    void AddNote(const Note& note) {
        auto bank = archive_.banks.find(note.bank);
        if (bank == archive_.banks.end() || note.program >= bank->second.programs.size()) {
            return;
        }
        instruments_.insert({ note.bank, note.program });
        WaveKey wave;
        if (Detail::FindNoteWave(archive_, note, wave) && archive_.waves.count(wave) != 0) {
            waves_.insert(wave);
        }
    }

    WolfAssets::SoundEffect DescribeSound(const std::string& soundName, uint32_t start, uint32_t tableKey) const {
        WolfAssets::SoundEffect sound = { soundName, start, 1.0f, 1.0f, 0 };
        auto entry = archive_.soundTable.find(tableKey);
        if (entry == archive_.soundTable.end()) {
            return sound;
        }
        if ((entry->second.type & VolumeTypeBit) != 0) {
            sound.volume = entry->second.volume / 127.0f;
        }
        if (entry->second.type == FullSoundType) {
            sound.pitch = entry->second.pitch;
            sound.randomBits = entry->second.randomBits & UsedRandomBits;
        }
        return sound;
    }

    const SoundArchive& archive_;
    std::set<InstrumentKey> instruments_;
    std::set<WaveKey> waves_;
};

// Converts each bank's oscillators and envelope tables once, as indices into the shared lists.
class InstrumentBuilder {
  public:
    InstrumentBuilder(const SoundArchive& archive, const std::map<WaveKey, int32_t>& waveIndices,
                      WolfAssets::SoundData& out)
        : archive_(archive), waveIndices_(waveIndices), out_(out) {
    }

    void Add(const InstrumentKey& key) {
        const Detail::Bank& bank = archive_.banks.at(key.first);
        const Detail::Instrument& source = bank.programs[key.second];
        WolfAssets::Instrument instrument = { key.first,  key.second, source.isPercussion, source.volume, source.pitch,
                                              { -1, -1 }, {} };
        for (size_t i = 0; i < source.oscillators.size(); i++) {
            instrument.oscillators[i] = FindOscillator(key.first, source.oscillators[i]);
        }
        for (const Detail::KeyRegion& region : source.regions) {
            auto wave = waveIndices_.find({ bank.waveSystem, region.waveId });
            int32_t waveIndex = wave == waveIndices_.end() ? -1 : wave->second;
            instrument.regions.push_back(
                { region.key, waveIndex, region.volume, region.pitch, region.pan, region.release });
        }
        out_.instruments.push_back(std::move(instrument));
    }

  private:
    int32_t FindOscillator(uint8_t bankNumber, int32_t index) {
        const Detail::Bank& bank = archive_.banks.at(bankNumber);
        if (index < 0 || static_cast<size_t>(index) >= bank.oscillators.size()) {
            return -1;
        }
        auto known = oscillators_.find({ bankNumber, index });
        if (known != oscillators_.end()) {
            return known->second;
        }
        const Detail::Oscillator& source = bank.oscillators[static_cast<size_t>(index)];
        WolfAssets::Oscillator oscillator = { source.target,
                                              source.rate,
                                              FindEnvelope(bankNumber, source.attackOffset),
                                              FindEnvelope(bankNumber, source.releaseOffset),
                                              source.scale,
                                              source.vertex };
        int32_t added = static_cast<int32_t>(out_.oscillators.size());
        out_.oscillators.push_back(oscillator);
        oscillators_[{ bankNumber, index }] = added;
        return added;
    }

    int32_t FindEnvelope(uint8_t bankNumber, uint32_t offset) {
        auto known = envelopes_.find({ bankNumber, offset });
        if (known != envelopes_.end()) {
            return known->second;
        }
        std::vector<Detail::EnvelopePoint> points =
            Detail::ReadEnvelope(archive_.banks.at(bankNumber).envelopes, offset);
        int32_t added = points.empty() ? -1 : static_cast<int32_t>(out_.envelope.size());
        for (const Detail::EnvelopePoint& point : points) {
            out_.envelope.push_back({ point.mode, point.time, point.value });
        }
        envelopes_[{ bankNumber, offset }] = added;
        return added;
    }

    const SoundArchive& archive_;
    const std::map<WaveKey, int32_t>& waveIndices_;
    WolfAssets::SoundData& out_;
    std::map<std::pair<uint8_t, int32_t>, int32_t> oscillators_;
    std::map<std::pair<uint8_t, uint32_t>, int32_t> envelopes_;
};

// A looping wave is stored only up to its loop end, so its loop never reaches past the decoded samples.
bool AppendWave(const SoundArchive& archive, const WaveKey& key, WaveArchiveCache& files, WolfAssets::SoundData& out) {
    const WaveInfo& info = archive.waves.at(key);
    const std::vector<uint8_t>* file = files.ReadArchive(info.archive);
    WolfAssets::Wave wave = { info.sampleRate, info.baseKey, false, 0, 0, {} };
    if (file == nullptr || !DecodeWave(*file, info, wave.pcm) || wave.pcm.empty()) {
        return false;
    }
    uint32_t decoded = static_cast<uint32_t>(wave.pcm.size());
    wave.loopEnd = std::min(info.isLooping && info.loopEnd != 0 ? info.loopEnd : decoded, decoded);
    wave.isLooping = info.isLooping && info.loopStart < wave.loopEnd;
    wave.loopStart = wave.isLooping ? info.loopStart : 0;
    out.waves.push_back(std::move(wave));
    return true;
}

// Assumes baa outlives archive, whose sequence view points into it.
bool ReadSoundArchive(WolfAssets::DiscReader& disc, std::vector<uint8_t>& baa, SoundArchive& archive,
                      std::string& error) {
    if (!disc.ReadFile(SoundArchivePath, baa)) {
        error = std::string("cannot read ") + SoundArchivePath;
        return false;
    }
    return Detail::ParseSoundArchive(ByteView(baa.data(), baa.size()), archive, error);
}

} // namespace

bool ReadSoundNames(WolfAssets::DiscReader& disc, std::map<uint32_t, std::string>& out, std::string& error) {
    std::vector<uint8_t> baa;
    SoundArchive archive;
    if (!ReadSoundArchive(disc, baa, archive, error)) {
        return false;
    }
    const std::string prefix = SoundEffectPrefix;
    for (const auto& [name, id] : archive.soundEffects) {
        if (name.rfind(prefix, 0) == 0) {
            out[(static_cast<uint32_t>(id.group) << 16) | id.index] = name.substr(prefix.size());
        }
    }
    return true;
}

bool ReadWolfSounds(WolfAssets::DiscReader& disc, const std::vector<std::string>& extraNames,
                    WolfAssets::SoundData& out, std::string& error) {
    std::vector<uint8_t> baa;
    SoundArchive archive;
    if (!ReadSoundArchive(disc, baa, archive, error)) {
        return false;
    }
    std::set<std::string> names(WolfSoundNames.begin(), WolfSoundNames.end());
    names.insert(MidnaSoundNames.begin(), MidnaSoundNames.end());
    names.insert(extraNames.begin(), extraNames.end());
    out = {};
    SoundCollector collector(archive);
    for (const std::string& soundName : names) {
        collector.AddSound(soundName, out);
    }
    WaveArchiveCache files(disc, archive);
    std::map<WaveKey, int32_t> waveIndices;
    for (const WaveKey& key : collector.Waves()) {
        if (AppendWave(archive, key, files, out)) {
            waveIndices[key] = static_cast<int32_t>(out.waves.size() - 1);
        }
    }
    InstrumentBuilder instruments(archive, waveIndices, out);
    for (const InstrumentKey& key : collector.Instruments()) {
        instruments.Add(key);
    }
    const ByteView sequences = archive.soundEffectSequences;
    out.sequences.assign(sequences.GetData(), sequences.GetData() + sequences.GetSize());
    if (out.sounds.empty() || out.waves.empty()) {
        error = "no wolf sound found in the disc's audio data";
        return false;
    }
    return true;
}

} // namespace TpAudio
