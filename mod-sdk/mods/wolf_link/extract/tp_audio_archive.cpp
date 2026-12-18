// Parses Z2Sound.baa the way JAUAudioArcInterpreter, JAUSoundTable, JAUSoundNameTable, JASWSParser and JASBNKParser
// do.
#include "tp_audio_archive.h"

#include <array>
#include <cstring>
#include <utility>

namespace TpAudio::Detail {

namespace {

constexpr uint32_t MakeTag(const char (&text)[5]) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(text[0])) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(text[1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(text[2])) << 8) | static_cast<uint8_t>(text[3]);
}

struct ArchiveCommand {
    uint32_t tag;
    uint32_t argumentCount;
};

// 'bfca' is Z2's own command (Z2AudioArcLoader), the rest are JAUAudioArcInterpreter's.
constexpr std::array<ArchiveCommand, 15> ArchiveCommands = { {
    { MakeTag("ws  "), 3 },
    { MakeTag("bnk "), 2 },
    { MakeTag("bl_<"), 2 },
    { MakeTag(">_bl"), 0 },
    { MakeTag("bsc "), 2 },
    { MakeTag("bst "), 2 },
    { MakeTag("bstn"), 2 },
    { MakeTag("bms "), 3 },
    { MakeTag("bmsa"), 1 },
    { MakeTag("vbnk"), 2 },
    { MakeTag("dsqb"), 1 },
    { MakeTag("bsft"), 1 },
    { MakeTag("sect"), 1 },
    { MakeTag("bfca"), 1 },
    { MakeTag(">_AA"), 0 },
} };

// Z2SoundInfo::getSoundType: section 0 of the sound table holds the sound effects.
constexpr uint32_t SoundEffectSection = 0;
constexpr uint32_t SoundTableMagic = 0x42535420;
constexpr size_t OscillatorSize = 0x1C;
constexpr size_t EnvelopePointSize = 6;
constexpr int16_t LastEnvelopeMode = 10;
constexpr uint32_t MaxEnvelopePoints = 0x100;
constexpr size_t WaveArchiveNameLength = 0x70;
constexpr size_t SoundNameLength = 0x80;
// Ids are bytes or shorts in JAudio2, so no table holds more; this bounds the work a corrupt disc can cause.
constexpr uint32_t MaxByteIdCount = 0x100;
constexpr uint32_t MaxShortIdCount = 0x10000;

bool FindArgumentCount(uint32_t tag, uint32_t& count) {
    for (const ArchiveCommand& command : ArchiveCommands) {
        if (command.tag == tag) {
            count = command.argumentCount;
            return true;
        }
    }
    return false;
}

uint32_t LimitCount(uint32_t count, uint32_t limit) {
    return count < limit ? count : limit;
}

ByteView SliceSizedChunk(ByteView baa, uint32_t offset) {
    return baa.Slice(offset, baa.ReadU32(offset + 4));
}

void ParseSoundNames(ByteView names, SoundArchive& archive) {
    uint32_t root = names.ReadU32(12);
    uint32_t sectionCount = names.ReadU32(root);
    if (sectionCount <= SoundEffectSection) {
        return;
    }
    uint32_t section = names.ReadU32(root + 4 + 4 * SoundEffectSection);
    uint32_t groupCount = LimitCount(names.ReadU32(section), MaxByteIdCount);
    for (uint32_t group = 0; group < groupCount; group++) {
        uint32_t groupOffset = names.ReadU32(section + 8 + 4 * group);
        uint32_t itemCount = LimitCount(names.ReadU32(groupOffset), MaxShortIdCount);
        for (uint32_t item = 0; item < itemCount && archive.soundEffects.size() < MaxShortIdCount; item++) {
            std::string name = names.ReadString(names.ReadU32(groupOffset + 8 + 4 * item), SoundNameLength);
            archive.soundEffects[name] = { static_cast<uint8_t>(group), static_cast<uint16_t>(item) };
        }
    }
}

void ParseWaveSystem(ByteView wsys, uint8_t waveSystem, SoundArchive& archive) {
    uint32_t archiveTable = wsys.ReadU32(0x10);
    uint32_t controlTable = wsys.ReadU32(0x14);
    uint32_t groupCount = LimitCount(wsys.ReadU32(controlTable + 8), MaxShortIdCount);
    uint32_t waveBudget = MaxShortIdCount;
    for (uint32_t group = 0; group < groupCount && waveBudget > 0; group++) {
        uint32_t scene = wsys.ReadU32(controlTable + 12 + 4 * group);
        uint32_t control = wsys.ReadU32(scene + 12);
        uint32_t waveArchive = wsys.ReadU32(archiveTable + 8 + 4 * group);
        uint16_t archiveIndex = static_cast<uint16_t>(archive.waveArchives.size());
        archive.waveArchives.push_back(wsys.ReadString(waveArchive, WaveArchiveNameLength));
        uint32_t waveCount = LimitCount(wsys.ReadU32(control + 4), waveBudget);
        waveBudget -= waveCount;
        for (uint32_t i = 0; i < waveCount; i++) {
            uint16_t waveId = static_cast<uint16_t>(wsys.ReadU32(wsys.ReadU32(control + 8 + 4 * i)));
            uint32_t wave = wsys.ReadU32(waveArchive + 0x74 + 4 * i);
            WaveInfo info;
            info.archive = archiveIndex;
            info.format = static_cast<WaveFormat>(wsys.ReadU8(wave + 1));
            info.baseKey = wsys.ReadU8(wave + 2);
            info.sampleRate = wsys.ReadF32(wave + 4);
            info.offset = wsys.ReadU32(wave + 8);
            info.size = wsys.ReadU32(wave + 12);
            info.isLooping = wsys.ReadU32(wave + 0x10) != 0;
            info.loopStart = wsys.ReadU32(wave + 0x14);
            info.loopEnd = wsys.ReadU32(wave + 0x18);
            info.sampleCount = wsys.ReadU32(wave + 0x1C);
            archive.waves[{ waveSystem, waveId }] = info;
        }
    }
}

uint32_t FindBankChunk(ByteView ibnk, uint32_t tag) {
    uint32_t chunk = 0x20;
    while (ibnk.Contains(chunk, 8)) {
        if (ibnk.ReadU32(chunk) == tag) {
            return chunk;
        }
        uint32_t next = (chunk + 0xB + ibnk.ReadU32(chunk + 4)) & ~3u;
        if (next <= chunk) {
            return 0;
        }
        chunk = next;
    }
    return 0;
}

// JASBNKParser::Ver1 'Inst': oscillator indices, effects, key regions of velocity regions, then volume and pitch.
Instrument ParseInstrument(ByteView ibnk, uint32_t offset) {
    Instrument instrument;
    uint32_t cursor = offset + 4;
    uint32_t oscillatorCount = ibnk.ReadU32(cursor);
    for (uint32_t i = 0; i < oscillatorCount && i < instrument.oscillators.size(); i++) {
        instrument.oscillators[i] = static_cast<int32_t>(ibnk.ReadU32(cursor + 4 + 4 * i));
    }
    cursor += 4 + 4 * LimitCount(oscillatorCount, MaxByteIdCount);
    cursor += 4 + 4 * LimitCount(ibnk.ReadU32(cursor), MaxByteIdCount);
    uint32_t regionCount = LimitCount(ibnk.ReadU32(cursor), MaxByteIdCount);
    cursor += 4;
    for (uint32_t i = 0; i < regionCount && ibnk.Contains(cursor, 24); i++) {
        uint32_t velocityCount = LimitCount(ibnk.ReadU32(cursor + 4), MaxByteIdCount);
        KeyRegion region{};
        region.key = ibnk.ReadU8(cursor);
        region.waveId = static_cast<uint16_t>(ibnk.ReadU32(cursor + 12));
        region.volume = ibnk.ReadF32(cursor + 16);
        region.pitch = ibnk.ReadF32(cursor + 20);
        instrument.regions.push_back(region);
        cursor += 8 + 16 * velocityCount;
    }
    instrument.volume = ibnk.ReadF32(cursor);
    instrument.pitch = ibnk.ReadF32(cursor + 4);
    return instrument;
}

// 'Pmap': TPercData (volume, pitch, pan, release), effects, then velocity regions.
KeyRegion ParsePercussionKey(ByteView ibnk, uint32_t map, uint8_t key) {
    KeyRegion region;
    region.key = key;
    float volume = ibnk.ReadF32(map + 4);
    float pitch = ibnk.ReadF32(map + 8);
    region.pan = ibnk.ReadU8(map + 12) / 127.0f;
    region.release = ibnk.ReadU16(map + 14);
    uint32_t cursor = map + 0x10;
    cursor += 4 + 4 * LimitCount(ibnk.ReadU32(cursor), MaxByteIdCount);
    region.waveId = static_cast<uint16_t>(ibnk.ReadU32(cursor + 8));
    region.volume = volume * ibnk.ReadF32(cursor + 12);
    region.pitch = pitch * ibnk.ReadF32(cursor + 16);
    return region;
}

Instrument ParsePercussion(ByteView ibnk, uint32_t offset) {
    Instrument percussion;
    percussion.isPercussion = true;
    uint32_t keyCount = LimitCount(ibnk.ReadU32(offset + 4), MaxByteIdCount);
    for (uint32_t key = 0; key < keyCount; key++) {
        uint32_t map = ibnk.ReadU32(offset + 8 + 4 * key);
        if (map != 0) {
            percussion.regions.push_back(ParsePercussionKey(ibnk, map, static_cast<uint8_t>(key)));
        }
    }
    return percussion;
}

std::vector<Oscillator> ParseOscillators(ByteView ibnk, uint32_t chunk) {
    std::vector<Oscillator> oscillators;
    uint32_t count = LimitCount(ibnk.ReadU32(chunk + 8), MaxByteIdCount);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t entry = chunk + 12 + i * static_cast<uint32_t>(OscillatorSize);
        Oscillator oscillator;
        oscillator.target = ibnk.ReadU8(entry + 4);
        oscillator.rate = ibnk.ReadF32(entry + 8);
        oscillator.attackOffset = ibnk.ReadU32(entry + 12);
        oscillator.releaseOffset = ibnk.ReadU32(entry + 16);
        oscillator.scale = ibnk.ReadF32(entry + 20);
        oscillator.vertex = ibnk.ReadF32(entry + 24);
        oscillators.push_back(oscillator);
    }
    return oscillators;
}

bool ParseBank(ByteView ibnk, uint8_t waveSystem, SoundArchive& archive) {
    if (ibnk.ReadU32(0) != MakeTag("IBNK") || ibnk.ReadU32(12) != 1) {
        return false;
    }
    uint32_t list = FindBankChunk(ibnk, MakeTag("LIST"));
    uint32_t envelopes = FindBankChunk(ibnk, MakeTag("ENVT"));
    uint32_t oscillators = FindBankChunk(ibnk, MakeTag("OSCT"));
    if (list == 0 || envelopes == 0 || oscillators == 0) {
        return false;
    }
    Bank bank;
    bank.waveSystem = waveSystem;
    bank.envelopes = ibnk.Slice(envelopes + 8, ibnk.ReadU32(envelopes + 4));
    bank.oscillators = ParseOscillators(ibnk, oscillators);
    uint32_t programCount = LimitCount(ibnk.ReadU32(list + 8), MaxByteIdCount);
    bank.programs.resize(programCount);
    for (uint32_t program = 0; program < programCount; program++) {
        uint32_t offset = ibnk.ReadU32(list + 12 + 4 * program);
        if (offset == 0) {
            continue;
        }
        uint32_t kind = ibnk.ReadU32(offset);
        if (kind == MakeTag("Inst")) {
            bank.programs[program] = ParseInstrument(ibnk, offset);
        } else if (kind == MakeTag("Perc")) {
            bank.programs[program] = ParsePercussion(ibnk, offset);
        }
    }
    archive.banks[static_cast<uint8_t>(ibnk.ReadU32(8))] = std::move(bank);
    return true;
}

// JAUSoundTable::getData for every item of the sound effect section.
void ParseSoundTable(ByteView table, SoundArchive& archive) {
    if (table.ReadU32(0) != SoundTableMagic) {
        return;
    }
    uint32_t root = table.ReadU32(12);
    if (table.ReadU32(root) <= SoundEffectSection) {
        return;
    }
    uint32_t section = table.ReadU32(root + 4 + 4 * SoundEffectSection);
    uint32_t groupCount = LimitCount(table.ReadU32(section), MaxByteIdCount);
    for (uint32_t group = 0; group < groupCount; group++) {
        uint32_t groupOffset = table.ReadU32(section + 4 + 4 * group);
        uint32_t itemCount = LimitCount(table.ReadU32(groupOffset), MaxShortIdCount);
        for (uint32_t index = 0; index < itemCount && groupOffset != 0; index++) {
            uint32_t typeAndOffset = table.ReadU32(groupOffset + 8 + 4 * index);
            uint32_t item = typeAndOffset & 0xFFFFFF;
            SoundTableEntry entry = { static_cast<uint8_t>(typeAndOffset >> 24), table.ReadU8(item + 1),
                                      table.ReadU32(item + 4), table.ReadF32(item + 8) };
            archive.soundTable[(group << 16) | index] = entry;
        }
    }
}

bool ApplyArchiveCommand(ByteView baa, uint32_t tag, const uint32_t* arguments, SoundArchive& archive) {
    if (tag == MakeTag("ws  ")) {
        ParseWaveSystem(SliceSizedChunk(baa, arguments[1]), static_cast<uint8_t>(arguments[0]), archive);
    } else if (tag == MakeTag("bnk ")) {
        return ParseBank(SliceSizedChunk(baa, arguments[1]), static_cast<uint8_t>(arguments[0]), archive);
    } else if (tag == MakeTag("bsc ")) {
        archive.soundEffectSequences = baa.Slice(arguments[0], arguments[1] - arguments[0]);
    } else if (tag == MakeTag("bstn")) {
        ParseSoundNames(baa.Slice(arguments[0], arguments[1] - arguments[0]), archive);
    } else if (tag == MakeTag("bst ")) {
        ParseSoundTable(baa.Slice(arguments[0], arguments[1] - arguments[0]), archive);
    }
    return true;
}

} // namespace

float ByteView::ReadF32(size_t offset) const {
    uint32_t bits = ReadU32(offset);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

std::string ByteView::ReadString(size_t offset, size_t maxLength) const {
    std::string text;
    for (size_t i = offset; i < size_ && text.size() < maxLength && data_[i] != 0; i++) {
        text.push_back(static_cast<char>(data_[i]));
    }
    return text;
}

bool ParseSoundArchive(ByteView baa, SoundArchive& archive, std::string& error) {
    if (baa.ReadU32(0) != MakeTag("AA_<")) {
        error = "Z2Sound.baa is not a JAudio2 audio archive";
        return false;
    }
    size_t cursor = 4;
    while (baa.Contains(cursor, 4)) {
        uint32_t tag = baa.ReadU32(cursor);
        cursor += 4;
        if (tag == MakeTag(">_AA")) {
            break;
        }
        uint32_t argumentCount = 0;
        if (!FindArgumentCount(tag, argumentCount)) {
            error = "Z2Sound.baa has an unknown command";
            return false;
        }
        std::array<uint32_t, 3> arguments = {};
        for (uint32_t i = 0; i < argumentCount; i++) {
            arguments[i] = baa.ReadU32(cursor);
            cursor += 4;
        }
        if (!ApplyArchiveCommand(baa, tag, arguments.data(), archive)) {
            error = "Z2Sound.baa has an unreadable instrument bank";
            return false;
        }
    }
    if (archive.soundEffects.empty() || archive.soundEffectSequences.GetSize() == 0 || archive.waves.empty()) {
        error = "Z2Sound.baa lacks its sound names, sound effect sequences or wave systems";
        return false;
    }
    return true;
}

// JAUSeqCollection::getSeqData: a table per sound group, indexed by the sound's index.
bool FindSequenceStart(const SoundArchive& archive, const std::string& soundName, uint32_t& start) {
    auto found = archive.soundEffects.find(soundName);
    if (found == archive.soundEffects.end()) {
        return false;
    }
    ByteView collection = archive.soundEffectSequences;
    if (collection.ReadU16(0) != 0x5343 || found->second.group >= collection.ReadU16(2)) {
        return false;
    }
    uint32_t table = collection.ReadU32(8 + 4 * found->second.group);
    if (found->second.index >= collection.ReadU32(table)) {
        return false;
    }
    start = collection.ReadU32(table + 4 + 4 * found->second.index);
    return true;
}

// JASBasicInst::getParam takes the first region reaching the key, JASDrumSet::getParam the key itself.
bool FindNoteWave(const SoundArchive& archive, const Note& note, WaveKey& wave) {
    auto bank = archive.banks.find(note.bank);
    if (bank == archive.banks.end() || note.program >= bank->second.programs.size()) {
        return false;
    }
    const Instrument& instrument = bank->second.programs[note.program];
    for (const KeyRegion& region : instrument.regions) {
        bool isMatch = instrument.isPercussion ? note.key == region.key : note.key <= region.key;
        if (isMatch) {
            wave = { bank->second.waveSystem, region.waveId };
            return true;
        }
    }
    return false;
}

std::vector<EnvelopePoint> ReadEnvelope(ByteView envelopes, uint32_t offset) {
    std::vector<EnvelopePoint> points;
    for (uint32_t cursor = offset; points.size() < MaxEnvelopePoints; cursor += EnvelopePointSize) {
        if (!envelopes.Contains(cursor, EnvelopePointSize)) {
            return {};
        }
        EnvelopePoint point = { static_cast<int16_t>(envelopes.ReadU16(cursor)),
                                static_cast<int16_t>(envelopes.ReadU16(cursor + 2)),
                                static_cast<int16_t>(envelopes.ReadU16(cursor + 4)) };
        points.push_back(point);
        if (point.mode > LastEnvelopeMode) {
            return points;
        }
    }
    return {};
}

} // namespace TpAudio::Detail
