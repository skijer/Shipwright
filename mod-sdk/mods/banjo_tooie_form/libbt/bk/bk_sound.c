#include "../port/generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bk.h"
#include "../port/assets.h"

/*
 * Banjo-Kazooie's sound effect bank (USA 1.0): an N64 ALBankFile whose one instrument lists the sounds by sfx id.
 * ALSound: envelope, key map and wave table offsets, then u8 pan and u8 volume. ALEnvelope: attack, decay and
 * release times in microseconds, attack and decay volumes. ALWaveTable: base, length, type, then the loop and the
 * ADPCM book.
 */
#define SFX_CTL_OFFSET 0xD846C0u
#define SFX_CTL_SIZE 0x10DF0u
#define SFX_TBL_OFFSET 0xD954B0u
#define BANK_FILE_REVISION 0x4231
#define MAX_SOUND_COUNT 1024u
#define WAVE_ADPCM 0
#define WAVE_RAW16 1
#define ADPCM_FRAME_BYTES 9
#define ADPCM_FRAME_SAMPLES 16
#define ADPCM_HALF 8
#define ADPCM_ORDER_MAX 8
#define ADPCM_PREDICTORS_MAX 16
#define ADPCM_COEFFICIENT_ONE 2048
#define FULL_LEVEL 127.0f
#define CENTRE_PAN 64.0f
#define MIDDLE_C_CENTS 6000
#define CENTS_PER_OCTAVE 1200.0f
#define MICROSECONDS_PER_SECOND 1000000.0f
#define SUSTAIN_FOREVER (-1)
#define INFINITE_LOOP 0xFFFFFFFFu

typedef struct AdpcmTable {
    int32_t order;
    /* [predictor][output sample][order previous samples + 8 frame inputs], as vadpcm_dec builds it. */
    int32_t rows[ADPCM_PREDICTORS_MAX][ADPCM_HALF][ADPCM_ORDER_MAX + ADPCM_HALF];
} AdpcmTable;

typedef struct DecodedBkSound {
    bool isDecoded;
    int16_t* samples;
    uint32_t sampleCount;
} DecodedBkSound;

typedef struct BkSoundBank {
    const uint8_t* ctl;
    const uint8_t* tbl;
    uint32_t tblSize;
    uint32_t sampleRate;
    uint32_t instrumentOffset;
    uint16_t soundCount;
    bool isOpen;
    DecodedBkSound decoded[MAX_SOUND_COUNT];
} BkSoundBank;

static BkSoundBank* bkBank;

static bool IsInside(uint32_t offset, uint32_t size, uint32_t limit)
{
    return offset <= limit && size <= limit - offset;
}

static bool OpenBank(BkSoundBank* bank)
{
    size_t romSize;
    const uint8_t* rom = GetBkRom(&romSize);
    if (rom == NULL || !IsInside(SFX_CTL_OFFSET, SFX_CTL_SIZE, (uint32_t)romSize) || SFX_TBL_OFFSET >= romSize) {
        return false;
    }
    bank->ctl = rom + SFX_CTL_OFFSET;
    bank->tbl = rom + SFX_TBL_OFFSET;
    bank->tblSize = (uint32_t)romSize - SFX_TBL_OFFSET;
    if (ReadBigEndian16(bank->ctl) != BANK_FILE_REVISION) {
        return false;
    }
    uint32_t bankOffset = ReadBigEndian32(bank->ctl + 4);
    if (!IsInside(bankOffset, 16, SFX_CTL_SIZE)) {
        return false;
    }
    bank->sampleRate = ReadBigEndian32(bank->ctl + bankOffset + 4);
    bank->instrumentOffset = ReadBigEndian32(bank->ctl + bankOffset + 12);
    if (!IsInside(bank->instrumentOffset, 16, SFX_CTL_SIZE)) {
        return false;
    }
    bank->soundCount = ReadBigEndian16(bank->ctl + bank->instrumentOffset + 14);
    if (bank->soundCount > MAX_SOUND_COUNT) {
        bank->soundCount = MAX_SOUND_COUNT;
    }
    return IsInside(bank->instrumentOffset + 16, bank->soundCount * 4u, SFX_CTL_SIZE);
}

static BkSoundBank* GetBank(void)
{
    if (!IsBkRomLoaded()) {
        return NULL;
    }
    if (bkBank == NULL) {
        bkBank = calloc(1, sizeof(BkSoundBank));
        if (bkBank == NULL) {
            return NULL;
        }
        bkBank->isOpen = OpenBank(bkBank);
        if (!bkBank->isOpen) {
            LogMessage(BT_LOG_WARNING, "the Banjo-Kazooie sound bank could not be read");
        }
    }
    return bkBank->isOpen ? bkBank : NULL;
}

void FreeBkSounds(void)
{
    if (bkBank == NULL) {
        return;
    }
    for (uint32_t index = 0; index < MAX_SOUND_COUNT; index++) {
        free(bkBank->decoded[index].samples);
    }
    free(bkBank);
    bkBank = NULL;
}

static bool ReadAdpcmTable(const BkSoundBank* bank, uint32_t bookOffset, AdpcmTable* table)
{
    if (!IsInside(bookOffset, 8, SFX_CTL_SIZE)) {
        return false;
    }
    int32_t order = (int32_t)ReadBigEndian32(bank->ctl + bookOffset);
    int32_t predictors = (int32_t)ReadBigEndian32(bank->ctl + bookOffset + 4);
    const uint8_t* book = bank->ctl + bookOffset + 8;
    if (order < 1 || order > ADPCM_ORDER_MAX || predictors < 1 || predictors > ADPCM_PREDICTORS_MAX
        || !IsInside(bookOffset + 8, (uint32_t)(order * predictors * ADPCM_HALF * 2), SFX_CTL_SIZE)) {
        return false;
    }
    table->order = order;
    for (int32_t predictor = 0; predictor < predictors; predictor++) {
        int32_t (*rows)[ADPCM_ORDER_MAX + ADPCM_HALF] = table->rows[predictor];
        for (int32_t tap = 0; tap < order; tap++) {
            for (int32_t sample = 0; sample < ADPCM_HALF; sample++) {
                rows[sample][tap] = (int16_t)ReadBigEndian16(book + ((predictor * order + tap) * ADPCM_HALF + sample) * 2);
            }
        }
        for (int32_t sample = 1; sample < ADPCM_HALF; sample++) {
            rows[sample][order] = rows[sample - 1][order - 1];
        }
        rows[0][order] = ADPCM_COEFFICIENT_ONE;
        for (int32_t input = 1; input < ADPCM_HALF; input++) {
            for (int32_t sample = 0; sample < ADPCM_HALF; sample++) {
                rows[sample][input + order] = sample < input ? 0 : rows[sample - input][order];
            }
        }
    }
    return true;
}

static int16_t ClampSample(int32_t value)
{
    return (int16_t)(value < INT16_MIN ? INT16_MIN : (value > INT16_MAX ? INT16_MAX : value));
}

/* Floor division by 2048, the rounding vadpcm_dec's inner product uses. */
static int32_t ScaleDown(int32_t sum)
{
    return sum >= 0 ? sum / ADPCM_COEFFICIENT_ONE : -((-sum + ADPCM_COEFFICIENT_ONE - 1) / ADPCM_COEFFICIENT_ONE);
}

static void DecodeFrame(const uint8_t* frame, const AdpcmTable* table, int16_t* previous, int16_t* out)
{
    int32_t scale = 1 << (frame[0] >> 4);
    int32_t predictor = frame[0] & 0xF;
    int32_t order = table->order;
    int32_t inputs[ADPCM_ORDER_MAX + ADPCM_HALF];
    for (int32_t half = 0; half < 2; half++) {
        for (int32_t tap = 0; tap < order; tap++) {
            inputs[tap] = half == 0 ? previous[ADPCM_FRAME_SAMPLES - order + tap] : out[ADPCM_HALF - order + tap];
        }
        for (int32_t sample = 0; sample < ADPCM_HALF; sample++) {
            uint8_t packed = frame[1 + half * 4 + sample / 2];
            int32_t nibble = sample % 2 == 0 ? (packed >> 4) : (packed & 0xF);
            inputs[order + sample] = (nibble >= 8 ? nibble - 16 : nibble) * scale;
        }
        for (int32_t sample = 0; sample < ADPCM_HALF; sample++) {
            const int32_t* row = table->rows[predictor][sample];
            int32_t sum = 0;
            for (int32_t at = 0; at < order + ADPCM_HALF; at++) {
                sum += row[at] * inputs[at];
            }
            out[half * ADPCM_HALF + sample] = ClampSample(ScaleDown(sum));
        }
    }
    memcpy(previous, out, ADPCM_FRAME_SAMPLES * sizeof(int16_t));
}

static bool DecodeAdpcm(const BkSoundBank* bank, uint32_t base, uint32_t length, uint32_t bookOffset,
                        DecodedBkSound* out)
{
    static AdpcmTable table;
    int16_t previous[ADPCM_FRAME_SAMPLES] = { 0 };
    uint32_t frames = length / ADPCM_FRAME_BYTES;
    if (!ReadAdpcmTable(bank, bookOffset, &table)) {
        return false;
    }
    out->samples = malloc((size_t)frames * ADPCM_FRAME_SAMPLES * sizeof(int16_t));
    if (out->samples == NULL) {
        return false;
    }
    for (uint32_t frame = 0; frame < frames; frame++) {
        DecodeFrame(bank->tbl + base + frame * ADPCM_FRAME_BYTES, &table, previous,
                    out->samples + frame * ADPCM_FRAME_SAMPLES);
    }
    out->sampleCount = frames * ADPCM_FRAME_SAMPLES;
    return true;
}

static bool DecodeRaw16(const BkSoundBank* bank, uint32_t base, uint32_t length, DecodedBkSound* out)
{
    out->sampleCount = length / 2;
    out->samples = malloc(out->sampleCount * sizeof(int16_t));
    if (out->samples == NULL) {
        return false;
    }
    for (uint32_t sample = 0; sample < out->sampleCount; sample++) {
        out->samples[sample] = (int16_t)ReadBigEndian16(bank->tbl + base + sample * 2);
    }
    return true;
}

typedef struct SoundRecord {
    uint32_t envelope;
    uint32_t keyMap;
    uint32_t wave;
    uint8_t pan;
    uint8_t volume;
} SoundRecord;

static bool ReadSoundRecord(const BkSoundBank* bank, uint32_t index, SoundRecord* out)
{
    uint32_t soundOffset = ReadBigEndian32(bank->ctl + bank->instrumentOffset + 16 + index * 4u);
    if (!IsInside(soundOffset, 14, SFX_CTL_SIZE)) {
        return false;
    }
    out->envelope = ReadBigEndian32(bank->ctl + soundOffset);
    out->keyMap = ReadBigEndian32(bank->ctl + soundOffset + 4);
    out->wave = ReadBigEndian32(bank->ctl + soundOffset + 8);
    out->pan = bank->ctl[soundOffset + 12];
    out->volume = bank->ctl[soundOffset + 13];
    return IsInside(out->envelope, 14, SFX_CTL_SIZE) && IsInside(out->keyMap, 6, SFX_CTL_SIZE)
        && IsInside(out->wave, 20, SFX_CTL_SIZE);
}

static bool DecodeSound(const BkSoundBank* bank, const SoundRecord* record, DecodedBkSound* out)
{
    uint32_t base = ReadBigEndian32(bank->ctl + record->wave);
    uint32_t length = ReadBigEndian32(bank->ctl + record->wave + 4);
    uint8_t type = bank->ctl[record->wave + 8];
    if (!IsInside(base, length, bank->tblSize)) {
        return false;
    }
    if (type == WAVE_ADPCM) {
        return DecodeAdpcm(bank, base, length, ReadBigEndian32(bank->ctl + record->wave + 16), out);
    }
    return type == WAVE_RAW16 && DecodeRaw16(bank, base, length, out);
}

static float ToSeconds(int32_t microseconds)
{
    return (float)microseconds / MICROSECONDS_PER_SECOND;
}

static void ReadLoop(const BkSoundBank* bank, const SoundRecord* record, BtSound* out)
{
    uint32_t loopOffset = ReadBigEndian32(bank->ctl + record->wave + 12);
    out->loopStart = 0;
    out->loopEnd = out->sampleCount;
    if (loopOffset == 0 || !IsInside(loopOffset, 12, SFX_CTL_SIZE)) {
        return;
    }
    uint32_t start = ReadBigEndian32(bank->ctl + loopOffset);
    uint32_t end = ReadBigEndian32(bank->ctl + loopOffset + 4);
    out->isLooping = ReadBigEndian32(bank->ctl + loopOffset + 8) == INFINITE_LOOP;
    if (start < end && end <= out->sampleCount) {
        out->loopStart = start;
        out->loopEnd = end;
    }
}

/* The key map's base key and detune, as alCents2Ratio turns them into the play rate. */
static float ComputeKeyPitchRatio(const BkSoundBank* bank, const SoundRecord* record)
{
    int32_t keyBase = bank->ctl[record->keyMap + 4];
    int32_t detune = (int8_t)bank->ctl[record->keyMap + 5];
    return powf(2.0f, (keyBase * 100 + detune - MIDDLE_C_CENTS) / CENTS_PER_OCTAVE);
}

bool IsBkSoundId(int32_t soundId)
{
    return soundId >= BT_BK_SOUND_BASE;
}

bool GetBkSound(int32_t soundId, BtSound* outSound)
{
    BkSoundBank* bank = GetBank();
    uint32_t index = (uint32_t)(soundId - BT_BK_SOUND_BASE);
    SoundRecord record;
    memset(outSound, 0, sizeof(*outSound));
    if (bank == NULL || !IsBkSoundId(soundId) || index >= bank->soundCount || !ReadSoundRecord(bank, index, &record)) {
        return false;
    }
    DecodedBkSound* decoded = &bank->decoded[index];
    if (!decoded->isDecoded) {
        decoded->isDecoded = true;
        if (!DecodeSound(bank, &record, decoded)) {
            LogMessage(BT_LOG_DEBUG, "BK sound 0x%X could not be decoded", index);
        }
    }
    if (decoded->samples == NULL || decoded->sampleCount == 0) {
        return false;
    }
    int32_t decayTime = (int32_t)ReadBigEndian32(bank->ctl + record.envelope + 4);
    outSound->samples = decoded->samples;
    outSound->sampleCount = decoded->sampleCount;
    outSound->sampleRate = bank->sampleRate;
    outSound->pitchRatio = ComputeKeyPitchRatio(bank, &record);
    outSound->gain = record.volume / FULL_LEVEL;
    outSound->pan = (record.pan - CENTRE_PAN) / CENTRE_PAN;
    outSound->attackSeconds = ToSeconds((int32_t)ReadBigEndian32(bank->ctl + record.envelope));
    outSound->attackLevel = bank->ctl[record.envelope + 12] / FULL_LEVEL;
    outSound->decaySeconds = decayTime == SUSTAIN_FOREVER ? -1.0f : ToSeconds(decayTime);
    outSound->decayLevel = bank->ctl[record.envelope + 13] / FULL_LEVEL;
    outSound->releaseSeconds = ToSeconds((int32_t)ReadBigEndian32(bank->ctl + record.envelope + 8));
    ReadLoop(bank, &record, outSound);
    return true;
}
