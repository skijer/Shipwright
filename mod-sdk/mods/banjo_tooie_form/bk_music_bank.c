#include "bk_music_bank.h"

#include <stdlib.h>
#include <string.h>

#include "bk_bytes.h"
#include "bk_rom.h"

// musicInstruments_init: soundfont2's ctl and tbl in Banjo-Kazooie (USA 1.0); bankArray[0] holds the instruments.
#define CTL_ROM_START 0xEA3EB0u
#define TBL_ROM_START 0xEADE60u
#define BANK_FILE_REVISION 0x4231
#define PROGRAM_MAX 128
#define BANK_INSTRUMENT_COUNT 0x0
#define BANK_INSTRUMENTS 0xC
#define INSTRUMENT_SOUND_COUNT 0xE
#define INSTRUMENT_SOUNDS 0x10
#define SOUND_WAVETABLE 0x8
#define SOUND_PAN 0xC
#define SOUND_VOLUME 0xD
#define WAVETABLE_LENGTH 0x4
#define WAVETABLE_LOOP 0xC
#define WAVETABLE_BOOK 0x10
#define LOOP_STATE 0xC
#define BOOK_ENTRIES 0x8
#define ADPCM_FRAME_BYTES 9
#define ADPCM_FRAME_SAMPLES 16
#define ADPCM_VECTOR 8
#define ADPCM_ORDER 2
#define ADPCM_MAX_PREDICTORS 16
#define ADPCM_FRACTION_BITS 11

typedef struct VadpcmBook {
    int32_t predictorCount;
    int16_t coefficients[ADPCM_MAX_PREDICTORS][ADPCM_ORDER][ADPCM_VECTOR];
} VadpcmBook;

static BkInstrument sInstruments[PROGRAM_MAX];
static bool sIsTried[PROGRAM_MAX];

static const uint8_t* GetCtl(uint32_t offset) {
    uint32_t romSize = 0;
    const uint8_t* rom = BkRom_Get(&romSize);

    return (rom == NULL || CTL_ROM_START + offset >= TBL_ROM_START) ? NULL : rom + CTL_ROM_START + offset;
}

static const uint8_t* GetTbl(uint32_t offset, uint32_t length) {
    uint32_t romSize = 0;
    const uint8_t* rom = BkRom_Get(&romSize);

    return (rom == NULL || (uint64_t)TBL_ROM_START + offset + length > romSize) ? NULL : rom + TBL_ROM_START + offset;
}

static const uint8_t* FollowCtl(const uint8_t* at) {
    return GetCtl(BkBytes_U32(at));
}

static int16_t ClampSample(int32_t value) {
    return (int16_t)(value > INT16_MAX ? INT16_MAX : (value < INT16_MIN ? INT16_MIN : value));
}

// The RSP's ADPCM decoder: one 9-byte frame into 16 samples, predicting from the last two of history.
static void DecodeFrame(const uint8_t* frame, const VadpcmBook* book, int16_t history[ADPCM_VECTOR], int16_t* out) {
    const int32_t scale = 1 << (frame[0] >> 4);
    const int32_t predictor = (frame[0] & 0xF) % book->predictorCount;
    const int16_t(*coefficients)[ADPCM_VECTOR] = book->coefficients[predictor];

    for (int32_t half = 0; half < 2; half++) {
        int32_t residuals[ADPCM_VECTOR];
        int16_t* vector = out + half * ADPCM_VECTOR;

        for (int32_t index = 0; index < ADPCM_VECTOR; index++) {
            const uint8_t packed = frame[1 + half * 4 + index / 2];
            const int32_t nibble = (index % 2 == 0) ? (packed >> 4) : (packed & 0xF);

            residuals[index] = (nibble >= 8 ? nibble - 16 : nibble) * scale;
        }
        for (int32_t index = 0; index < ADPCM_VECTOR; index++) {
            int32_t sum =
                coefficients[0][index] * history[ADPCM_VECTOR - 2] + coefficients[1][index] * history[ADPCM_VECTOR - 1];

            for (int32_t earlier = 0; earlier < index; earlier++) {
                sum += coefficients[1][index - earlier - 1] * residuals[earlier];
            }
            sum += residuals[index] << ADPCM_FRACTION_BITS;
            vector[index] = ClampSample(sum >> ADPCM_FRACTION_BITS);
        }
        memcpy(history, vector, sizeof(int16_t) * ADPCM_VECTOR);
    }
}

static int16_t* DecodeFrames(const uint8_t* frames, uint32_t frameCount, const VadpcmBook* book,
                             int16_t history[ADPCM_VECTOR]) {
    int16_t* samples = malloc(sizeof(int16_t) * ADPCM_FRAME_SAMPLES * frameCount);

    for (uint32_t frame = 0; samples != NULL && frame < frameCount; frame++) {
        DecodeFrame(frames + frame * ADPCM_FRAME_BYTES, book, history, samples + frame * ADPCM_FRAME_SAMPLES);
    }
    return samples;
}

static bool ReadBook(const uint8_t* at, VadpcmBook* book) {
    const int32_t order = BkBytes_S32(at);

    book->predictorCount = BkBytes_S32(at + 4);
    if (order != ADPCM_ORDER || book->predictorCount <= 0 || book->predictorCount > ADPCM_MAX_PREDICTORS) {
        return false;
    }
    for (int32_t predictor = 0; predictor < book->predictorCount; predictor++) {
        for (int32_t index = 0; index < ADPCM_ORDER * ADPCM_VECTOR; index++) {
            const uint8_t* entry = at + BOOK_ENTRIES + ((predictor * ADPCM_ORDER * ADPCM_VECTOR) + index) * 2;

            book->coefficients[predictor][index / ADPCM_VECTOR][index % ADPCM_VECTOR] = BkBytes_S16(entry);
        }
    }
    return true;
}

// After the loop end the voice restarts the loop's frame from the state the loop stores, then skips to its start.
// The music instruments loop forever (count -1); none counts its loops.
static bool DecodeLoop(const uint8_t* loop, const uint8_t* frames, const VadpcmBook* book, BkWave* wave) {
    int16_t history[ADPCM_VECTOR];

    wave->loopStart = BkBytes_U32(loop);
    wave->loopEnd = BkBytes_U32(loop + 4);
    if (BkBytes_S32(loop + 8) == 0 || wave->loopStart >= wave->loopEnd || wave->loopEnd > wave->sampleCount) {
        return true;
    }
    for (int32_t index = 0; index < ADPCM_VECTOR; index++) {
        history[index] = BkBytes_S16(loop + LOOP_STATE + (ADPCM_VECTOR + index) * 2);
    }
    const uint32_t firstFrame = wave->loopStart / ADPCM_FRAME_SAMPLES;
    const uint32_t frameCount = (wave->loopEnd + ADPCM_FRAME_SAMPLES - 1) / ADPCM_FRAME_SAMPLES - firstFrame;
    int16_t* decoded = DecodeFrames(frames + firstFrame * ADPCM_FRAME_BYTES, frameCount, book, history);

    if (decoded == NULL) {
        return false;
    }
    const uint32_t skipped = wave->loopStart - firstFrame * ADPCM_FRAME_SAMPLES;

    memmove(decoded, decoded + skipped, sizeof(int16_t) * (wave->loopEnd - wave->loopStart));
    wave->loopSamples = decoded;
    return true;
}

static bool ReadWave(const uint8_t* wavetable, BkWave* wave) {
    const uint32_t length = BkBytes_U32(wavetable + WAVETABLE_LENGTH);
    const uint8_t* frames = GetTbl(BkBytes_U32(wavetable), length);
    const uint8_t* bookData = FollowCtl(wavetable + WAVETABLE_BOOK);
    VadpcmBook book;
    int16_t history[ADPCM_VECTOR] = { 0 };

    if (frames == NULL || bookData == NULL || !ReadBook(bookData, &book)) {
        return false;
    }
    wave->sampleCount = length / ADPCM_FRAME_BYTES * ADPCM_FRAME_SAMPLES;
    wave->samples = DecodeFrames(frames, length / ADPCM_FRAME_BYTES, &book, history);
    if (wave->samples == NULL) {
        return false;
    }
    const uint8_t* loop = BkBytes_U32(wavetable + WAVETABLE_LOOP) == 0 ? NULL : FollowCtl(wavetable + WAVETABLE_LOOP);

    return loop == NULL || DecodeLoop(loop, frames, &book, wave);
}

static bool ReadSound(const uint8_t* at, BkSound* sound) {
    const uint8_t* envelope = FollowCtl(at);
    const uint8_t* keyMap = FollowCtl(at + 4);
    const uint8_t* wavetable = FollowCtl(at + SOUND_WAVETABLE);

    if (envelope == NULL || keyMap == NULL || wavetable == NULL) {
        return false;
    }
    sound->envelope.attackMicros = BkBytes_S32(envelope);
    sound->envelope.decayMicros = BkBytes_S32(envelope + 4);
    sound->envelope.releaseMicros = BkBytes_S32(envelope + 8);
    sound->envelope.attackVolume = envelope[12];
    sound->envelope.decayVolume = envelope[13];
    sound->velocityMin = keyMap[0];
    sound->velocityMax = keyMap[1];
    sound->keyMin = keyMap[2];
    sound->keyMax = keyMap[3];
    sound->keyBase = keyMap[4];
    sound->detuneCents = (int8_t)keyMap[5];
    sound->samplePan = at[SOUND_PAN];
    sound->sampleVolume = at[SOUND_VOLUME];
    return ReadWave(wavetable, &sound->wave);
}

static const uint8_t* FindInstrumentData(int32_t program) {
    const uint8_t* file = GetCtl(0);

    if (file == NULL || BkBytes_U16(file) != BANK_FILE_REVISION) {
        return NULL;
    }
    const uint8_t* bank = FollowCtl(file + 4);

    if (bank == NULL || program >= BkBytes_S16(bank + BANK_INSTRUMENT_COUNT)) {
        return NULL;
    }
    return BkBytes_U32(bank + BANK_INSTRUMENTS + program * 4) == 0 ? NULL
                                                                   : FollowCtl(bank + BANK_INSTRUMENTS + program * 4);
}

static bool ReadInstrument(int32_t program, BkInstrument* instrument) {
    const uint8_t* at = FindInstrumentData(program);

    if (at == NULL) {
        return false;
    }
    instrument->volume = at[0];
    instrument->pan = at[1];
    instrument->vibrato = (BkOscillator){ at[8], at[9], at[10], at[11] };
    instrument->bendRangeCents = BkBytes_S16(at + 12);
    instrument->soundCount = (uint32_t)BkBytes_S16(at + INSTRUMENT_SOUND_COUNT);
    instrument->sounds = calloc(instrument->soundCount, sizeof(BkSound));
    for (uint32_t index = 0; instrument->sounds != NULL && index < instrument->soundCount; index++) {
        const uint8_t* sound = FollowCtl(at + INSTRUMENT_SOUNDS + index * 4);

        if (sound == NULL || !ReadSound(sound, &instrument->sounds[index])) {
            return false;
        }
    }
    return instrument->sounds != NULL && instrument->soundCount > 0;
}

const BkInstrument* BkMusicBank_GetInstrument(int32_t program) {
    if (program < 0 || program >= PROGRAM_MAX || !BkRom_LoadOnce()) {
        return NULL;
    }
    if (!sIsTried[program]) {
        sIsTried[program] = true;
        if (!ReadInstrument(program, &sInstruments[program])) {
            sInstruments[program].soundCount = 0;
        }
    }
    return sInstruments[program].soundCount > 0 ? &sInstruments[program] : NULL;
}

const BkSound* BkMusicBank_FindSound(const BkInstrument* instrument, int32_t key, int32_t velocity) {
    for (uint32_t index = 0; index < instrument->soundCount; index++) {
        const BkSound* sound = &instrument->sounds[index];

        if (key >= sound->keyMin && key <= sound->keyMax && velocity >= sound->velocityMin &&
            velocity <= sound->velocityMax) {
            return sound;
        }
    }
    return NULL;
}
