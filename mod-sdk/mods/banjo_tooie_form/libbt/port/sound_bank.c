#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "assets.h"
#include "../bk/bk.h"

/*
 * Banjo-Tooie's sound bank, as core1's sound player (func_80020790, func_8002039C) and core2's bank
 * cache (func_800E90D8) read it: a u16 group count, 18-byte group headers, then 0xD8-byte sound records
 * (envelope, key map, VADPCM loop and book); the samples follow at SAMPLES_ROM_START. Group 0 is the
 * sound effects, and sfx id FIRST_SOUND_ID + n plays record n. Every other group is the music
 * instrument its index names as a MIDI program, with one record per key range.
 */
#define BANK_ROM_START 0x1A14580u
#define SAMPLES_ROM_START 0x1A46560u
#define GROUP_HEADERS_OFFSET 0x8u
#define GROUP_HEADER_SIZE 0x12u
#define GROUP_SOUND_COUNT_OFFSET 0xEu
#define GROUP_FIRST_SOUND_OFFSET 0x10u
#define GROUP_BEND_RANGE_OFFSET 0xCu
#define GROUP_ZERO_HEADER_END 0x1Cu
#define RECORD_SIZE 0xD8u
#define FIRST_SOUND_ID 1001
#define MAX_SOUND_COUNT 1024u
/* The game's osAiSetFrequency(0x5622) in func_8001268C. */
#define SYNTHESIS_RATE 22050u
/* func_80020790 delays chained sounds by 0x8235 microseconds per step. */
#define DELAY_STEP_SECONDS (33333.0f / 1000000.0f)
#define MICROSECONDS_PER_SECOND 1000000.0f
#define SUSTAIN_FOREVER (-1)
#define INFINITE_LOOP (-1)
#define FULL_LEVEL 127.0f
#define CENTRE_PAN 64.0f
#define KEY_FLAG_NO_FINE_TUNE 0x20
#define CENTS_AT_UNITY_KEY 6000
#define CENTS_PER_KEY 100
#define CENTS_PER_OCTAVE 1200.0f

#define RECORD_ATTACK_TIME 0x00
#define RECORD_DECAY_TIME 0x04
#define RECORD_RELEASE_TIME 0x08
#define RECORD_ATTACK_LEVEL 0x0C
#define RECORD_DECAY_LEVEL 0x0D
#define RECORD_NEXT_LOW 0x10
#define RECORD_VELOCITY_MIN 0x10
#define RECORD_VELOCITY_MAX 0x11
#define RECORD_KEY_MIN 0x12
#define RECORD_KEY_MAX 0x13
#define RECORD_KEY_BASE 0x14
#define RECORD_DETUNE 0x15
#define RECORD_DELAY 0x11
#define RECORD_NEXT_HIGH 0x12
#define RECORD_KEY_FLAGS 0x13
#define RECORD_KEY 0x14
#define RECORD_FINE_TUNE 0x15
#define RECORD_SAMPLE_OFFSET 0x18
#define RECORD_SAMPLE_SIZE 0x1C
#define RECORD_LOOP_START 0x20
#define RECORD_LOOP_END 0x24
#define RECORD_LOOP_COUNT 0x28
#define RECORD_BOOK_ORDER 0x4C
#define RECORD_BOOK 0x50
#define RECORD_PREDICTOR_COUNT 0xD0
#define RECORD_PAN 0xD4
#define RECORD_VOLUME 0xD5

#define NEXT_HIGH_BITS 0xC0
#define VADPCM_FRAME_BYTES 9
#define VADPCM_FRAME_SAMPLES 16
#define VADPCM_VECTOR 8
#define VADPCM_ORDER 2
#define VADPCM_BOOK_ENTRIES 64
#define VADPCM_FRACTION_BITS 11

typedef struct DecodedSound {
    bool isDecoded;
    int16_t* samples;
    uint32_t sampleCount;
} DecodedSound;

typedef struct SoundBank {
    uint8_t* groups;
    uint32_t groupCount;
    uint8_t* records;
    uint8_t* sampleData;
    size_t sampleDataSize;
    uint32_t effectCount;
    uint32_t soundCount;
    DecodedSound* decoded;
} SoundBank;

static SoundBank bank;

static uint32_t AlignToWord(uint32_t value)
{
    return (value + 3u) & ~3u;
}

static int16_t ReadBigEndianS16(const uint8_t* bytes)
{
    return (int16_t)ReadBigEndian16(bytes);
}

static const uint8_t* GetRecord(uint32_t index)
{
    return bank.records + (size_t)index * RECORD_SIZE;
}

static uint32_t GetRecordsOffset(void)
{
    return AlignToWord(bank.groupCount * GROUP_HEADER_SIZE + GROUP_HEADERS_OFFSET);
}

static const uint8_t* GetGroup(uint32_t index)
{
    return bank.groups + GROUP_HEADERS_OFFSET + (size_t)index * GROUP_HEADER_SIZE;
}

static uint32_t CountGroupedSounds(void)
{
    uint32_t count = 0;
    for (uint32_t index = 0; index < bank.groupCount; index++) {
        const uint8_t* group = GetGroup(index);
        uint32_t end = (uint32_t)ReadBigEndian16(group + GROUP_FIRST_SOUND_OFFSET) + ReadBigEndian16(group + GROUP_SOUND_COUNT_OFFSET);
        count = end > count ? end : count;
    }
    return count;
}

static bool CopyGroups(const uint8_t* rom, uint32_t byteOrder)
{
    uint8_t header[GROUP_ZERO_HEADER_END];
    CopyRomBigEndian(header, rom, BANK_ROM_START, sizeof(header), byteOrder);
    bank.groupCount = ReadBigEndian16(header);
    if (bank.groupCount == 0) {
        return false;
    }
    bank.groups = malloc(GetRecordsOffset());
    if (bank.groups == NULL) {
        return false;
    }
    CopyRomBigEndian(bank.groups, rom, BANK_ROM_START, GetRecordsOffset(), byteOrder);
    bank.effectCount = ReadBigEndian16(GetGroup(0) + GROUP_SOUND_COUNT_OFFSET);
    bank.soundCount = CountGroupedSounds();
    return true;
}

static bool CopyRecords(const uint8_t* rom, size_t romSize, uint32_t byteOrder)
{
    if (!CopyGroups(rom, byteOrder) || bank.effectCount == 0 || bank.soundCount > MAX_SOUND_COUNT) {
        return false;
    }
    uint32_t recordsOffset = GetRecordsOffset();
    size_t recordsSize = (size_t)bank.soundCount * RECORD_SIZE;
    if (BANK_ROM_START + recordsOffset + recordsSize > SAMPLES_ROM_START || SAMPLES_ROM_START > romSize) {
        return false;
    }
    bank.records = malloc(recordsSize);
    if (bank.records == NULL) {
        return false;
    }
    CopyRomBigEndian(bank.records, rom, BANK_ROM_START + recordsOffset, recordsSize, byteOrder);
    return true;
}

static bool CopySampleData(const uint8_t* rom, size_t romSize, uint32_t byteOrder)
{
    size_t end = 0;
    for (uint32_t index = 0; index < bank.soundCount; index++) {
        const uint8_t* record = GetRecord(index);
        size_t soundEnd = (size_t)ReadBigEndian32(record + RECORD_SAMPLE_OFFSET) + ReadBigEndian32(record + RECORD_SAMPLE_SIZE);
        end = soundEnd > end ? soundEnd : end;
    }
    bank.sampleDataSize = AlignToWord((uint32_t)end);
    if (SAMPLES_ROM_START + bank.sampleDataSize > romSize) {
        return false;
    }
    bank.sampleData = malloc(bank.sampleDataSize);
    if (bank.sampleData == NULL) {
        return false;
    }
    CopyRomBigEndian(bank.sampleData, rom, SAMPLES_ROM_START, bank.sampleDataSize, byteOrder);
    return true;
}

bool LoadSoundBank(const uint8_t* rom, size_t romSize, uint32_t byteOrder)
{
    FreeSoundBank();
    if (!CopyRecords(rom, romSize, byteOrder) || !CopySampleData(rom, romSize, byteOrder)) {
        FreeSoundBank();
        return false;
    }
    bank.decoded = calloc(bank.soundCount, sizeof(DecodedSound));
    if (bank.decoded == NULL) {
        FreeSoundBank();
        return false;
    }
    return true;
}

void FreeSoundBank(void)
{
    if (bank.decoded != NULL) {
        for (uint32_t index = 0; index < bank.soundCount; index++) {
            free(bank.decoded[index].samples);
        }
    }
    free(bank.decoded);
    free(bank.groups);
    free(bank.records);
    free(bank.sampleData);
    memset(&bank, 0, sizeof(bank));
}

static void DecodeVadpcmFrame(const uint8_t* frame, const int16_t* book, int32_t predictorCount, int16_t history[VADPCM_VECTOR], int16_t* out)
{
    int32_t scale = 1 << (frame[0] >> 4);
    int32_t predictor = frame[0] & 0xF;
    if (predictor >= predictorCount) {
        predictor = 0;
    }
    const int16_t* coefficients = book + predictor * VADPCM_ORDER * VADPCM_VECTOR;
    for (int32_t half = 0; half < 2; half++) {
        int32_t residuals[VADPCM_VECTOR];
        for (int32_t index = 0; index < VADPCM_VECTOR; index++) {
            uint8_t packed = frame[1 + half * 4 + index / 2];
            int32_t nibble = (index % 2 == 0) ? (packed >> 4) : (packed & 0xF);
            residuals[index] = (nibble >= 8 ? nibble - 16 : nibble) * scale;
        }
        int16_t* vector = out + half * VADPCM_VECTOR;
        for (int32_t index = 0; index < VADPCM_VECTOR; index++) {
            int32_t sum = coefficients[index] * history[VADPCM_VECTOR - 2] + coefficients[VADPCM_VECTOR + index] * history[VADPCM_VECTOR - 1];
            for (int32_t earlier = 0; earlier < index; earlier++) {
                sum += coefficients[VADPCM_VECTOR + index - earlier - 1] * residuals[earlier];
            }
            sum += residuals[index] << VADPCM_FRACTION_BITS;
            int32_t sample = sum >> VADPCM_FRACTION_BITS;
            vector[index] = (int16_t)(sample > INT16_MAX ? INT16_MAX : (sample < INT16_MIN ? INT16_MIN : sample));
        }
        memcpy(history, vector, sizeof(int16_t) * VADPCM_VECTOR);
    }
}

static bool DecodeSound(const uint8_t* record, DecodedSound* out)
{
    uint32_t offset = ReadBigEndian32(record + RECORD_SAMPLE_OFFSET);
    uint32_t size = ReadBigEndian32(record + RECORD_SAMPLE_SIZE);
    int32_t order = (int32_t)ReadBigEndian32(record + RECORD_BOOK_ORDER);
    int32_t predictorCount = (int32_t)ReadBigEndian32(record + RECORD_PREDICTOR_COUNT);
    if (order != VADPCM_ORDER || predictorCount <= 0 || predictorCount * VADPCM_ORDER * VADPCM_VECTOR > VADPCM_BOOK_ENTRIES ||
        (size_t)offset + size > bank.sampleDataSize) {
        return false;
    }
    int16_t book[VADPCM_BOOK_ENTRIES];
    for (int32_t index = 0; index < VADPCM_BOOK_ENTRIES; index++) {
        book[index] = ReadBigEndianS16(record + RECORD_BOOK + index * 2);
    }
    uint32_t frameCount = size / VADPCM_FRAME_BYTES;
    out->samples = malloc(sizeof(int16_t) * VADPCM_FRAME_SAMPLES * (frameCount > 0 ? frameCount : 1));
    if (out->samples == NULL) {
        return false;
    }
    int16_t history[VADPCM_VECTOR] = { 0 };
    for (uint32_t frame = 0; frame < frameCount; frame++) {
        const uint8_t* bytes = bank.sampleData + offset + frame * VADPCM_FRAME_BYTES;
        DecodeVadpcmFrame(bytes, book, predictorCount, history, out->samples + frame * VADPCM_FRAME_SAMPLES);
    }
    out->sampleCount = frameCount * VADPCM_FRAME_SAMPLES;
    return true;
}

static const DecodedSound* GetDecodedSound(uint32_t index)
{
    DecodedSound* sound = &bank.decoded[index];
    if (!sound->isDecoded) {
        sound->isDecoded = true;
        if (!DecodeSound(GetRecord(index), sound)) {
            LogMessage(BT_LOG_DEBUG, "sound %d could not be decoded", FIRST_SOUND_ID + (int32_t)index);
        }
    }
    return sound;
}

/* alCents2Ratio, as func_8002039C applies the record's key and fine tune. */
static float CalculateKeyPitchRatio(const uint8_t* record)
{
    int32_t cents = record[RECORD_KEY] * CENTS_PER_KEY - CENTS_AT_UNITY_KEY;
    if ((record[RECORD_KEY_FLAGS] & KEY_FLAG_NO_FINE_TUNE) == 0) {
        cents += (int8_t)record[RECORD_FINE_TUNE];
    }
    return powf(2.0f, (float)cents / CENTS_PER_OCTAVE);
}

static float ToSeconds(int32_t microseconds)
{
    return (float)microseconds / MICROSECONDS_PER_SECOND;
}

static void ReadSoundRecord(const uint8_t* record, BtSound* out)
{
    int32_t decayTime = (int32_t)ReadBigEndian32(record + RECORD_DECAY_TIME);
    int32_t loopCount = (int32_t)ReadBigEndian32(record + RECORD_LOOP_COUNT);
    int32_t next = record[RECORD_NEXT_LOW] + ((record[RECORD_NEXT_HIGH] & NEXT_HIGH_BITS) << 2);
    out->sampleRate = SYNTHESIS_RATE;
    out->pitchRatio = CalculateKeyPitchRatio(record);
    out->gain = record[RECORD_VOLUME] / FULL_LEVEL;
    out->pan = (record[RECORD_PAN] - CENTRE_PAN) / CENTRE_PAN;
    out->attackSeconds = ToSeconds((int32_t)ReadBigEndian32(record + RECORD_ATTACK_TIME));
    out->attackLevel = record[RECORD_ATTACK_LEVEL] / FULL_LEVEL;
    out->decaySeconds = decayTime == SUSTAIN_FOREVER ? -1.0f : ToSeconds(decayTime);
    out->decayLevel = record[RECORD_DECAY_LEVEL] / FULL_LEVEL;
    out->releaseSeconds = ToSeconds((int32_t)ReadBigEndian32(record + RECORD_RELEASE_TIME));
    out->isLooping = loopCount == INFINITE_LOOP;
    out->loopStart = ReadBigEndian32(record + RECORD_LOOP_START);
    out->loopEnd = ReadBigEndian32(record + RECORD_LOOP_END);
    out->delaySeconds = record[RECORD_DELAY] * DELAY_STEP_SECONDS;
    out->nextSoundId = next != 0 ? FIRST_SOUND_ID - 1 + next : 0;
}

static bool DescribeDecodedSound(uint32_t index, const DecodedSound* decoded, BtSound* outSound)
{
    if (decoded->samples == NULL || decoded->sampleCount == 0) {
        return false;
    }
    memset(outSound, 0, sizeof(*outSound));
    ReadSoundRecord(GetRecord(index), outSound);
    outSound->samples = decoded->samples;
    outSound->sampleCount = decoded->sampleCount;
    bool hasLoopInsideSamples = outSound->loopStart < outSound->loopEnd && outSound->loopEnd <= outSound->sampleCount;
    if (!hasLoopInsideSamples) {
        outSound->loopStart = 0;
        outSound->loopEnd = outSound->sampleCount;
    }
    return true;
}

bool bt_get_sound(int32_t soundId, BtSound* outSound)
{
    if (IsBkSoundId(soundId)) {
        return GetBkSound(soundId, outSound);
    }
    int32_t index = soundId - FIRST_SOUND_ID;
    if (bank.records == NULL || index < 0 || (uint32_t)index >= bank.effectCount) {
        return false;
    }
    return DescribeDecodedSound((uint32_t)index, GetDecodedSound((uint32_t)index), outSound);
}

static bool IsProgramInBank(int32_t program)
{
    return bank.groups != NULL && program > 0 && (uint32_t)program < bank.groupCount;
}

bool DecodeInstrument(int32_t program)
{
    if (!IsProgramInBank(program)) {
        return false;
    }
    const uint8_t* group = GetGroup((uint32_t)program);
    uint32_t first = ReadBigEndian16(group + GROUP_FIRST_SOUND_OFFSET);
    uint32_t count = ReadBigEndian16(group + GROUP_SOUND_COUNT_OFFSET);
    for (uint32_t index = first; index < first + count && index < bank.soundCount; index++) {
        GetDecodedSound(index);
    }
    return true;
}

static bool IsInRange(const uint8_t* record, int32_t key, int32_t velocity)
{
    return key >= record[RECORD_KEY_MIN] && key <= record[RECORD_KEY_MAX] && velocity >= record[RECORD_VELOCITY_MIN] &&
           velocity <= record[RECORD_VELOCITY_MAX];
}

/* Reads only what DecodeInstrument decoded, so the host's audio thread may call it. */
bool GetInstrumentSound(int32_t program, int32_t key, int32_t velocity, InstrumentSound* out)
{
    if (!IsProgramInBank(program)) {
        return false;
    }
    const uint8_t* group = GetGroup((uint32_t)program);
    uint32_t first = ReadBigEndian16(group + GROUP_FIRST_SOUND_OFFSET);
    uint32_t count = ReadBigEndian16(group + GROUP_SOUND_COUNT_OFFSET);
    for (uint32_t index = first; index < first + count && index < bank.soundCount; index++) {
        const uint8_t* record = GetRecord(index);
        if (!IsInRange(record, key, velocity) || !bank.decoded[index].isDecoded ||
            !DescribeDecodedSound(index, &bank.decoded[index], &out->sound)) {
            continue;
        }
        out->sound.pitchRatio = 1.0f;
        out->sound.nextSoundId = 0;
        out->sound.delaySeconds = 0.0f;
        out->keyBase = record[RECORD_KEY_BASE];
        out->detuneCents = (int8_t)record[RECORD_DETUNE];
        out->bendRangeCents = (int16_t)ReadBigEndian16(group + GROUP_BEND_RANGE_OFFSET);
        return true;
    }
    return false;
}

bool bt_get_instrument_note(int32_t program, int32_t key, int32_t velocity, BtSound* outSound)
{
    InstrumentSound instrument;
    if (!DecodeInstrument(program) || !GetInstrumentSound(program, key, velocity, &instrument)) {
        return false;
    }
    *outSound = instrument.sound;
    int32_t cents = (key - instrument.keyBase) * CENTS_PER_KEY + instrument.detuneCents;
    outSound->pitchRatio = powf(2.0f, (float)cents / CENTS_PER_OCTAVE);
    return true;
}
