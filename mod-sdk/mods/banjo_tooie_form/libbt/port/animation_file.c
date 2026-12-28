#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "pose.h"
#include "assets.h"

/*
 * Banjo-Tooie animation files (asset type 6), sampled like core2 1EB9940 / 1EB9DB0 (func_800E0170,
 * func_800E04C0). Big-endian: s16 firstFrame, s16 lastFrame, s16 trackCount, u16 pad, then tracks of
 * { u16 boneId << 4 | channel, u16 keyCount, keys { u16 flags << 14 | frame, s16 value / 64 } }.
 * Channels 0-2 rotate (degrees), 3-5 scale, 6-8 translate; 9-15 are channels 0-6 with angle wrapping.
 */
#define ANIMATION_HEADER_SIZE 8
#define TRACK_HEADER_SIZE 4
#define KEY_SIZE 4
#define KEY_FRAME_MASK 0x3FFF
#define KEY_EASES_FROM_PREVIOUS 0x4000
#define KEY_EASES_TO_NEXT 0x8000
#define CHANNEL_COUNT 9
#define WRAPPED_CHANNEL_OFFSET 9
#define VALUE_SCALE (1.0f / 64.0f)
#define HALF_VALUE_SCALE (1.0f / 128.0f)
#define FULL_TURN_VALUE 0x5A00
#define DOUBLE_TURN_VALUE 0xB400
#define DEGREES_TO_TURNS 0.0027777778f

typedef struct AnimationHeader {
    s32 firstFrame;
    s32 lastFrame;
    s32 trackCount;
} AnimationHeader;

typedef struct TrackKeys {
    const u8* first;
    const u8* last;
} TrackKeys;

static AnimationHeader ReadAnimationHeader(const u8* animation)
{
    AnimationHeader header;
    header.firstFrame = (s16)ReadBigEndian16(animation);
    header.lastFrame = (s16)ReadBigEndian16(animation + 2);
    header.trackCount = (s16)ReadBigEndian16(animation + 4);
    return header;
}

static u32 GetKeyFrame(const u8* key)
{
    return ReadBigEndian16(key) & KEY_FRAME_MASK;
}

static s32 GetKeyValue(const u8* key)
{
    return (s16)ReadBigEndian16(key + 2);
}

static u32 GetTrackChannel(const u8* track)
{
    return ReadBigEndian16(track) & 0xF;
}

static const u8* GetNextTrack(const u8* track)
{
    return track + TRACK_HEADER_SIZE + (size_t)ReadBigEndian16(track + 2) * KEY_SIZE;
}

/* func_800E0414 */
static f32 ConvertProgressToFrame(const AnimationHeader* header, f32 progress)
{
    return (f32)header->firstFrame + progress * (f32)(header->lastFrame - header->firstFrame);
}

/* Frames compare unsigned like the original; a looped left frame may go negative. */
static void FindSurroundingKeys(TrackKeys keys, u32 frame, s32 loopSpan, const u8** left, const u8** right, s32 frames[2])
{
    u32 firstFrame = GetKeyFrame(keys.first);
    u32 lastFrame = GetKeyFrame(keys.last);
    if (frame < firstFrame) {
        *right = keys.first;
        *left = loopSpan != 0 ? keys.last : keys.first;
        frames[0] = loopSpan != 0 ? (s32)lastFrame - loopSpan : (s32)firstFrame;
        frames[1] = (s32)firstFrame;
        return;
    }
    if (frame >= lastFrame) {
        *left = keys.last;
        *right = loopSpan != 0 ? keys.first : keys.last;
        frames[0] = (s32)lastFrame;
        frames[1] = loopSpan != 0 ? (s32)firstFrame + loopSpan : (s32)lastFrame;
        return;
    }
    const u8* low = keys.first;
    const u8* high = keys.last;
    for (size_t halfSpan = (size_t)(high - low) / (2 * KEY_SIZE); halfSpan != 0; halfSpan = (size_t)(high - low) / (2 * KEY_SIZE)) {
        const u8* middle = low + halfSpan * KEY_SIZE;
        if (frame < GetKeyFrame(middle)) {
            high = middle;
        } else {
            low = middle;
        }
    }
    *left = low;
    *right = high;
    frames[0] = (s32)GetKeyFrame(low);
    frames[1] = (s32)GetKeyFrame(high);
}

static s32 GetPreviousKeyValue(TrackKeys keys, const u8* left, s32 loopSpan)
{
    if ((ReadBigEndian16(left) & KEY_EASES_FROM_PREVIOUS) == 0) {
        return GetKeyValue(left);
    }
    const u8* previous = left - KEY_SIZE;
    if (previous < keys.first) {
        previous = loopSpan != 0 ? keys.last : keys.first;
    }
    return GetKeyValue(previous);
}

static s32 GetNextKeyValue(TrackKeys keys, const u8* right, s32 loopSpan)
{
    if ((ReadBigEndian16(right) & KEY_EASES_TO_NEXT) == 0) {
        return GetKeyValue(right);
    }
    const u8* next = right + KEY_SIZE;
    if (next > keys.last) {
        next = loopSpan != 0 ? keys.first : keys.last;
    }
    return GetKeyValue(next);
}

static s32 UnwrapAngleStep(s32 step)
{
    if ((u32)(step + FULL_TURN_VALUE) <= (u32)DOUBLE_TURN_VALUE) {
        return step;
    }
    return step < 0 ? step + DOUBLE_TURN_VALUE : step - DOUBLE_TURN_VALUE;
}

/* Catmull-Rom over the four values, halved and scaled in one multiply as the original does. */
static f32 InterpolateCatmullRom(const s32 values[4], f32 weight)
{
    s32 span = values[2] - values[1];
    f32 cubic = (f32)((values[3] - values[0]) + span - span * 4);
    f32 quadratic = (f32)(values[0] * 2 + span * 4 - values[1] - values[3]);
    f32 linear = (f32)(values[2] - values[0]);
    return (((cubic * weight + quadratic) * weight + linear) * weight + (f32)(values[1] * 2)) * HALF_VALUE_SCALE;
}

/* The sign test reads the value before the turn is removed, as in the original. */
static f32 WrapDegrees(f32 degrees)
{
    bool isNegative = fabsf(degrees) != degrees;
    f32 wrapped = degrees - (f32)(s32)(DEGREES_TO_TURNS * degrees) * 360.0f;
    return isNegative ? wrapped + 360.0f : wrapped;
}

/* func_800E04C0 */
static f32 SampleTrack(const u8* track, f32 frame, s32 loopSpan)
{
    s32 keyCount = ReadBigEndian16(track + 2);
    const u8* firstKey = track + TRACK_HEADER_SIZE;
    if (keyCount - 1 == 0) {
        return (f32)GetKeyValue(firstKey) * VALUE_SCALE;
    }
    TrackKeys keys = { firstKey, firstKey + (size_t)(keyCount - 1) * KEY_SIZE };
    u32 wholeFrame = (u32)(s32)frame;
    const u8* left;
    const u8* right;
    s32 frames[2];
    FindSurroundingKeys(keys, wholeFrame, loopSpan, &left, &right, frames);
    f32 weight = 1.0f;
    s32 frameSpan = frames[1] - frames[0];
    if ((u32)frames[1] >= wholeFrame && frameSpan != 0) {
        weight = (frame - (f32)frames[0]) / (f32)frameSpan;
    }
    s32 values[4] = {
        GetPreviousKeyValue(keys, left, loopSpan),
        GetKeyValue(left),
        GetKeyValue(right),
        GetNextKeyValue(keys, right, loopSpan),
    };
    bool isWrappedAngle = GetTrackChannel(track) >= WRAPPED_CHANNEL_OFFSET;
    if (isWrappedAngle) {
        s32 steps[3] = { values[1] - values[0], values[2] - values[1], values[3] - values[2] };
        values[1] = values[0] + UnwrapAngleStep(steps[0]);
        values[2] = values[1] + UnwrapAngleStep(steps[1]);
        values[3] = values[2] + UnwrapAngleStep(steps[2]);
    }
    bool isEased = (ReadBigEndian16(left) & KEY_EASES_FROM_PREVIOUS) != 0 || (ReadBigEndian16(right) & KEY_EASES_TO_NEXT) != 0;
    f32 value;
    if (isEased) {
        value = InterpolateCatmullRom(values, weight);
    } else {
        f32 start = (f32)values[1] * VALUE_SCALE;
        value = start + ((f32)values[2] * VALUE_SCALE - start) * weight;
    }
    return isWrappedAngle ? WrapDegrees(value) : value;
}

/* func_800E084C: ml_cosf yields cos and sin of degrees; the quaternion is (x, y, z, w). */
static void StoreBoneChannels(BoneTransformList* list, s32 bone, const f32 channels[CHANNEL_COUNT])
{
    if (bone < 0 || bone >= BONE_TRANSFORM_COUNT) {
        LogMessage(BT_LOG_WARNING, "animation bone %d is outside the transform list", bone);
        return;
    }
    BoneTransform* transform = &list->bones[bone];
    memcpy(transform->scale, &channels[3], sizeof(transform->scale));
    memcpy(transform->translation, &channels[6], sizeof(transform->translation));
    const f32 halfDegreesToRadians = 0.5f * 3.14159265f / 180.0f;
    f32 cosX = cosf(channels[0] * halfDegreesToRadians);
    f32 sinX = sinf(channels[0] * halfDegreesToRadians);
    f32 cosY = cosf(channels[1] * halfDegreesToRadians);
    f32 sinY = sinf(channels[1] * halfDegreesToRadians);
    f32 cosZ = cosf(channels[2] * halfDegreesToRadians);
    f32 sinZ = sinf(channels[2] * halfDegreesToRadians);
    transform->rotation[0] = sinX * cosY * cosZ - cosX * sinY * sinZ;
    transform->rotation[1] = cosX * sinY * cosZ + sinX * cosY * sinZ;
    transform->rotation[2] = cosX * cosY * sinZ - sinX * sinY * cosZ;
    transform->rotation[3] = cosX * cosY * cosZ + sinX * sinY * sinZ;
}

static void ResetChannels(f32 channels[CHANNEL_COUNT])
{
    for (s32 channel = 0; channel < CHANNEL_COUNT; channel++) {
        channels[channel] = (channel >= 3 && channel < 6) ? 1.0f : 0.0f;
    }
}

static s32 GetChannelSlot(const u8* track)
{
    s32 channel = (s32)GetTrackChannel(track);
    return channel >= WRAPPED_CHANNEL_OFFSET ? channel - WRAPPED_CHANNEL_OFFSET : channel;
}

/* func_800E0170: bones without tracks keep whatever the list held. */
void SampleAnimation(const u8* animation, f32 progress, bool isLooping, BoneTransformList* out)
{
    AnimationHeader header = ReadAnimationHeader(animation);
    f32 frame = ConvertProgressToFrame(&header, progress);
    s32 loopSpan = isLooping ? header.lastFrame - header.firstFrame : 0;
    f32 channels[CHANNEL_COUNT];
    ResetChannels(channels);
    s32 bone = 0;
    const u8* track = animation + ANIMATION_HEADER_SIZE;
    for (s32 index = 0; index < header.trackCount; index++) {
        s32 trackBone = ReadBigEndian16(track) >> 4;
        if (trackBone != bone) {
            if (bone != 0) {
                StoreBoneChannels(out, bone, channels);
            }
            ResetChannels(channels);
            bone = trackBone;
        }
        channels[GetChannelSlot(track)] = SampleTrack(track, frame, loopSpan);
        track = GetNextTrack(track);
    }
    StoreBoneChannels(out, bone, channels);
}

/* func_800E0050: samples one bone's nine channels without looping. */
void func_800E0050(const u8* animation, f32 progress, s32 bone, f32 channels[CHANNEL_COUNT])
{
    AnimationHeader header = ReadAnimationHeader(animation);
    f32 frame = ConvertProgressToFrame(&header, progress);
    ResetChannels(channels);
    bool hasFoundBone = false;
    const u8* track = animation + ANIMATION_HEADER_SIZE;
    for (s32 index = 0; index < header.trackCount; index++) {
        if ((s32)(ReadBigEndian16(track) >> 4) == bone) {
            hasFoundBone = true;
            channels[GetChannelSlot(track)] = SampleTrack(track, frame, 0);
        } else if (hasFoundBone) {
            return;
        }
        track = GetNextTrack(track);
    }
}

uint32_t bt_get_animation_frame_count(int32_t animationId)
{
    const u8* animation = AreRomAssetsLoaded() ? asset_load(animationId) : NULL;
    if (animation == NULL || GetAssetType(animationId) != ASSET_TYPE_ANIMATION) {
        return 0;
    }
    AnimationHeader header = ReadAnimationHeader(animation);
    return header.lastFrame > header.firstFrame ? (uint32_t)(header.lastFrame - header.firstFrame) : 0;
}
