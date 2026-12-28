#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "port.h"

/*
 * The game's sound channels (core2/1E9A960) as the player's moves drive them: numbered channels that are
 * configured, started, kept alive and stopped, the one-shot positional plays, and the channel scripts of
 * func_800C4350. Every start, change and stop becomes a BtSoundEvent; the host does the mixing.
 */
#define CHANNEL_COUNT 60
#define EVENT_QUEUE_CAPACITY 256
#define DEFAULT_VOLUME 0x55F0
#define MAX_VOLUME 0x7FFF
/* func_800C39D0: quieter channels are not started. */
#define QUIET_VOLUME 100
#define DEFAULT_INNER_RADIUS 250.0f
#define DEFAULT_OUTER_RADIUS 1200.0f
#define POOLED_INNER_RADIUS 200.0f
#define POOLED_OUTER_RADIUS 3000.0f
#define SECONDS_WITHOUT_BANK 1.0f
#define MIN_PITCH 0.01f
#define MAX_CHAINED_SOUNDS 8
#define SCRIPT_FIXED_POINT (1.0f / 256.0f)
#define SCRIPT_OPCODE_MASK 0xFF
#define SCRIPT_ARGUMENT_SHIFT 8

f32 rand2_fBounded(f32 lowerBound, f32 upperBound);
s32 rand2_iBounded(s32 lowerBound, s32 upperBound);

typedef void (*ChannelStopCallback)(u8 channel, s32 argument);

/* The game's unk7A_13: what a channel does once started. */
typedef enum PlayType {
    PLAY_TYPE_HELD,
    PLAY_TYPE_ONCE,
    PLAY_TYPE_WHILE_RESTARTED,
    PLAY_TYPE_KEPT
} PlayType;

/* The game's unk7A_6 pitch motions; the parameters are its unk28..unk3C. */
typedef enum PitchMotion {
    PITCH_MOTION_NONE,
    PITCH_MOTION_SLIDE,
    PITCH_MOTION_WANDER,
    PITCH_MOTION_RAMP,
    PITCH_MOTION_RISE_HOLD_FALL
} PitchMotion;

/* func_800C3A40's volume shape: in, held between the low and high volume, out, then the channel ends. */
typedef struct TimedFade {
    bool isActive;
    f32 inSeconds;
    f32 holdSeconds;
    f32 outSeconds;
    f32 elapsedSeconds;
    s32 lowVolume;
    s32 highVolume;
} TimedFade;

typedef struct SoundChannel {
    bool isAllocated;
    PlayType playType;
    s32 soundId;
    s32 volume;
    f32 pitch;
    bool isPositioned;
    bool isAttenuated;
    f32 position[3];
    f32 innerRadius;
    f32 outerRadius;
    PitchMotion pitchMotion;
    f32 pitchParameters[6];
    ChannelStopCallback onStop;
    s32 onStopArgument;
    u32 voiceId;
    f32 elapsedSeconds;
    f32 durationSeconds;
    bool wasRestarted;
    bool hasChanged;
    TimedFade fade;
} SoundChannel;

typedef struct ScriptGlobals {
    f32 pitch;
    s32 volume;
    s16 soundId;
} ScriptGlobals;

/* Scripts are s16 words that the data holds as big-endian pairs inside u32s. */
typedef struct ScriptReader {
    const u32* words;
    u32 position;
} ScriptReader;

typedef enum ScriptResult {
    SCRIPT_CONTINUE,
    SCRIPT_RETURN,
    SCRIPT_FREED
} ScriptResult;

static SoundChannel channels[CHANNEL_COUNT];
static BtSoundEvent eventQueue[EVENT_QUEUE_CAPACITY];
static uint32_t queuedEventCount;
static bool hasReportedFullQueue;
static u32 lastVoiceId;
static ScriptGlobals scriptGlobals = { 1.0f, DEFAULT_VOLUME, 0 };

static SoundChannel* GetChannel(u8 id)
{
    if (id == 0 || id >= CHANNEL_COUNT) {
        return NULL;
    }
    return &channels[id];
}

static u32 TakeVoiceId(void)
{
    lastVoiceId++;
    if (lastVoiceId == 0) {
        lastVoiceId = 1;
    }
    return lastVoiceId;
}

static void QueueEvent(const BtSoundEvent* event)
{
    if (queuedEventCount >= EVENT_QUEUE_CAPACITY) {
        if (!hasReportedFullQueue) {
            LogMessage(BT_LOG_WARNING, "sound event queue full: call bt_take_sound_events each frame");
            hasReportedFullQueue = true;
        }
        return;
    }
    eventQueue[queuedEventCount++] = *event;
}

static void AnnouncePlay(const BtSoundEvent* event)
{
    QueueEvent(event);
    const BtHostCallbacks* callbacks = GetHostCallbacks();
    if (callbacks->playSound == NULL) {
        return;
    }
    callbacks->playSound(callbacks->userData, event->soundId, event->pitch, (int32_t)(event->volume * MAX_VOLUME),
                         event->isPositioned ? event->position : NULL);
}

static BtSoundEvent DescribeChannel(BtSoundEventType type, const SoundChannel* channel)
{
    BtSoundEvent event = { 0 };
    event.type = type;
    event.voiceId = channel->voiceId;
    event.soundId = channel->soundId;
    event.pitch = channel->pitch;
    event.volume = (f32)channel->volume / MAX_VOLUME;
    event.isPositioned = channel->isPositioned;
    event.isAttenuated = channel->isAttenuated;
    memcpy(event.position, channel->position, sizeof(event.position));
    event.innerRadius = channel->innerRadius;
    event.outerRadius = channel->outerRadius;
    return event;
}

/* A play lasts as long as the bank's samples at its starting pitch: the game asks whether it still runs. */
static f32 EstimatePlaySeconds(s32 soundId, f32 pitch)
{
    BtSound sound;
    f32 longest = 0.0f;
    s32 id = soundId;
    for (s32 chained = 0; chained < MAX_CHAINED_SOUNDS && id != 0; chained++) {
        if (!bt_get_sound(id, &sound)) {
            return chained == 0 ? SECONDS_WITHOUT_BANK : longest;
        }
        if (sound.isLooping) {
            return INFINITY;
        }
        f32 rate = (f32)sound.sampleRate * sound.pitchRatio * fmaxf(pitch, MIN_PITCH);
        f32 seconds = (f32)sound.sampleCount / rate;
        bool fadesOut = sound.decaySeconds >= 0.0f && sound.decayLevel <= 0.0f;
        if (fadesOut) {
            seconds = fminf(seconds, sound.attackSeconds + sound.decaySeconds);
        }
        longest = fmaxf(longest, sound.delaySeconds + seconds);
        id = sound.nextSoundId;
    }
    return longest;
}

static void ResetChannel(SoundChannel* channel)
{
    bool isAllocated = channel->isAllocated;
    memset(channel, 0, sizeof(*channel));
    channel->isAllocated = isAllocated;
    channel->soundId = -1;
    channel->volume = DEFAULT_VOLUME;
    channel->pitch = 1.0f;
    channel->isAttenuated = true;
    channel->innerRadius = DEFAULT_INNER_RADIUS;
    channel->outerRadius = DEFAULT_OUTER_RADIUS;
}

static bool IsChannelPlaying(const SoundChannel* channel)
{
    return channel != NULL && channel->voiceId != 0;
}

static void MarkChanged(SoundChannel* channel)
{
    channel->hasChanged = IsChannelPlaying(channel);
}

static void SetPitch(SoundChannel* channel, f32 pitch)
{
    channel->pitch = pitch;
    MarkChanged(channel);
}

static void SetVolume(SoundChannel* channel, s32 volume)
{
    channel->volume = volume;
    if (!channel->fade.isActive) {
        channel->fade.lowVolume = volume;
        channel->fade.highVolume = volume;
    }
    MarkChanged(channel);
}

static void StartTimedFade(SoundChannel* channel, f32 inSeconds, f32 holdSeconds, f32 outSeconds)
{
    TimedFade* fade = &channel->fade;
    fade->inSeconds = inSeconds;
    fade->holdSeconds = holdSeconds;
    fade->outSeconds = outSeconds;
    fade->elapsedSeconds = 0.0f;
    if (!fade->isActive) {
        fade->lowVolume = channel->volume;
        fade->highVolume = channel->volume;
        channel->volume = 0;
    }
    fade->isActive = true;
}

/* Hidden side effect, as in the game: the channel's stop callback may start or free channels. */
static void StopChannel(u8 id)
{
    SoundChannel* channel = GetChannel(id);
    if (!IsChannelPlaying(channel)) {
        return;
    }
    BtSoundEvent event = DescribeChannel(BT_SOUND_EVENT_STOP, channel);
    QueueEvent(&event);
    channel->voiceId = 0;
    if (channel->onStop != NULL) {
        channel->onStop(id, channel->onStopArgument);
    }
}

static void StartChannel(u8 id)
{
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL || channel->volume <= QUIET_VOLUME) {
        return;
    }
    if (channel->playType == PLAY_TYPE_WHILE_RESTARTED && IsChannelPlaying(channel)) {
        channel->wasRestarted = true;
        return;
    }
    StopChannel(id);
    channel->voiceId = TakeVoiceId();
    channel->elapsedSeconds = 0.0f;
    channel->durationSeconds = EstimatePlaySeconds(channel->soundId, channel->pitch);
    channel->wasRestarted = true;
    channel->hasChanged = false;
    BtSoundEvent event = DescribeChannel(BT_SOUND_EVENT_PLAY, channel);
    AnnouncePlay(&event);
}

static void FreeChannel(u8 id)
{
    StopChannel(id);
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->isAllocated = false;
    }
}

static f32 Interpolate(f32 from, f32 to, f32 amount)
{
    return from + (to - from) * fminf(fmaxf(amount, 0.0f), 1.0f);
}

static void SlidePitch(SoundChannel* channel, f32 deltaSeconds)
{
    f32 pitchPerSecond = channel->pitchParameters[0];
    f32 target = channel->pitchParameters[1];
    f32 pitch = channel->pitch + pitchPerSecond * deltaSeconds;
    SetPitch(channel, pitchPerSecond > 0.0f ? fminf(pitch, target) : fmaxf(pitch, target));
}

static void WanderPitch(SoundChannel* channel, f32 deltaSeconds)
{
    f32 highest = channel->pitchParameters[0];
    f32 lowest = channel->pitchParameters[1];
    f32 range = channel->pitchParameters[2];
    f32 pitch = channel->pitch + rand2_fBounded(-range, range) * deltaSeconds;
    SetPitch(channel, fminf(fmaxf(pitch, lowest), highest));
}

static void RampPitch(SoundChannel* channel)
{
    const f32* ramp = channel->pitchParameters;
    f32 span = ramp[1] - ramp[0];
    f32 amount = span != 0.0f ? (channel->elapsedSeconds - ramp[0]) / span : 1.0f;
    SetPitch(channel, Interpolate(ramp[2], ramp[3], amount));
}

static void RiseHoldFallPitch(SoundChannel* channel)
{
    f32 rise = channel->pitchParameters[0];
    f32 hold = channel->pitchParameters[1];
    f32 fall = channel->pitchParameters[2];
    f32 start = channel->pitchParameters[3];
    f32 peak = channel->pitchParameters[4];
    f32 end = channel->pitchParameters[5];
    f32 elapsed = channel->elapsedSeconds;
    if (elapsed < rise) {
        SetPitch(channel, Interpolate(start, peak, elapsed / rise));
    } else if (elapsed < rise + hold) {
        SetPitch(channel, peak);
    } else {
        SetPitch(channel, fall > 0.0f ? Interpolate(peak, end, (elapsed - rise - hold) / fall) : end);
    }
}

static void MovePitch(SoundChannel* channel, f32 deltaSeconds)
{
    switch (channel->pitchMotion) {
        case PITCH_MOTION_NONE:
            break;
        case PITCH_MOTION_SLIDE:
            SlidePitch(channel, deltaSeconds);
            break;
        case PITCH_MOTION_WANDER:
            WanderPitch(channel, deltaSeconds);
            break;
        case PITCH_MOTION_RAMP:
            RampPitch(channel);
            break;
        case PITCH_MOTION_RISE_HOLD_FALL:
            RiseHoldFallPitch(channel);
            break;
        default:
            LogMessage(BT_LOG_WARNING, "sound channel with unknown pitch motion %d", (int)channel->pitchMotion);
            channel->pitchMotion = PITCH_MOTION_NONE;
            break;
    }
}

static s32 GetFadedVolume(const SoundChannel* channel)
{
    const TimedFade* fade = &channel->fade;
    f32 middle = (fade->lowVolume + fade->highVolume) * 0.5f;
    if (fade->elapsedSeconds < fade->inSeconds) {
        return (s32)(fade->elapsedSeconds / fade->inSeconds * middle);
    }
    if (fade->elapsedSeconds <= fade->inSeconds + fade->holdSeconds) {
        return (s32)fminf(fmaxf((f32)channel->volume, (f32)fade->lowVolume), (f32)fade->highVolume);
    }
    f32 outElapsed = fade->elapsedSeconds - fade->inSeconds - fade->holdSeconds;
    return fade->outSeconds > 0.0f ? (s32)(fmaxf(1.0f - outElapsed / fade->outSeconds, 0.0f) * middle) : 0;
}

/* As the game's func_800C2000: the shape runs whether or not the channel sounds, and its end frees the channel. */
static bool AdvanceTimedFade(u8 id, f32 deltaSeconds)
{
    SoundChannel* channel = &channels[id];
    TimedFade* fade = &channel->fade;
    if (!fade->isActive) {
        return true;
    }
    fade->elapsedSeconds += deltaSeconds;
    s32 volume = GetFadedVolume(channel);
    if (volume != channel->volume) {
        SetVolume(channel, volume);
    }
    if (fade->elapsedSeconds < fade->inSeconds + fade->holdSeconds + fade->outSeconds) {
        return true;
    }
    FreeChannel(id);
    return false;
}

static void UpdateChannel(u8 id, f32 deltaSeconds)
{
    SoundChannel* channel = &channels[id];
    if (!AdvanceTimedFade(id, deltaSeconds)) {
        return;
    }
    if (!IsChannelPlaying(channel)) {
        if (channel->playType == PLAY_TYPE_ONCE) {
            FreeChannel(id);
        }
        return;
    }
    channel->elapsedSeconds += deltaSeconds;
    MovePitch(channel, deltaSeconds);
    if (channel->playType == PLAY_TYPE_WHILE_RESTARTED && !channel->wasRestarted) {
        StopChannel(id);
        return;
    }
    channel->wasRestarted = false;
    if (channel->elapsedSeconds >= channel->durationSeconds) {
        channel->voiceId = 0;
        if (channel->playType == PLAY_TYPE_ONCE) {
            FreeChannel(id);
        }
        return;
    }
    if (channel->hasChanged) {
        BtSoundEvent event = DescribeChannel(BT_SOUND_EVENT_UPDATE, channel);
        QueueEvent(&event);
        channel->hasChanged = false;
    }
}

void UpdateSoundChannels(f32 deltaSeconds)
{
    for (u8 id = 1; id < CHANNEL_COUNT; id++) {
        if (channels[id].isAllocated) {
            UpdateChannel(id, deltaSeconds);
        }
    }
}

uint32_t bt_take_sound_events(BtSoundEvent* outEvents, uint32_t capacity)
{
    uint32_t count = queuedEventCount < capacity ? queuedEventCount : capacity;
    memcpy(outEvents, eventQueue, sizeof(BtSoundEvent) * count);
    memmove(eventQueue, eventQueue + count, sizeof(BtSoundEvent) * (queuedEventCount - count));
    queuedEventCount -= count;
    hasReportedFullQueue = false;
    return count;
}

u8 func_800C2E04(void)
{
    for (u8 id = 1; id < CHANNEL_COUNT; id++) {
        if (!channels[id].isAllocated) {
            channels[id].isAllocated = true;
            ResetChannel(&channels[id]);
            return id;
        }
    }
    LogMessage(BT_LOG_WARNING, "out of sound channels");
    return 0;
}

void func_800C2E40(u8 id)
{
    StopChannel(id);
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        ResetChannel(channel);
    }
}

s32 func_800C2FDC(u8 id)
{
    FreeChannel(id);
    return 0;
}

void func_800C301C(u8 id, s32 soundId)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->soundId = soundId;
    }
}

void func_800C3058(u8 id, s32 volume)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        SetVolume(channel, volume);
    }
}

void func_800C31DC(u8 id, f32 pitch)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        SetPitch(channel, pitch);
    }
}

void func_800C330C(u8 id, s32 playType)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->playType = (PlayType)playType;
    }
}

void func_800C3394(u8 id, ChannelStopCallback onStop, s32 argument)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->onStop = onStop;
        channel->onStopArgument = argument;
    }
}

void func_800C3584(u8 id, f32 innerRadius, f32 outerRadius)
{
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL) {
        return;
    }
    channel->innerRadius = innerRadius;
    channel->outerRadius = outerRadius;
    channel->isPositioned = true;
}

void func_800C35E8(u8 id, f32* position)
{
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL) {
        return;
    }
    memcpy(channel->position, position, sizeof(channel->position));
    channel->isPositioned = true;
    MarkChanged(channel);
}

void func_800C368C(u8 id, s32 isPositioned)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->isPositioned = isPositioned != 0;
    }
}

void func_800C3730(u8 id, f32 startPitch, f32 targetPitch, f32 pitchPerSecond)
{
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL) {
        return;
    }
    channel->pitchMotion = PITCH_MOTION_SLIDE;
    channel->pitchParameters[0] = pitchPerSecond;
    channel->pitchParameters[1] = targetPitch;
    SetPitch(channel, startPitch);
}

s16 func_800C3920(u8 id)
{
    SoundChannel* channel = GetChannel(id);
    return channel != NULL ? (s16)channel->volume : 0;
}

s32 func_800C39A0(u8 id)
{
    SoundChannel* channel = GetChannel(id);
    return channel != NULL ? (s32)channel->playType : 0;
}

void func_800C3BDC(u8 id)
{
    StartChannel(id);
}

void func_800C3CE8(u8 id)
{
    StopChannel(id);
}

int func_800C3D78(u8 id)
{
    return IsChannelPlaying(GetChannel(id));
}

void func_800C431C(u8 id, s32 isAttenuated)
{
    SoundChannel* channel = GetChannel(id);
    if (channel != NULL) {
        channel->isAttenuated = isAttenuated != 0;
    }
}

static void PlayOnce(s32 soundId, f32 pitch, s32 volume, f32* position, f32 innerRadius, f32 outerRadius)
{
    if (volume <= QUIET_VOLUME) {
        return;
    }
    BtSoundEvent event = { 0 };
    event.type = BT_SOUND_EVENT_PLAY;
    event.voiceId = TakeVoiceId();
    event.soundId = soundId;
    event.pitch = pitch;
    event.volume = (f32)volume / MAX_VOLUME;
    event.isPositioned = position != NULL;
    event.isAttenuated = true;
    if (position != NULL) {
        memcpy(event.position, position, sizeof(event.position));
    }
    event.innerRadius = innerRadius;
    event.outerRadius = outerRadius;
    AnnouncePlay(&event);
}

void func_800C4208(s32 soundId, f32 pitch, s32 volume, f32* position, f32 innerRadius, f32 outerRadius)
{
    PlayOnce(soundId, pitch, volume, position, innerRadius, outerRadius);
}

void func_800C4244(s32 soundId, f32 pitch, u32 volume, f32* position, f32 innerRadius, f32 outerRadius)
{
    PlayOnce(soundId, pitch, (s32)volume, position, innerRadius, outerRadius);
}

void func_800C4B64(f32 pitch)
{
    scriptGlobals.pitch = pitch;
}

void func_800C4B70(s32 volume)
{
    scriptGlobals.volume = volume;
}

void func_800C4B7C(s32 soundId)
{
    scriptGlobals.soundId = (s16)soundId;
}

static s16 ReadScriptWord(ScriptReader* reader)
{
    u32 pair = reader->words[reader->position / 2];
    u32 half = (reader->position % 2 == 0) ? (pair >> 16) : (pair & 0xFFFF);
    reader->position++;
    return (s16)half;
}

static f32 ReadScriptFixedPoint(ScriptReader* reader)
{
    return ReadScriptWord(reader) * SCRIPT_FIXED_POINT;
}

static void SkipScriptWords(ScriptReader* reader, u32 count)
{
    reader->position += count;
}

static void ReadScriptPitchParameters(SoundChannel* channel, ScriptReader* reader, s32 count)
{
    for (s32 index = 0; index < count; index++) {
        channel->pitchParameters[index] = ReadScriptFixedPoint(reader);
    }
}

static void StartPitchWander(SoundChannel* channel, ScriptReader* reader)
{
    f32 lowest = ReadScriptFixedPoint(reader);
    f32 highest = ReadScriptFixedPoint(reader);
    channel->pitchParameters[0] = highest;
    channel->pitchParameters[1] = lowest;
    channel->pitchParameters[2] = ReadScriptFixedPoint(reader);
    channel->pitchMotion = PITCH_MOTION_WANDER;
    SetPitch(channel, (lowest + highest) * 0.5f);
}

static void StartPitchSlide(SoundChannel* channel, ScriptReader* reader)
{
    SetPitch(channel, ReadScriptFixedPoint(reader));
    channel->pitchParameters[1] = ReadScriptFixedPoint(reader);
    channel->pitchParameters[0] = ReadScriptFixedPoint(reader);
    channel->pitchMotion = PITCH_MOTION_SLIDE;
}

static void PickRandomPitch(SoundChannel* channel, ScriptReader* reader)
{
    f32 lowest = ReadScriptFixedPoint(reader);
    f32 highest = ReadScriptFixedPoint(reader);
    SetPitch(channel, rand2_fBounded(lowest, highest));
}

static void PickRandomVolume(SoundChannel* channel, ScriptReader* reader)
{
    s16 lowest = ReadScriptWord(reader);
    s16 highest = ReadScriptWord(reader);
    SetVolume(channel, rand2_iBounded(lowest, highest));
}

static void StartScriptTimedFade(SoundChannel* channel, ScriptReader* reader)
{
    f32 inSeconds = ReadScriptFixedPoint(reader);
    f32 holdSeconds = ReadScriptFixedPoint(reader);
    f32 outSeconds = ReadScriptFixedPoint(reader);
    StartTimedFade(channel, inSeconds, holdSeconds, outSeconds);
}

static void SetRadii(SoundChannel* channel, ScriptReader* reader)
{
    channel->innerRadius = ReadScriptWord(reader);
    channel->outerRadius = ReadScriptWord(reader);
}

/*
 * One instruction of func_800C4350's channel scripts: the low byte picks the operation, the high byte is
 * its small argument and wider arguments follow. What the host cannot use (reverb, fades, hidden-room
 * muting) is read past.
 */
static ScriptResult RunScriptInstruction(u8 id, s16 instruction, ScriptReader* reader, bool* shouldStart)
{
    SoundChannel* channel = &channels[id];
    s32 argument = (instruction >> SCRIPT_ARGUMENT_SHIFT) & 0xFF;
    switch (instruction & SCRIPT_OPCODE_MASK) {
        case 1:
            SetRadii(channel, reader);
            break;
        case 2:
            channel->isAttenuated = argument != 0;
            break;
        case 3:
            return SCRIPT_RETURN;
        case 4:
            FreeChannel(id);
            return SCRIPT_FREED;
        case 6:
            channel->playType = (PlayType)argument;
            break;
        case 10:
            SetPitch(channel, ReadScriptFixedPoint(reader));
            break;
        case 11:
            StartPitchSlide(channel, reader);
            break;
        case 12:
            ReadScriptPitchParameters(channel, reader, 4);
            channel->pitchMotion = PITCH_MOTION_RAMP;
            break;
        case 13:
            PickRandomPitch(channel, reader);
            break;
        case 14:
            StartPitchWander(channel, reader);
            break;
        case 15:
            channel->playType = PLAY_TYPE_ONCE;
            *shouldStart = true;
            break;
        case 16:
            func_800C2E40(id);
            break;
        case 17:
            *shouldStart = true;
            break;
        case 18:
            *shouldStart = false;
            StopChannel(id);
            break;
        case 19:
            channel->soundId = ReadScriptWord(reader);
            break;
        case 20:
            channel->isPositioned = channel->isPositioned && argument != 0;
            break;
        case 21:
            StartScriptTimedFade(channel, reader);
            break;
        case 23:
            SkipScriptWords(reader, 3);
            break;
        case 22:
            SetVolume(channel, ReadScriptWord(reader));
            break;
        case 24:
            SetVolume(channel, MAX_VOLUME);
            break;
        case 25:
            PickRandomVolume(channel, reader);
            break;
        case 26:
            SkipScriptWords(reader, 2);
            break;
        case 29:
            SetPitch(channel, scriptGlobals.pitch);
            break;
        case 30:
            SetVolume(channel, scriptGlobals.volume);
            break;
        case 33:
            channel->soundId = scriptGlobals.soundId;
            break;
        case 35:
            ReadScriptPitchParameters(channel, reader, 6);
            channel->pitchMotion = PITCH_MOTION_RISE_HOLD_FALL;
            break;
        default:
            break;
    }
    return SCRIPT_CONTINUE;
}

/* The decomp types scripts as s16 pairs; they are read as the big-endian words the data holds. */
u8 func_800C4350(u8 id, f32* position, s16* script)
{
    if (id == 0) {
        id = func_800C2E04();
    }
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL) {
        return 0;
    }
    if (position != NULL) {
        memcpy(channel->position, position, sizeof(channel->position));
        channel->isPositioned = true;
    }
    if (script == NULL) {
        StartChannel(id);
        return id;
    }
    ScriptReader reader = { (const u32*)script, 0 };
    bool shouldStart = false;
    s16 instruction;
    while ((instruction = ReadScriptWord(&reader)) != 0) {
        ScriptResult result = RunScriptInstruction(id, instruction, &reader, &shouldStart);
        if (result == SCRIPT_RETURN) {
            return id;
        }
        if (result == SCRIPT_FREED) {
            return 0;
        }
    }
    if (shouldStart) {
        StartChannel(id);
    }
    return id;
}

/*
 * The game's pooled sounds (eggs, bee buzz, first-person clicks): a channel per request that is freed once
 * it falls silent. The category's voice limit is not kept.
 */
s32 func_8010D930(s32 category, s32 roomMode, f32* position, const u32* script)
{
    u8 id = func_800C2E04();
    SoundChannel* channel = GetChannel(id);
    if (channel == NULL) {
        return 0;
    }
    if (position != NULL) {
        func_800C3584(id, POOLED_INNER_RADIUS, POOLED_OUTER_RADIUS);
    }
    func_800C4350(id, position, (s16*)script);
    channel->playType = PLAY_TYPE_ONCE;
    StartChannel(id);
    return 1;
}
