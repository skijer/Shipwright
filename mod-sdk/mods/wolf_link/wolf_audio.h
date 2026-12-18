// The wolf's sound engine: a port of the parts of TP's JAudio2 a sound effect runs on (JAISe, JASTrack, JASSeqParser,
// JASChannel, JASOscillator), heard through OoT's own sfx channel computations. Everything here runs on the audio
// thread.
#ifndef WOLF_AUDIO_H
#define WOLF_AUDIO_H

#include <stdbool.h>
#include <stdint.h>
#include "z64.h"
#include "macros.h"
#include "extract/wolf_blob_layout.h"

#define WOLF_AUDIO_RATE 32000.0f
// JASDriver: TP's DSP renders and its sequencer ticks once per subframe of 80 samples.
#define WOLF_AUDIO_SUBFRAME 80
#define WOLF_TRACK_CHILDREN 16
#define WOLF_TRACK_NOTES 8
#define WOLF_TRACK_PORTS 16
#define WOLF_TRACK_REGISTERS 14
#define WOLF_TRACK_STACK 8
#define WOLF_OSCILLATORS 2
#define WOLF_TRACK_POOL 160
#define WOLF_CHANNEL_POOL 64
#define WOLF_VOICES 24
#define WOLF_FILTER_TAPS 8

typedef enum {
    WOLF_PARAM_VOLUME,
    WOLF_PARAM_PITCH,
    WOLF_PARAM_FXMIX,
    WOLF_PARAM_PAN,
    WOLF_PARAM_DOLBY,
    WOLF_PARAM_DIST_FILTER,
    WOLF_PARAM_COUNT,
} WolfTrackParam;

typedef enum {
    WOLF_OSC_TARGET_VOLUME,
    WOLF_OSC_TARGET_PITCH,
    WOLF_OSC_TARGET_PAN,
    WOLF_OSC_TARGET_FXMIX,
    WOLF_OSC_TARGET_DOLBY,
    WOLF_OSC_TARGET_VIBRATO,
    WOLF_OSC_TARGET_TREMOLO,
} WolfOscTarget;

typedef struct {
    s16 mode;
    s16 time;
    s16 value;
} WolfEnvPoint;

typedef struct {
    u32 target;
    f32 rate;
    const WolfEnvPoint* attack;
    const WolfEnvPoint* release;
    f32 scale;
    f32 vertex;
} WolfOscData;

typedef struct {
    u8 key;
    u16 release;
    s32 wave;
    f32 volume;
    f32 pitch;
    f32 pan;
} WolfKeyRegion;

typedef struct {
    u8 bank;
    u8 program;
    bool isPercussion;
    f32 volume;
    f32 pitch;
    const WolfOscData* oscillators[WOLF_OSCILLATORS];
    u32 regionCount;
    const WolfKeyRegion* regions;
} WolfInstrument;

typedef struct {
    const s16* pcm;
    u32 sampleCount;
    f32 sampleRate;
    u8 baseKey;
    bool isLooping;
    u32 loopStart;
    u32 loopEnd;
} WolfWave;

// A sound effect as JAISe starts it: its sequence and its JAUSoundTableItem; voices are heard on OoT's voice bank.
typedef struct {
    char name[WOLF_BLOB_SOUND_NAME_SIZE];
    u32 sequenceStart;
    f32 volume;
    f32 pitch;
    u32 randomBits;
    bool isVoice;
} WolfSound;

typedef struct {
    const u8* sequences;
    u32 sequenceSize;
    WolfInstrument* instruments;
    u32 instrumentCount;
    WolfKeyRegion* regions;
    WolfOscData* oscillators;
    u32 oscillatorCount;
    WolfEnvPoint* envelope;
    u32 envelopeCount;
    WolfWave* waves;
    u32 waveCount;
} WolfAudioBank;

// JASSoundParams.
typedef struct {
    f32 volume;
    f32 fxmix;
    f32 pitch;
    f32 pan;
    f32 dolby;
} WolfSoundParams;

// JASChannelParams: the track chain's sum, which its channels take each update.
typedef struct {
    f32 volume;
    f32 pitch;
    f32 bend;
    f32 pan;
    f32 fxmix;
    f32 dolby;
} WolfChannelParams;

// JASOscillator: state 0 stopped, 1 attack, 2 held, 3 releasing along its table, 4 direct release.
typedef struct {
    const WolfOscData* data;
    f32 time;
    f32 value;
    f32 from;
    f32 to;
    u16 point;
    u16 directRelease;
    u8 curve;
    u8 state;
} WolfOscillator;

typedef struct {
    f32 phase;
    f32 depth;
    f32 pitch;
    u16 delay;
    u16 delayLeft;
} WolfLfo;

typedef struct WolfTrack WolfTrack;
typedef struct WolfChannel WolfChannel;
typedef struct WolfVoice WolfVoice;

typedef enum {
    WOLF_CHANNEL_STOPPED,
    WOLF_CHANNEL_PLAYING,
    WOLF_CHANNEL_RELEASING,
} WolfChannelStatus;

struct WolfChannel {
    bool isUsed;
    bool hasStarted;
    bool isEnding;
    u8 status;
    // The track that owns the note; NULL once JASChannel::free orphans it to finish its release alone.
    WolfTrack* track;
    WolfVoice* voice;
    const WolfWave* wave;
    u32 updateTimer;
    s32 key;
    u32 velocity;
    f32 keySweep;
    f32 keySweepTarget;
    u32 keySweepCount;
    WolfChannelParams params;
    WolfSoundParams soundParams;
    WolfOscillator oscillators[WOLF_OSCILLATORS];
    WolfLfo vibrato;
    WolfLfo tremolo;
    f64 position;
    f32 step;
    f32 volume;
    f32 targetVolume;
    f32 fxmix;
};

typedef struct {
    f32 value;
    f32 target;
    u32 count;
} WolfMoveParam;

typedef enum {
    WOLF_TRACK_FREE,
    WOLF_TRACK_RUN,
    WOLF_TRACK_STOPPED,
} WolfTrackStatus;

// JASTrack with its JASSeqCtrl, JASSeqReader, JASTrackPort, JASRegisterParam and one TChannelMgr.
struct WolfTrack {
    bool isUsed;
    u8 status;
    WolfVoice* voice;
    WolfTrack* parent;
    WolfTrack* children[WOLF_TRACK_CHILDREN];
    WolfChannel* channels[WOLF_TRACK_NOTES];
    WolfChannelParams channelParams;
    const WolfSoundParams* soundParams;
    u32 cursor;
    u32 returnStack[WOLF_TRACK_STACK];
    u16 loopCounts[WOLF_TRACK_STACK];
    u8 stackDepth;
    s32 waitTicks;
    bool waitsNoteFinish;
    bool isInInterrupt;
    u32 interruptReturn;
    u32 interruptTable;
    u16 interruptsPending;
    u16 interruptMask;
    u8 timerRepeats;
    u32 timer;
    u32 timerReload;
    u16 ports[WOLF_TRACK_PORTS];
    u16 portsImported;
    u16 portsExported;
    u16 registers[WOLF_TRACK_REGISTERS];
    WolfMoveParam params[WOLF_PARAM_COUNT];
    WolfOscData oscParams[WOLF_OSCILLATORS];
    WolfEnvPoint oscPoints[4];
    f32 tickCounter;
    f32 ticksPerSubframe;
    f32 vibratoDepth;
    f32 vibratoPitch;
    f32 tremoloDepth;
    f32 tremoloPitch;
    u16 vibratoDelay;
    u16 tremoloDelay;
    f32 panPower;
    f32 tempoRate;
    u16 directRelease;
    u16 tempo;
    u16 timebase;
    s8 transpose;
    u8 latestKey;
    u16 bank;
    u16 program;
    u8 bendSense;
    u8 noteOnPriority;
    u8 releasePriority;
    u8 gateRate;
    u32 skipSamples;
    bool usesTempo;
    bool isTied;
    bool hasParamChange;
    bool isStopRequested;
};

// OoT's per-sound properties for the sfx channel a voice plays on (Audio_SetSfxProperties' outputs).
typedef struct {
    f32 dryLeft;
    f32 dryRight;
    f32 reverb;
    f32 freqScale;
    u8 filter;
    bool isLeftInverted;
    bool isRightInverted;
    bool isWetLeftInverted;
    bool isWetRightInverted;
} WolfOotOutput;

// One JAISe: a sound effect's root track, its JAI-level parameters and the OoT sfx channel it is heard through.
struct WolfVoice {
    bool isUsed;
    bool isStopping;
    bool isTrackDone;
    s32 sound;
    s32 levelSlot;
    u32 levelGeneration;
    s32 emitter;
    WolfTrack* track;
    WolfSoundParams mixParams;
    f32 propertyVolume;
    f32 propertyPitch;
    f32 auxPitch;
    f32 auxVolume;
    f32 auxPitchTarget;
    f32 auxVolumeTarget;
    f32 auxPitchStep;
    f32 auxVolumeStep;
    bool hasOotOutput;
    WolfOotOutput oot;
    WolfOotOutput ootTarget;
    u32 ootStepsLeft;
    u8 surroundStereo;
    s16 filter[WOLF_FILTER_TAPS];
    s16 filterHistory[WOLF_FILTER_TAPS];
    s16 sendHistory[WOLF_FILTER_TAPS];
    f32 dry[WOLF_AUDIO_SUBFRAME];
    f32 send[WOLF_AUDIO_SUBFRAME];
};

extern WolfAudioBank gWolfAudio;
extern WolfSound* gSounds;
extern u32 gSoundCount;
extern WolfVoice gWolfVoices[WOLF_VOICES];

// wolf_audio_data.c
bool WolfAudio_Load(const u8* blob, u32 section, u32 blobSize);
const WolfInstrument* WolfAudio_FindInstrument(u16 bank, u16 program);
u32 WolfAudio_NextRandom(void);
f32 WolfAudio_RandomUnit(void);

// wolf_audio_channel.c
WolfChannel* WolfChannel_NoteOn(WolfVoice* voice, u16 bank, u16 program, u32 key, u32 velocity);
void WolfChannel_SetOscillator(WolfChannel* channel, u32 index, const WolfOscData* data);
void WolfChannel_SetDirectRelease(WolfChannel* channel, u16 release);
void WolfChannel_SetKeySweepTarget(WolfChannel* channel, s32 target, u32 count);
void WolfChannel_Release(WolfChannel* channel, u16 directRelease);
void WolfChannel_Free(WolfChannel* channel);
void WolfChannel_UpdateAll(void);
void WolfChannel_RenderAll(void);
bool WolfChannel_IsVoiceSounding(const WolfVoice* voice);
void WolfChannel_StopAll(void);

// wolf_audio_seq.c
WolfTrack* WolfTrack_StartSequence(WolfVoice* voice, u32 start);
void WolfTrack_RequestStop(WolfTrack* track);
// Runs JASTrack::seqMain for one subframe; returns false once the sequence has finished and its track closed.
bool WolfTrack_RunSubframe(WolfTrack* track);
void WolfTrack_ReleaseTree(WolfTrack* track);
void WolfTrack_OnChannelTimer(WolfChannel* channel);
void WolfTrack_OnChannelStop(WolfChannel* channel);
void WolfTrack_ApplyChannelParams(WolfChannel* channel);
void WolfTrack_ForceParamUpdate(WolfTrack* track);

// wolf_audio_oot.c
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    bool isDefault;
} WolfEmitterPos;

void WolfOot_ReadLiveState(void);
bool WolfOot_IsVoiceSilenced(void);
bool WolfOot_AreNewNotesBlocked(void);
void WolfOot_ComputeVoice(WolfVoice* voice, const WolfEmitterPos* pos, bool isVoiceBank);
void WolfOot_MixVoice(WolfVoice* voice, f32* outLeft, f32* outRight, f32* wetLeft, f32* wetRight);
void WolfOot_ProcessReverb(const f32* wetLeft, const f32* wetRight, f32* outLeft, f32* outRight);

#endif
