#include "../port/generated/entrypoints.h"

#include "bk.h"
#include "../port/assets.h"

/*
 * BK animation files (animationfile.c): s16 first and last frame, s16 element count, pad; then per element a u16
 * (bone << 4 | channel), an s16 key count and the keys: u16 (ease in << 15 | ease out << 14 | frame) and an s16
 * value in 1/64ths.
 */
#define HEADER_SIZE 8
#define ELEMENT_HEADER_SIZE 4
#define KEY_SIZE 4
#define KEY_VALUE_SCALE 64.0f

static const float restChannels[BK_CHANNEL_COUNT] = { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f };

typedef struct AnimationKey {
    bool hasEaseIn;
    bool hasEaseOut;
    int32_t frame;
    float value;
} AnimationKey;

typedef struct AnimationClip {
    const uint8_t* data;
    size_t size;
    int32_t firstFrame;
    int32_t lastFrame;
} AnimationClip;

static AnimationKey ReadKey(const uint8_t* bytes)
{
    uint16_t word = ReadBigEndian16(bytes);
    AnimationKey key = { (word >> 15) & 1, (word >> 14) & 1, word & 0x3FFF,
                         (int16_t)ReadBigEndian16(bytes + 2) / KEY_VALUE_SCALE };
    return key;
}

static float InterpolateCatmullRom(float x, float k0, float k1, float k2, float k3)
{
    float t = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
    float a = -0.5f * k0 + 1.5f * k1 - 1.5f * k2 + 0.5f * k3;
    float b = k0 - 2.5f * k1 + 2.0f * k2 - 0.5f * k3;
    float c = -0.5f * k0 + 0.5f * k2;
    return ((a * t + b) * t + c) * t + k1;
}

static float SampleBeforeFirstKey(const AnimationClip* clip, const uint8_t* keys, int32_t keyCount, int32_t channel,
                                  float time)
{
    AnimationKey first = ReadKey(keys);
    float next = first.hasEaseIn && keyCount >= 2 ? ReadKey(keys + KEY_SIZE).value : first.value;
    float span = (float)(first.frame - clip->firstFrame);
    float progress = span != 0.0f ? (time - clip->firstFrame) / span : 1.0f;
    return InterpolateCatmullRom(progress, restChannels[channel], restChannels[channel], first.value, next);
}

static float SampleAfterLastKey(const uint8_t* keys, int32_t keyCount, float time)
{
    AnimationKey last = ReadKey(keys + (keyCount - 1) * KEY_SIZE);
    float previous = last.hasEaseOut && keyCount >= 2 ? ReadKey(keys + (keyCount - 2) * KEY_SIZE).value : last.value;
    return InterpolateCatmullRom(time - last.frame, previous, last.value, last.value, last.value);
}

static int32_t FindKeyAtOrBefore(const uint8_t* keys, int32_t keyCount, float time)
{
    int32_t low = 0;
    int32_t high = keyCount - 1;
    while (high - low > 1) {
        int32_t middle = (low + high) / 2;
        if (ReadKey(keys + middle * KEY_SIZE).frame <= (int32_t)time) {
            low = middle;
        } else {
            high = middle;
        }
    }
    return low;
}

/* animationfilebin_func_8033AC38: ease flags pull the neighbouring keys into the spline. */
static float SampleChannel(const AnimationClip* clip, const uint8_t* keys, int32_t keyCount, int32_t channel, float time)
{
    if ((int32_t)time < ReadKey(keys).frame) {
        return SampleBeforeFirstKey(clip, keys, keyCount, channel, time);
    }
    if ((int32_t)time >= ReadKey(keys + (keyCount - 1) * KEY_SIZE).frame) {
        return SampleAfterLastKey(keys, keyCount, time);
    }
    int32_t low = FindKeyAtOrBefore(keys, keyCount, time);
    int32_t high = low + 1;
    AnimationKey from = ReadKey(keys + low * KEY_SIZE);
    AnimationKey to = ReadKey(keys + high * KEY_SIZE);
    float t = (time - from.frame) / (float)(to.frame - from.frame);
    if (!from.hasEaseOut && !to.hasEaseIn) {
        return from.value + (to.value - from.value) * t;
    }
    float before = from.hasEaseOut && low > 0 ? ReadKey(keys + (low - 1) * KEY_SIZE).value : from.value;
    float after = to.hasEaseIn && high + 1 < keyCount ? ReadKey(keys + (high + 1) * KEY_SIZE).value : to.value;
    return InterpolateCatmullRom(t, before, from.value, to.value, after);
}

static void ResetChannels(BkBoneChannels channels[BT_MAX_BONES])
{
    for (int32_t bone = 0; bone < BT_MAX_BONES; bone++) {
        for (int32_t channel = 0; channel < BK_CHANNEL_COUNT; channel++) {
            channels[bone].values[channel] = restChannels[channel];
        }
    }
}

bool SampleBkAnimation(int32_t animationAssetId, float progress, BkBoneChannels channels[BT_MAX_BONES])
{
    AnimationClip clip;
    clip.data = GetBkAsset(animationAssetId, &clip.size);
    ResetChannels(channels);
    if (clip.data == NULL || clip.size < HEADER_SIZE) {
        return false;
    }
    clip.firstFrame = (int16_t)ReadBigEndian16(clip.data);
    clip.lastFrame = (int16_t)ReadBigEndian16(clip.data + 2);
    float time = clip.firstFrame + progress * (clip.lastFrame - clip.firstFrame);
    int32_t elementCount = (int16_t)ReadBigEndian16(clip.data + 4);
    const uint8_t* end = clip.data + clip.size;
    const uint8_t* element = clip.data + HEADER_SIZE;
    for (int32_t index = 0; index < elementCount && element + ELEMENT_HEADER_SIZE <= end; index++) {
        uint16_t head = ReadBigEndian16(element);
        int32_t bone = head >> 4;
        int32_t channel = head & 0xF;
        int32_t keyCount = (int16_t)ReadBigEndian16(element + 2);
        const uint8_t* keys = element + ELEMENT_HEADER_SIZE;
        if (keyCount < 0 || keys + (size_t)keyCount * KEY_SIZE > end) {
            return false;
        }
        if (bone < BT_MAX_BONES && channel < BK_CHANNEL_COUNT && keyCount > 0) {
            channels[bone].values[channel] = SampleChannel(&clip, keys, keyCount, channel, time);
        }
        element = keys + (size_t)keyCount * KEY_SIZE;
    }
    return true;
}
