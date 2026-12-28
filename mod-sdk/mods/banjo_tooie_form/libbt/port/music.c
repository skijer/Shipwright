#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "assets.h"

/*
 * The game's music as the player's moves drive it: core2's track calls (func_800FC660 plays, func_800FC74C
 * stops, func_800FCAE0 fades) become BtMusicEvents. BtMusic plays a track as core1's sequence player does:
 * asset FIRST_SEQUENCE_ASSET + track is a u32 division, a u32 track count and the tracks' offsets, each track
 * in libultra's compressed MIDI (note-ons carry their length, 0xFE repeats an earlier run of bytes, metas 0x2E
 * and 0x2D loop), and MIDI program n plays the sound bank's instrument group n.
 */
#define FIRST_SEQUENCE_ASSET 0x1DDD
#define ASSET_TYPE_SEQUENCE 0x9
#define SEQUENCE_HEADER_SIZE 8
#define MAX_SEQUENCE_TRACKS 16
#define EVENT_QUEUE_CAPACITY 32
#define MAX_PLAYING_TRACKS 8
#define MIDI_PROGRAM_COUNT 128
/* A malformed loop of zero length must not hang the audio thread. */
#define MAX_EVENTS_PER_TRACK_STEP 4096
#define MIDI_CHANNEL_COUNT 16
#define VOICE_COUNT 32
#define MAX_VOLUME 0x7FFF
#define MIDI_MAX 127.0f
#define MIDI_CENTRE 64
#define PITCH_BEND_CENTRE 8192
#define DEFAULT_TEMPO_MICROSECONDS 500000.0
#define MICROSECONDS_PER_SECOND 1000000.0
#define CENTS_PER_KEY 100
#define CENTS_PER_OCTAVE 1200.0f
/* The game's osAiSetFrequency(0x5622): samples play at this rate times their pitch. */
#define SYNTHESIS_RATE 22050.0f
#define QUARTER_TURN 0.78539816f
#define MAX_RENDER_CHUNK 256u
/* func_800FB968 moves a fading track's volume by the fade's step once per game frame, at 30 frames a second. */
#define FADE_STEPS_PER_SECOND 30.0f
/* func_800C7618 moves a mode's tune in and out by this step a frame. */
#define MODE_FADE_STEP 0x3E8
#define NO_MODE 1
#define FULL_VOLUME_TARGET (-1)

#define BLOCK_CODE 0xFE
#define STATUS_BIT 0x80
#define META_EVENT 0xFF
#define META_TEMPO 0x51
#define META_END_OF_TRACK 0x2F
#define META_LOOP_START 0x2E
#define META_LOOP_END 0x2D
#define LOOP_FOREVER 0xFF
#define LOOP_END_SIZE 6
#define NOTE_OFF 0x80
#define NOTE_ON 0x90
#define KEY_PRESSURE 0xA0
#define CONTROLLER 0xB0
#define PROGRAM_CHANGE 0xC0
#define CHANNEL_PRESSURE 0xD0
#define PITCH_BEND 0xE0
#define CONTROLLER_VOLUME 7
#define CONTROLLER_PAN 10

typedef struct TrackVolume {
    s32 trackId;
    s32 volume;
} TrackVolume;

/* D_8003F600's entries for the tracks the player's code starts; the others play at full volume. */
static const TrackVolume kTrackVolumes[] = {
    { 0x5, 0x6D60 },  { 0x8, 0x6D60 },  { 0xB, 0x4E20 },  { 0xD, 0x6D60 },  { 0xE, 0x6D60 },
    { 0xF, 0x7D00 },  { 0x17, 0x4E20 }, { 0x19, 0x3A98 }, { 0x1B, 0x61A8 }, { 0x1C, 0x3A98 },
    { 0x2B, 0x6D60 }, { 0x60, 0x6D60 }, { 0x68, 0x4E20 }, { 0x74, 0x4E20 }, { 0x1F, 0x6D60 },
    { 0x20, 0x6D60 }, { 0x64, 0x4E20 }, { 0x65, 0x4E20 }, { 0x66, 0x4E20 }, { 0x7E, 0x55F0 },
    { 0x82, 0x55F0 },
};

/*
 * D_8011A910: the tune func_800C77DC plays for each move mode the player wears: 1 none, 2 Wading Boots (and
 * Kazooie's stilts), 3 Turbo Trainers, 4 Baby Kazooie, 5 Springy Step Shoes, 6 Claw Clamber Boots.
 */
static const s32 kModeTracks[] = { 0, 0, 0x20, 0x1F, 0x64, 0x65, 0x66, 0x7E, 0x82 };

typedef struct SequenceTrack {
    bool isPlaying;
    u32 position;
    u32 repeatPosition;
    u32 repeatLength;
    u8 runningStatus;
    double nextTick;
} SequenceTrack;

typedef struct MidiChannel {
    s32 program;
    s32 volume;
    s32 pan;
    s32 pitchBend;
} MidiChannel;

typedef struct Voice {
    bool isActive;
    bool isReleasing;
    u8 channel;
    u8 key;
    InstrumentSound instrument;
    f32 keyPitch;
    f32 velocityGain;
    double position;
    double endTick;
    f32 ageSeconds;
    f32 releaseStartLevel;
    f32 releaseSeconds;
} Voice;

struct BtMusic {
    u8* sequence;
    size_t sequenceSize;
    u32 division;
    u32 trackCount;
    f32 trackGain;
    double tempoMicroseconds;
    double tick;
    SequenceTrack tracks[MAX_SEQUENCE_TRACKS];
    MidiChannel channels[MIDI_CHANNEL_COUNT];
    Voice voices[VOICE_COUNT];
};

typedef struct PlayingTrack {
    bool isPlaying;
    bool isStoppingWhenSilent;
    s32 trackId;
    s32 volume;
    f32 fadeSecondsLeft;
} PlayingTrack;

static BtMusicEvent eventQueue[EVENT_QUEUE_CAPACITY];
static uint32_t queuedEventCount;
static bool hasReportedFullQueue;
static PlayingTrack playingTracks[MAX_PLAYING_TRACKS];
static s32 musicMode = NO_MODE;

static void QueueMusicEvent(BtMusicEventType type, s32 trackId, f32 volume, f32 fadeSeconds)
{
    if (queuedEventCount >= EVENT_QUEUE_CAPACITY) {
        if (!hasReportedFullQueue) {
            LogMessage(BT_LOG_WARNING, "music event queue full: call bt_take_music_events each frame");
            hasReportedFullQueue = true;
        }
        return;
    }
    BtMusicEvent event = { type, trackId, volume, fadeSeconds };
    eventQueue[queuedEventCount++] = event;
}

static PlayingTrack* FindPlayingTrack(s32 trackId)
{
    for (s32 index = 0; index < ARRLEN(playingTracks); index++) {
        if (playingTracks[index].isPlaying && playingTracks[index].trackId == trackId) {
            return &playingTracks[index];
        }
    }
    return NULL;
}

static PlayingTrack* TakePlayingTrack(s32 trackId)
{
    PlayingTrack* playing = FindPlayingTrack(trackId);
    for (s32 index = 0; index < ARRLEN(playingTracks) && playing == NULL; index++) {
        if (!playingTracks[index].isPlaying) {
            playing = &playingTracks[index];
        }
    }
    return playing;
}

uint32_t bt_take_music_events(BtMusicEvent* outEvents, uint32_t capacity)
{
    uint32_t count = queuedEventCount < capacity ? queuedEventCount : capacity;
    memcpy(outEvents, eventQueue, sizeof(BtMusicEvent) * count);
    memmove(eventQueue, eventQueue + count, sizeof(BtMusicEvent) * (queuedEventCount - count));
    queuedEventCount -= count;
    hasReportedFullQueue = false;
    return count;
}

void func_800FC660(s32 trackId)
{
    PlayingTrack* playing = TakePlayingTrack(trackId);
    if (playing != NULL) {
        memset(playing, 0, sizeof(*playing));
        playing->isPlaying = true;
        playing->trackId = trackId;
        playing->volume = MAX_VOLUME;
    }
    QueueMusicEvent(BT_MUSIC_EVENT_PLAY, trackId, 1.0f, 0.0f);
}

/* Starts the track unless it plays already: Mumbo's pad spell loops its tune this way. */
void func_800FC6B0(u32 trackId)
{
    if (FindPlayingTrack((s32)trackId) == NULL) {
        func_800FC660((s32)trackId);
    }
}

void func_800FC74C(u32 trackId)
{
    PlayingTrack* playing = FindPlayingTrack((s32)trackId);
    if (playing != NULL) {
        playing->isPlaying = false;
    }
    QueueMusicEvent(BT_MUSIC_EVENT_STOP, (s32)trackId, 0.0f, 0.0f);
}

/* The volume steps toward targetVolume (negative: full) by stepPerFrame each game frame. */
void func_800FCAE0(u32 trackId, u32 targetVolume, u32 stepPerFrame)
{
    PlayingTrack* playing = FindPlayingTrack((s32)trackId);
    s32 target = (s32)targetVolume < 0 ? MAX_VOLUME : (s32)targetVolume;
    s32 from = playing != NULL ? playing->volume : MAX_VOLUME;
    f32 seconds = stepPerFrame > 0 ? (f32)abs(from - target) / (stepPerFrame * FADE_STEPS_PER_SECOND) : 0.0f;
    if (playing != NULL) {
        playing->volume = target;
        playing->fadeSecondsLeft = seconds;
    }
    QueueMusicEvent(BT_MUSIC_EVENT_FADE, (s32)trackId, (f32)target / MAX_VOLUME, seconds);
}

/* The track stops once a fade has taken it to silence. */
void func_800FCA90(u32 trackId)
{
    PlayingTrack* playing = FindPlayingTrack((s32)trackId);
    if (playing == NULL) {
        return;
    }
    playing->isStoppingWhenSilent = true;
    if (playing->volume == 0 && playing->fadeSecondsLeft <= 0.0f) {
        func_800FC74C(trackId);
    }
}

s32 func_800FCCD4(s32 trackId)
{
    return FindPlayingTrack(trackId) != NULL;
}

/* Game thread, every step: stops the tracks whose fade to silence is over. */
void UpdateMusic(f32 deltaSeconds)
{
    for (s32 index = 0; index < ARRLEN(playingTracks); index++) {
        PlayingTrack* playing = &playingTracks[index];
        if (!playing->isPlaying) {
            continue;
        }
        playing->fadeSecondsLeft -= deltaSeconds;
        if (playing->isStoppingWhenSilent && playing->volume == 0 && playing->fadeSecondsLeft <= 0.0f) {
            func_800FC74C((u32)playing->trackId);
        }
    }
}

static s32 GetModeTrack(s32 mode)
{
    return mode > 0 && mode < ARRLEN(kModeTracks) ? kModeTracks[mode] : 0;
}

/* func_800C7618: a playing tune fades in again, otherwise it starts; a leaving tune fades out and stops. */
static void FadeModeTrack(s32 trackId, bool isEntering)
{
    if (!isEntering) {
        func_800FCAE0((u32)trackId, 0, MODE_FADE_STEP);
        func_800FCA90((u32)trackId);
    } else if (func_800FCCD4(trackId)) {
        func_800FCAE0((u32)trackId, (u32)FULL_VOLUME_TARGET, MODE_FADE_STEP);
    } else {
        func_800FC660(trackId);
    }
}

/* The level music's ducking (func_800FEC60/func_800FECB8) is the host's to do. */
void func_800C77DC(s32 mode)
{
    s32 leavingTrack = GetModeTrack(musicMode);
    s32 enteringTrack = GetModeTrack(mode);
    musicMode = mode;
    if (leavingTrack != 0 && leavingTrack != enteringTrack) {
        FadeModeTrack(leavingTrack, false);
    }
    if (enteringTrack != 0) {
        FadeModeTrack(enteringTrack, true);
    }
}

static s32 GetTrackVolume(s32 trackId)
{
    for (s32 index = 0; index < ARRLEN(kTrackVolumes); index++) {
        if (kTrackVolumes[index].trackId == trackId) {
            return kTrackVolumes[index].volume;
        }
    }
    return MAX_VOLUME;
}

static u8 PeekSequenceByte(const BtMusic* music, u32 position)
{
    return position < music->sequenceSize ? music->sequence[position] : 0;
}

/* libultra's __getTrackByte: 0xFE hi lo length repeats length bytes from (hi lo) bytes before the 0xFE. */
static u8 ReadTrackByte(const BtMusic* music, SequenceTrack* track)
{
    if (track->repeatLength > 0) {
        track->repeatLength--;
        return PeekSequenceByte(music, track->repeatPosition++);
    }
    if (track->position >= music->sequenceSize) {
        track->isPlaying = false;
        return 0;
    }
    u8 value = PeekSequenceByte(music, track->position++);
    if (value != BLOCK_CODE) {
        return value;
    }
    u8 next = PeekSequenceByte(music, track->position++);
    if (next == BLOCK_CODE) {
        return value;
    }
    u32 distance = ((u32)next << 8) | PeekSequenceByte(music, track->position++);
    track->repeatLength = PeekSequenceByte(music, track->position++);
    track->repeatPosition = track->position - (distance + 4);
    if (track->repeatLength == 0 || track->repeatPosition >= track->position) {
        track->isPlaying = false;
        return 0;
    }
    track->repeatLength--;
    return PeekSequenceByte(music, track->repeatPosition++);
}

static u32 ReadVariableLength(const BtMusic* music, SequenceTrack* track)
{
    u32 value = 0;
    for (int byteCount = 0; byteCount < 4; byteCount++) {
        u8 part = ReadTrackByte(music, track);
        value = (value << 7) | (part & 0x7F);
        if ((part & STATUS_BIT) == 0) {
            break;
        }
    }
    return value;
}

/* The loop end's counter lives in the sequence itself, as in libultra: 0xFF repeats forever. */
static void EndLoop(BtMusic* music, SequenceTrack* track)
{
    u32 at = track->position;
    if (at + LOOP_END_SIZE > music->sequenceSize) {
        track->isPlaying = false;
        return;
    }
    u8 loopCount = music->sequence[at];
    u8 remaining = music->sequence[at + 1];
    if (remaining == 0) {
        music->sequence[at + 1] = loopCount;
        track->position += LOOP_END_SIZE;
        return;
    }
    if (remaining != LOOP_FOREVER) {
        music->sequence[at + 1] = remaining - 1;
    }
    u32 distance = ReadBigEndian32(music->sequence + at + 2);
    track->position = at + LOOP_END_SIZE - distance;
}

static void RunMetaEvent(BtMusic* music, SequenceTrack* track)
{
    u8 type = ReadTrackByte(music, track);
    switch (type) {
        case META_TEMPO: {
            u32 tempo = (u32)ReadTrackByte(music, track) << 16;
            tempo |= (u32)ReadTrackByte(music, track) << 8;
            tempo |= ReadTrackByte(music, track);
            music->tempoMicroseconds = tempo > 0 ? tempo : DEFAULT_TEMPO_MICROSECONDS;
            break;
        }
        case META_LOOP_START:
            ReadTrackByte(music, track);
            ReadTrackByte(music, track);
            break;
        case META_LOOP_END:
            EndLoop(music, track);
            break;
        case META_END_OF_TRACK:
            track->isPlaying = false;
            break;
        default:
            LogMessage(BT_LOG_DEBUG, "music meta event 0x%X ends its track", type);
            track->isPlaying = false;
            break;
    }
}

static f32 CentsToRatio(f32 cents)
{
    return powf(2.0f, cents / CENTS_PER_OCTAVE);
}

static Voice* TakeVoice(BtMusic* music)
{
    Voice* oldest = &music->voices[0];
    for (u32 index = 0; index < VOICE_COUNT; index++) {
        Voice* voice = &music->voices[index];
        if (!voice->isActive) {
            return voice;
        }
        bool isQuieter = voice->isReleasing && !oldest->isReleasing;
        if (isQuieter || (voice->isReleasing == oldest->isReleasing && voice->ageSeconds > oldest->ageSeconds)) {
            oldest = voice;
        }
    }
    return oldest;
}

static void StartNote(BtMusic* music, u8 channel, u8 key, u8 velocity, u32 lengthTicks)
{
    InstrumentSound instrument;
    if (velocity == 0 || !GetInstrumentSound(music->channels[channel].program, key, velocity, &instrument)) {
        return;
    }
    Voice* voice = TakeVoice(music);
    memset(voice, 0, sizeof(*voice));
    voice->isActive = true;
    voice->channel = channel;
    voice->key = key;
    voice->instrument = instrument;
    voice->keyPitch = CentsToRatio((f32)((key - instrument.keyBase) * CENTS_PER_KEY + instrument.detuneCents));
    voice->velocityGain = velocity / MIDI_MAX;
    voice->endTick = music->tick + lengthTicks;
}

static f32 GetEnvelopeLevel(const Voice* voice)
{
    const BtSound* sound = &voice->instrument.sound;
    f32 seconds = voice->ageSeconds;
    if (seconds < sound->attackSeconds) {
        return sound->attackLevel * seconds / sound->attackSeconds;
    }
    if (sound->decaySeconds < 0.0f) {
        return sound->attackLevel;
    }
    f32 decayed = (seconds - sound->attackSeconds) / fmaxf(sound->decaySeconds, 1e-6f);
    return decayed >= 1.0f ? sound->decayLevel : sound->attackLevel + (sound->decayLevel - sound->attackLevel) * decayed;
}

static void ReleaseVoice(Voice* voice)
{
    if (voice->isReleasing) {
        return;
    }
    voice->releaseStartLevel = GetEnvelopeLevel(voice);
    voice->isReleasing = true;
    voice->releaseSeconds = 0.0f;
}

static void ReleaseKey(BtMusic* music, u8 channel, u8 key)
{
    for (u32 index = 0; index < VOICE_COUNT; index++) {
        Voice* voice = &music->voices[index];
        if (voice->isActive && voice->channel == channel && voice->key == key) {
            ReleaseVoice(voice);
        }
    }
}

static void RunController(BtMusic* music, u8 channel, u8 controller, u8 value)
{
    switch (controller) {
        case CONTROLLER_VOLUME:
            music->channels[channel].volume = value;
            break;
        case CONTROLLER_PAN:
            music->channels[channel].pan = value;
            break;
        default:
            break;
    }
}

static void RunChannelEvent(BtMusic* music, SequenceTrack* track, u8 status, u8 first)
{
    u8 channel = status & 0xF;
    switch (status & 0xF0) {
        case NOTE_ON: {
            u8 velocity = ReadTrackByte(music, track);
            StartNote(music, channel, first, velocity, ReadVariableLength(music, track));
            break;
        }
        case NOTE_OFF:
            ReadTrackByte(music, track);
            ReleaseKey(music, channel, first);
            break;
        case KEY_PRESSURE:
            ReadTrackByte(music, track);
            break;
        case CONTROLLER:
            RunController(music, channel, first, ReadTrackByte(music, track));
            break;
        case PROGRAM_CHANGE:
            music->channels[channel].program = first;
            break;
        case CHANNEL_PRESSURE:
            break;
        case PITCH_BEND:
            music->channels[channel].pitchBend = (((s32)ReadTrackByte(music, track) << 7) | first) - PITCH_BEND_CENTRE;
            break;
        default:
            LogMessage(BT_LOG_DEBUG, "music status 0x%X ends its track", status);
            track->isPlaying = false;
            break;
    }
}

static void RunTrackEvent(BtMusic* music, SequenceTrack* track)
{
    u8 value = ReadTrackByte(music, track);
    if (value == META_EVENT) {
        RunMetaEvent(music, track);
    } else if (value & STATUS_BIT) {
        track->runningStatus = value;
        RunChannelEvent(music, track, value, ReadTrackByte(music, track));
    } else {
        RunChannelEvent(music, track, track->runningStatus, value);
    }
    if (track->isPlaying) {
        track->nextTick += ReadVariableLength(music, track);
    }
}

static void RunDueEvents(BtMusic* music)
{
    for (u32 index = 0; index < music->trackCount; index++) {
        SequenceTrack* track = &music->tracks[index];
        for (s32 count = 0; track->isPlaying && track->nextTick <= music->tick; count++) {
            if (count >= MAX_EVENTS_PER_TRACK_STEP) {
                track->isPlaying = false;
                break;
            }
            RunTrackEvent(music, track);
        }
    }
    for (u32 index = 0; index < VOICE_COUNT; index++) {
        Voice* voice = &music->voices[index];
        if (voice->isActive && voice->endTick <= music->tick) {
            ReleaseVoice(voice);
        }
    }
}

static double GetNextEventTick(const BtMusic* music)
{
    double next = INFINITY;
    for (u32 index = 0; index < music->trackCount; index++) {
        if (music->tracks[index].isPlaying) {
            next = fmin(next, music->tracks[index].nextTick);
        }
    }
    for (u32 index = 0; index < VOICE_COUNT; index++) {
        const Voice* voice = &music->voices[index];
        if (voice->isActive && !voice->isReleasing) {
            next = fmin(next, voice->endTick);
        }
    }
    return next;
}

/* A negative level once the voice is over. */
static f32 AdvanceEnvelope(Voice* voice, f32 frameSeconds)
{
    if (!voice->isReleasing) {
        f32 level = GetEnvelopeLevel(voice);
        voice->ageSeconds += frameSeconds;
        return level;
    }
    f32 length = voice->instrument.sound.releaseSeconds;
    if (voice->releaseSeconds >= length) {
        return -1.0f;
    }
    voice->releaseSeconds += frameSeconds;
    return voice->releaseStartLevel * (1.0f - voice->releaseSeconds / length);
}

static f32 ReadVoiceSample(const Voice* voice)
{
    const BtSound* sound = &voice->instrument.sound;
    u32 at = (u32)voice->position;
    u32 end = sound->isLooping ? sound->loopEnd : sound->sampleCount;
    u32 next = at + 1;
    if (next >= end) {
        next = sound->isLooping ? sound->loopStart : at;
    }
    f32 blend = (f32)(voice->position - at);
    return sound->samples[at] + (sound->samples[next] - sound->samples[at]) * blend;
}

/* False once the samples run out. */
static bool AdvanceVoicePosition(Voice* voice, double step)
{
    const BtSound* sound = &voice->instrument.sound;
    voice->position += step;
    if (!sound->isLooping) {
        return voice->position < sound->sampleCount;
    }
    double loopLength = (double)sound->loopEnd - sound->loopStart;
    while (voice->position >= sound->loopEnd && loopLength > 0.0) {
        voice->position -= loopLength;
    }
    return true;
}

static void MixVoice(BtMusic* music, Voice* voice, float* stereoFrames, uint32_t frameCount, uint32_t sampleRate,
                     f32 volume)
{
    const MidiChannel* channel = &music->channels[voice->channel];
    const BtSound* sound = &voice->instrument.sound;
    f32 bend = CentsToRatio((f32)voice->instrument.bendRangeCents * channel->pitchBend / PITCH_BEND_CENTRE);
    double step = SYNTHESIS_RATE * voice->keyPitch * bend / sampleRate;
    f32 gain = volume * music->trackGain * voice->velocityGain * sound->gain * (channel->volume / MIDI_MAX);
    f32 pan = fminf(fmaxf((channel->pan + sound->pan * MIDI_CENTRE) / MIDI_MAX, 0.0f), 1.0f);
    f32 left = cosf(pan * 2.0f * QUARTER_TURN) * gain;
    f32 right = sinf(pan * 2.0f * QUARTER_TURN) * gain;
    f32 frameSeconds = 1.0f / sampleRate;
    for (uint32_t frame = 0; frame < frameCount; frame++) {
        f32 level = AdvanceEnvelope(voice, frameSeconds);
        if (level < 0.0f) {
            voice->isActive = false;
            return;
        }
        f32 sample = ReadVoiceSample(voice) * level;
        stereoFrames[frame * 2] += sample * left;
        stereoFrames[frame * 2 + 1] += sample * right;
        if (!AdvanceVoicePosition(voice, step)) {
            voice->isActive = false;
            return;
        }
    }
}

static bool IsSounding(const BtMusic* music)
{
    for (u32 index = 0; index < music->trackCount; index++) {
        if (music->tracks[index].isPlaying) {
            return true;
        }
    }
    for (u32 index = 0; index < VOICE_COUNT; index++) {
        if (music->voices[index].isActive) {
            return true;
        }
    }
    return false;
}

bool bt_music_render(BtMusic* music, float* stereoFrames, uint32_t frameCount, uint32_t sampleRate, float volume)
{
    if (music == NULL || sampleRate == 0) {
        return false;
    }
    for (uint32_t done = 0; done < frameCount;) {
        RunDueEvents(music);
        double framesPerTick = music->tempoMicroseconds / MICROSECONDS_PER_SECOND / music->division * sampleRate;
        double framesToEvent = ceil((GetNextEventTick(music) - music->tick) * framesPerTick);
        uint32_t chunk = frameCount - done;
        chunk = chunk < MAX_RENDER_CHUNK ? chunk : MAX_RENDER_CHUNK;
        if (framesToEvent >= 1.0 && framesToEvent < chunk) {
            chunk = (uint32_t)framesToEvent;
        }
        for (u32 index = 0; index < VOICE_COUNT; index++) {
            if (music->voices[index].isActive) {
                MixVoice(music, &music->voices[index], stereoFrames + done * 2, chunk, sampleRate, volume);
            }
        }
        music->tick += chunk / framesPerTick;
        done += chunk;
    }
    return IsSounding(music);
}

/* Every byte that reads as a program change names an instrument to decode now, before any thread renders. */
static void DecodeInstruments(const BtMusic* music)
{
    bool isDecoded[MIDI_PROGRAM_COUNT] = { false };
    for (size_t at = SEQUENCE_HEADER_SIZE; at + 1 < music->sequenceSize; at++) {
        u8 program = music->sequence[at + 1];
        if ((music->sequence[at] & 0xF0) == PROGRAM_CHANGE && program < ARRLEN(isDecoded) && !isDecoded[program]) {
            isDecoded[program] = DecodeInstrument(program);
        }
    }
}

static bool ReadSequenceHeader(BtMusic* music)
{
    if (music->sequenceSize < SEQUENCE_HEADER_SIZE) {
        return false;
    }
    music->division = ReadBigEndian32(music->sequence);
    music->trackCount = ReadBigEndian32(music->sequence + 4);
    size_t headerSize = SEQUENCE_HEADER_SIZE + (size_t)music->trackCount * 4;
    if (music->division == 0 || music->trackCount > MAX_SEQUENCE_TRACKS || headerSize > music->sequenceSize) {
        return false;
    }
    for (u32 index = 0; index < music->trackCount; index++) {
        SequenceTrack* track = &music->tracks[index];
        track->position = ReadBigEndian32(music->sequence + SEQUENCE_HEADER_SIZE + index * 4);
        track->isPlaying = track->position >= headerSize && track->position < music->sequenceSize;
        if (track->isPlaying) {
            track->nextTick = ReadVariableLength(music, track);
        }
    }
    return true;
}

static void ResetChannels(BtMusic* music)
{
    for (u32 index = 0; index < MIDI_CHANNEL_COUNT; index++) {
        music->channels[index].volume = (s32)MIDI_MAX;
        music->channels[index].pan = MIDI_CENTRE;
    }
}

BtMusic* bt_music_create(int32_t trackId)
{
    size_t size = 0;
    int32_t assetId = FIRST_SEQUENCE_ASSET + trackId;
    if (trackId <= 0 || GetAssetType(assetId) != ASSET_TYPE_SEQUENCE) {
        return NULL;
    }
    const uint8_t* sequence = GetAsset(assetId, &size);
    if (sequence == NULL) {
        return NULL;
    }
    BtMusic* music = calloc(1, sizeof(BtMusic));
    if (music == NULL) {
        return NULL;
    }
    music->sequence = malloc(size);
    if (music->sequence == NULL) {
        free(music);
        return NULL;
    }
    memcpy(music->sequence, sequence, size);
    music->sequenceSize = size;
    music->tempoMicroseconds = DEFAULT_TEMPO_MICROSECONDS;
    music->trackGain = (f32)GetTrackVolume(trackId) / MAX_VOLUME;
    ResetChannels(music);
    if (!ReadSequenceHeader(music)) {
        bt_music_destroy(music);
        return NULL;
    }
    DecodeInstruments(music);
    return music;
}

void bt_music_destroy(BtMusic* music)
{
    if (music == NULL) {
        return;
    }
    free(music->sequence);
    free(music);
}
