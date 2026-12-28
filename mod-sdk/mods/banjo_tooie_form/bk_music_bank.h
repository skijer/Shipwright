#ifndef BK_MUSIC_BANK_H
#define BK_MUSIC_BANK_H

#include <stdbool.h>
#include <stdint.h>

// Banjo-Kazooie's music instruments (soundfont2, the ALBankFile its sequence player plays), read from the user's ROM.

typedef struct BkWave {
    const int16_t* samples;
    uint32_t sampleCount;
    // [loopStart, loopEnd) as the voice replays it forever, decoded from the loop's own ADPCM state; NULL without one.
    const int16_t* loopSamples;
    uint32_t loopStart;
    uint32_t loopEnd;
} BkWave;

// ALEnvelope: times in microseconds, a decay of -1 holds the attack level.
typedef struct BkEnvelope {
    int32_t attackMicros;
    int32_t decayMicros;
    int32_t releaseMicros;
    uint8_t attackVolume;
    uint8_t decayVolume;
} BkEnvelope;

// ALSound with its ALKeyMap.
typedef struct BkSound {
    uint8_t velocityMin;
    uint8_t velocityMax;
    uint8_t keyMin;
    uint8_t keyMax;
    uint8_t keyBase;
    int8_t detuneCents;
    uint8_t sampleVolume;
    uint8_t samplePan;
    BkEnvelope envelope;
    BkWave wave;
} BkSound;

typedef struct BkOscillator {
    uint8_t type;
    uint8_t rate;
    uint8_t depth;
    uint8_t delay;
} BkOscillator;

typedef struct BkInstrument {
    uint8_t volume;
    uint8_t pan;
    int16_t bendRangeCents;
    BkOscillator vibrato;
    uint32_t soundCount;
    BkSound* sounds;
} BkInstrument;

// Decodes the program the first time (game thread); NULL without the Banjo-Kazooie ROM.
const BkInstrument* BkMusicBank_GetInstrument(int32_t program);
// __n_lookupSoundQuick: the sound whose key map holds the key and velocity; NULL for none.
const BkSound* BkMusicBank_FindSound(const BkInstrument* instrument, int32_t key, int32_t velocity);

#endif
