#include "wolf_audio.h"

#include <stdlib.h>
#include <string.h>

// JMath::TRandom_fast_: JASSeqParser::cmdReg and Z2Calc::getRandom_0_1 each own one, seeded 0.
#define RANDOM_MULTIPLIER 0x19660Du
#define RANDOM_INCREMENT 0x3C6EF35Fu
#define FLOAT_ONE_BITS 0x3F800000u

WolfAudioBank gWolfAudio;
WolfSound* gSounds;
u32 gSoundCount;

static u32 sSequenceRandom;
static u32 sPropertyRandom;

typedef struct {
    const u8* bytes;
    u32 size;
} BlobView;

static u32 ReadU32(BlobView view, u32 offset) {
    if (offset > view.size || view.size - offset < 4) {
        return 0;
    }
    const u8* at = view.bytes + offset;
    return (u32)at[0] | ((u32)at[1] << 8) | ((u32)at[2] << 16) | ((u32)at[3] << 24);
}

static u16 ReadU16(BlobView view, u32 offset) {
    if (offset > view.size || view.size - offset < 2) {
        return 0;
    }
    return (u16)(view.bytes[offset] | (view.bytes[offset + 1] << 8));
}

static f32 ReadF32(BlobView view, u32 offset) {
    u32 bits = ReadU32(view, offset);
    f32 value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static bool IsInView(BlobView view, u32 offset, u32 count, u32 itemSize) {
    return offset <= view.size && count <= (view.size - offset) / (itemSize == 0 ? 1 : itemSize);
}

static u32 ReadTableCount(BlobView section, s32 table) {
    return ReadU32(section, (u32)table * 8);
}

static u32 ReadTableOffset(BlobView section, s32 table) {
    return ReadU32(section, (u32)table * 8 + 4);
}

static bool LoadEnvelope(BlobView section) {
    u32 count = ReadTableCount(section, WOLF_BLOB_AUDIO_ENVELOPE);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_ENVELOPE);
    if (!IsInView(section, offset, count, WOLF_BLOB_ENVELOPE_POINT_SIZE)) {
        return false;
    }
    gWolfAudio.envelope = calloc(count + 1, sizeof(WolfEnvPoint));
    if (gWolfAudio.envelope == NULL) {
        return false;
    }
    for (u32 i = 0; i < count; i++) {
        u32 entry = offset + i * WOLF_BLOB_ENVELOPE_POINT_SIZE;
        gWolfAudio.envelope[i].mode = (s16)ReadU16(section, entry);
        gWolfAudio.envelope[i].time = (s16)ReadU16(section, entry + 2);
        gWolfAudio.envelope[i].value = (s16)ReadU16(section, entry + 4);
    }
    gWolfAudio.envelopeCount = count;
    return true;
}

static const WolfEnvPoint* FindEnvelope(u32 index) {
    return index < gWolfAudio.envelopeCount ? &gWolfAudio.envelope[index] : NULL;
}

static bool LoadOscillators(BlobView section) {
    u32 count = ReadTableCount(section, WOLF_BLOB_AUDIO_OSCILLATORS);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_OSCILLATORS);
    if (!IsInView(section, offset, count, WOLF_BLOB_OSCILLATOR_SIZE)) {
        return false;
    }
    gWolfAudio.oscillators = calloc(count + 1, sizeof(WolfOscData));
    if (gWolfAudio.oscillators == NULL) {
        return false;
    }
    for (u32 i = 0; i < count; i++) {
        u32 entry = offset + i * WOLF_BLOB_OSCILLATOR_SIZE;
        WolfOscData* oscillator = &gWolfAudio.oscillators[i];
        oscillator->target = ReadU32(section, entry);
        oscillator->rate = ReadF32(section, entry + 4);
        oscillator->attack = FindEnvelope(ReadU32(section, entry + 8));
        oscillator->release = FindEnvelope(ReadU32(section, entry + 12));
        oscillator->scale = ReadF32(section, entry + 16);
        oscillator->vertex = ReadF32(section, entry + 20);
    }
    gWolfAudio.oscillatorCount = count;
    return true;
}

static const WolfOscData* FindOscillator(u32 index) {
    return index < gWolfAudio.oscillatorCount ? &gWolfAudio.oscillators[index] : NULL;
}

static bool LoadWaves(BlobView section) {
    u32 count = ReadTableCount(section, WOLF_BLOB_AUDIO_WAVES);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_WAVES);
    if (!IsInView(section, offset, count, WOLF_BLOB_WAVE_SIZE)) {
        return false;
    }
    gWolfAudio.waves = calloc(count + 1, sizeof(WolfWave));
    if (gWolfAudio.waves == NULL) {
        return false;
    }
    for (u32 i = 0; i < count; i++) {
        u32 entry = offset + i * WOLF_BLOB_WAVE_SIZE;
        WolfWave* wave = &gWolfAudio.waves[i];
        u32 sampleCount = ReadU32(section, entry + 16);
        u32 pcm = ReadU32(section, entry + 20);
        if (sampleCount == 0 || !IsInView(section, pcm, sampleCount, 2)) {
            return false;
        }
        wave->sampleRate = ReadF32(section, entry);
        wave->baseKey = section.bytes[entry + 4];
        wave->isLooping = section.bytes[entry + 5] != 0;
        wave->loopStart = ReadU32(section, entry + 8);
        wave->loopEnd = MIN(ReadU32(section, entry + 12), sampleCount);
        wave->sampleCount = sampleCount;
        wave->pcm = (const s16*)(section.bytes + pcm);
        wave->isLooping = wave->isLooping && wave->loopStart < wave->loopEnd;
    }
    gWolfAudio.waveCount = count;
    return true;
}

static void ReadRegion(BlobView section, u32 entry, WolfKeyRegion* region) {
    u32 wave = ReadU32(section, entry + 4);
    region->key = section.bytes[entry];
    region->release = ReadU16(section, entry + 2);
    region->wave = wave < gWolfAudio.waveCount ? (s32)wave : -1;
    region->volume = ReadF32(section, entry + 8);
    region->pitch = ReadF32(section, entry + 12);
    region->pan = ReadF32(section, entry + 16);
}

static bool ReadInstrument(BlobView section, u32 entry, WolfKeyRegion** nextRegion, WolfInstrument* instrument) {
    u32 regionCount = ReadU32(section, entry + 20);
    u32 regions = ReadU32(section, entry + 24);
    if (!IsInView(section, regions, regionCount, WOLF_BLOB_KEY_REGION_SIZE)) {
        return false;
    }
    instrument->bank = section.bytes[entry];
    instrument->program = section.bytes[entry + 1];
    instrument->isPercussion = section.bytes[entry + 2] != 0;
    instrument->volume = ReadF32(section, entry + 4);
    instrument->pitch = ReadF32(section, entry + 8);
    instrument->oscillators[0] = FindOscillator(ReadU32(section, entry + 12));
    instrument->oscillators[1] = FindOscillator(ReadU32(section, entry + 16));
    instrument->regionCount = regionCount;
    instrument->regions = *nextRegion;
    for (u32 i = 0; i < regionCount; i++) {
        ReadRegion(section, regions + i * WOLF_BLOB_KEY_REGION_SIZE, &(*nextRegion)[i]);
    }
    *nextRegion += regionCount;
    return true;
}

static u32 CountRegions(BlobView section, u32 offset, u32 count) {
    u32 total = 0;
    for (u32 i = 0; i < count; i++) {
        total += MIN(ReadU32(section, offset + i * WOLF_BLOB_INSTRUMENT_SIZE + 20), 0x100u);
    }
    return total;
}

static bool LoadInstruments(BlobView section) {
    u32 count = ReadTableCount(section, WOLF_BLOB_AUDIO_INSTRUMENTS);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_INSTRUMENTS);
    if (!IsInView(section, offset, count, WOLF_BLOB_INSTRUMENT_SIZE)) {
        return false;
    }
    gWolfAudio.instruments = calloc(count + 1, sizeof(WolfInstrument));
    gWolfAudio.regions = calloc(CountRegions(section, offset, count) + 1, sizeof(WolfKeyRegion));
    if (gWolfAudio.instruments == NULL || gWolfAudio.regions == NULL) {
        return false;
    }
    WolfKeyRegion* nextRegion = gWolfAudio.regions;
    for (u32 i = 0; i < count; i++) {
        u32 entry = offset + i * WOLF_BLOB_INSTRUMENT_SIZE;
        if (ReadU32(section, entry + 20) > 0x100u ||
            !ReadInstrument(section, entry, &nextRegion, &gWolfAudio.instruments[i])) {
            return false;
        }
    }
    gWolfAudio.instrumentCount = count;
    return true;
}

static bool LoadSequences(BlobView section) {
    u32 size = ReadTableCount(section, WOLF_BLOB_AUDIO_SEQUENCES);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_SEQUENCES);
    if (!IsInView(section, offset, size, 1)) {
        return false;
    }
    gWolfAudio.sequences = section.bytes + offset;
    gWolfAudio.sequenceSize = size;
    return true;
}

static bool IsVoiceName(const char* name) {
    return strstr(name, "_V_") != NULL;
}

static bool LoadSounds(BlobView section) {
    u32 count = ReadTableCount(section, WOLF_BLOB_AUDIO_SOUNDS);
    u32 offset = ReadTableOffset(section, WOLF_BLOB_AUDIO_SOUNDS);
    if (!IsInView(section, offset, count, WOLF_BLOB_SOUND_SIZE)) {
        return false;
    }
    gSounds = calloc(count + 1, sizeof(WolfSound));
    if (gSounds == NULL) {
        return false;
    }
    for (u32 i = 0; i < count; i++) {
        u32 entry = offset + i * WOLF_BLOB_SOUND_SIZE;
        WolfSound* sound = &gSounds[i];
        if (memchr(section.bytes + entry, '\0', WOLF_BLOB_SOUND_NAME_SIZE) == NULL) {
            return false;
        }
        memcpy(sound->name, section.bytes + entry, WOLF_BLOB_SOUND_NAME_SIZE);
        sound->sequenceStart = ReadU32(section, entry + WOLF_BLOB_SOUND_NAME_SIZE);
        sound->volume = ReadF32(section, entry + WOLF_BLOB_SOUND_NAME_SIZE + 4);
        sound->pitch = ReadF32(section, entry + WOLF_BLOB_SOUND_NAME_SIZE + 8);
        sound->randomBits = ReadU32(section, entry + WOLF_BLOB_SOUND_NAME_SIZE + 12);
        sound->isVoice = IsVoiceName(sound->name);
    }
    gSoundCount = count;
    return true;
}

// Assumes the blob outlives the bank: sequences and PCM point into it.
bool WolfAudio_Load(const u8* blob, u32 section, u32 blobSize) {
    if (section > blobSize || blobSize - section < WOLF_BLOB_AUDIO_HEADER_SIZE) {
        return false;
    }
    BlobView view = { blob + section, blobSize - section };
    memset(&gWolfAudio, 0, sizeof(gWolfAudio));
    bool isLoaded = LoadSounds(view) && LoadSequences(view) && LoadEnvelope(view) && LoadOscillators(view) &&
                    LoadWaves(view) && LoadInstruments(view);
    if (!isLoaded) {
        gSoundCount = 0;
    }
    return isLoaded;
}

const WolfInstrument* WolfAudio_FindInstrument(u16 bank, u16 program) {
    for (u32 i = 0; i < gWolfAudio.instrumentCount; i++) {
        const WolfInstrument* instrument = &gWolfAudio.instruments[i];
        if (instrument->bank == bank && instrument->program == program) {
            return instrument;
        }
    }
    return NULL;
}

static u32 AdvanceRandom(u32* state) {
    *state = *state * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    return *state;
}

u32 WolfAudio_NextRandom(void) {
    return AdvanceRandom(&sSequenceRandom);
}

f32 WolfAudio_RandomUnit(void) {
    u32 bits = (AdvanceRandom(&sPropertyRandom) >> 9) | FLOAT_ONE_BITS;
    f32 value;
    memcpy(&value, &bits, sizeof(value));
    return value - 1.0f;
}
