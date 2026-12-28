#ifndef LIBBT_ASSETS_H
#define LIBBT_ASSETS_H

/* Read-only access to the assets of a user-supplied Banjo-Tooie (USA) ROM. Asset data stays big-endian. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../include/libbt.h"

#define ASSET_TYPE_MODEL 0x0
#define ASSET_TYPE_ANIMATION 0x6

bool AreRomAssetsLoaded(void);
const uint8_t* GetAsset(int32_t assetId, size_t* outSize);
int32_t GetAssetType(int32_t assetId);

void* asset_load(int32_t assetId);

size_t InflateRaw(const uint8_t* source, size_t sourceSize, uint8_t* destination, size_t capacity);

/* start and size are multiples of 4; byteOrder is the dump's first word. */
/* The ROM magic of rom's dump byte order (0 when unknown) and a word of it read as the N64 sees it. */
uint32_t DetectRomByteOrder(const uint8_t* rom);
uint32_t ReadRomWord(const uint8_t* rom, size_t offset, uint32_t magic);
void CopyRomBigEndian(uint8_t* destination, const uint8_t* rom, size_t start, size_t size, uint32_t byteOrder);

bool LoadSoundBank(const uint8_t* rom, size_t romSize, uint32_t byteOrder);
void FreeSoundBank(void);

/* One key range of a music instrument: sound.pitchRatio is 1 at keyBase, before the detune. */
typedef struct InstrumentSound {
    BtSound sound;
    int32_t keyBase;
    int32_t detuneCents;
    int32_t bendRangeCents;
} InstrumentSound;

/* Game thread: decodes every key range of the instrument a MIDI program names. */
bool DecodeInstrument(int32_t program);
/* Reads only what DecodeInstrument decoded, so any thread may call it. */
bool GetInstrumentSound(int32_t program, int32_t key, int32_t velocity, InstrumentSound* out);

static inline uint16_t ReadBigEndian16(const uint8_t* bytes)
{
    return (uint16_t)((bytes[0] << 8) | bytes[1]);
}

static inline uint32_t ReadBigEndian32(const uint8_t* bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

static inline float ReadBigEndianFloat(const uint8_t* bytes)
{
    union {
        uint32_t bits;
        float value;
    } converter;
    converter.bits = ReadBigEndian32(bytes);
    return converter.value;
}

#endif
