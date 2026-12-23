#include "wolf_internal.h"

#define LEVEL_SLOTS 8
#define COMMAND_QUEUE_SIZE 64
#define EMITTERS 4
#define NO_EMITTER (-1)
#define SEQLOCK_TRIES 4
// One game frame at 20 frames a second: a tuned level glides to each frame's pitch and volume over it.
#define AUX_GLIDE_SUBFRAMES 20

typedef enum {
    COMMAND_START,
    COMMAND_STOP,
    COMMAND_TUNE,
} CommandKind;

typedef struct {
    u8 kind;
    s8 levelSlot;
    s8 emitter;
    s32 sound;
    u32 generation;
    f32 pitch;
    f32 volume;
} Command;

typedef struct {
    s32 sound;
    u32 generation;
    bool isActive;
    bool isRequested;
    f32 pitch;
    f32 volume;
} LevelSlot;

typedef struct {
    const Actor* actor;
    u32 lastFrame;
} EmitterKey;

WolfVoice gWolfVoices[WOLF_VOICES];

static Command sCommands[COMMAND_QUEUE_SIZE];
static volatile u32 sCommandHead;
static volatile u32 sCommandTail;
static LevelSlot sLevels[LEVEL_SLOTS];
static volatile u32 sLevelEndedGeneration[LEVEL_SLOTS];
static EmitterKey sEmitterKeys[EMITTERS];
static WolfEmitterPos sEmitterPositions[EMITTERS];
static volatile u32 sEmitterSequence;
static WolfEmitterPos sHeardEmitters[EMITTERS];
static s32 sCurrentEmitter = NO_EMITTER;
static u32 sFrame;
static f32 sPendingLeft[WOLF_AUDIO_SUBFRAME];
static f32 sPendingRight[WOLF_AUDIO_SUBFRAME];
static u32 sPendingRead = WOLF_AUDIO_SUBFRAME;

static s32 FindSound(const char* name) {
    for (u32 i = 0; i < gSoundCount; i++) {
        if (strcmp(gSounds[i].name, name) == 0) {
            return (s32)i;
        }
    }
    return -1;
}

#ifdef S2H_MOD
// sfx.c's bank mutes, which no header declares.
extern HOST_DATA u8 gSfxBankMuted[];
#define gSoundBankMuted gSfxBankMuted
#endif

// Audio_PlaySfxGeneral drops a sound whose bank the game has muted (cutscenes, the ocarina...).
static bool IsBankMuted(s32 sound) {
    return gSoundBankMuted[gSounds[sound].isVoice ? BANK_VOICE : BANK_PLAYER];
}

// A full queue drops the request: the game thread only fills free entries, the audio thread empties them.
static bool PushCommand(const Command* command) {
    u32 head = sCommandHead;
    if (head - sCommandTail >= COMMAND_QUEUE_SIZE) {
        return false;
    }
    sCommands[head % COMMAND_QUEUE_SIZE] = *command;
    sCommandHead = head + 1;
    return true;
}

static bool RequestStart(s32 sound, s32 levelSlot, u32 generation, f32 pitch, f32 volume) {
    Command command = { COMMAND_START, (s8)levelSlot, (s8)sCurrentEmitter, sound, generation, pitch, volume };
    return PushCommand(&command);
}

static void RequestLevelCommand(CommandKind kind, s32 slot) {
    const LevelSlot* level = &sLevels[slot];
    Command command = { (u8)kind, (s8)slot, NO_EMITTER, level->sound, level->generation, level->pitch, level->volume };
    PushCommand(&command);
}

static void StartVoice(const char* name, f32 pitch, f32 volume) {
    s32 sound = FindSound(name);
    if (sound >= 0 && !IsBankMuted(sound)) {
        RequestStart(sound, -1, 0, pitch, volume);
    }
}

void PlayVoice(const char* name) {
    StartVoice(name, 1.0f, 1.0f);
}

void PlayVoiceTuned(const char* name, f32 pitch, f32 volume) {
    StartVoice(name, pitch, volume);
}

void PlayVoiceLevel(const char* name) {
    PlayVoiceLevelTuned(name, 1.0f, 1.0f);
}

static bool IsLevelPlaying(s32 slot) {
    return sLevels[slot].isActive && sLevelEndedGeneration[slot] != sLevels[slot].generation;
}

static s32 FindLevel(s32 sound) {
    for (s32 slot = 0; slot < LEVEL_SLOTS; slot++) {
        if (IsLevelPlaying(slot) && sLevels[slot].sound == sound) {
            return slot;
        }
    }
    return -1;
}

static s32 FindFreeLevel(void) {
    for (s32 slot = 0; slot < LEVEL_SLOTS; slot++) {
        if (!IsLevelPlaying(slot)) {
            return slot;
        }
    }
    return -1;
}

static void StartLevel(s32 sound, f32 pitch, f32 volume) {
    s32 slot = FindFreeLevel();
    if (slot < 0 || IsBankMuted(sound)) {
        return;
    }
    LevelSlot* level = &sLevels[slot];
    if (!RequestStart(sound, slot, level->generation + 1, pitch, volume)) {
        return;
    }
    level->sound = sound;
    level->generation++;
    level->isActive = true;
    level->isRequested = true;
    level->pitch = pitch;
    level->volume = volume;
}

// JAISoundStarter::startLevelSound: the sound lives while asked for every frame; one that has finished starts anew.
void PlayVoiceLevelTuned(const char* name, f32 pitch, f32 volume) {
    s32 sound = FindSound(name);
    if (sound < 0) {
        return;
    }
    s32 slot = FindLevel(sound);
    if (slot < 0) {
        StartLevel(sound, pitch, volume);
        return;
    }
    LevelSlot* level = &sLevels[slot];
    level->isRequested = true;
    if (level->pitch != pitch || level->volume != volume) {
        level->pitch = pitch;
        level->volume = volume;
        RequestLevelCommand(COMMAND_TUNE, slot);
    }
}

// Runs once per game frame, paused or not: a level not asked for this frame stops, as JAISound's life time ends.
void UpdateVoiceLevels(void) {
    sFrame++;
    for (s32 slot = 0; slot < LEVEL_SLOTS; slot++) {
        LevelSlot* level = &sLevels[slot];
        if (!IsLevelPlaying(slot)) {
            level->isActive = false;
            continue;
        }
        if (!level->isRequested) {
            RequestLevelCommand(COMMAND_STOP, slot);
            level->isActive = false;
        }
        level->isRequested = false;
    }
}

static s32 FindEmitterSlot(const Actor* actor) {
    s32 oldest = 0;
    for (s32 slot = 0; slot < EMITTERS; slot++) {
        if (sEmitterKeys[slot].actor == actor) {
            return slot;
        }
        if (sEmitterKeys[slot].lastFrame < sEmitterKeys[oldest].lastFrame) {
            oldest = slot;
        }
    }
    return oldest;
}

// Audio_PlaySfxGeneral hears Link from his projectedPos; the position is copied now, as the actor may be gone later.
void SetVoiceEmitter(Actor* actor) {
    if (actor == NULL) {
        sCurrentEmitter = NO_EMITTER;
        return;
    }
    s32 slot = FindEmitterSlot(actor);
    sEmitterKeys[slot].actor = actor;
    sEmitterKeys[slot].lastFrame = sFrame;
    WolfEmitterPos pos = { actor->projectedPos.x, actor->projectedPos.y, actor->projectedPos.z, false };
    sEmitterSequence++;
    sEmitterPositions[slot] = pos;
    sEmitterSequence++;
    sCurrentEmitter = slot;
}

static WolfEmitterPos GetDefaultEmitter(void) {
    WolfEmitterPos pos = { gSfxDefaultPos.x, gSfxDefaultPos.y, gSfxDefaultPos.z, true };
    return pos;
}

// A torn copy is retried; after a few tries the previous positions stand for this update.
static void CopyEmitters(void) {
    for (s32 try = 0; try < SEQLOCK_TRIES; try++) {
        u32 before = sEmitterSequence;
        if ((before & 1) != 0) {
            continue;
        }
        WolfEmitterPos copy[EMITTERS];
        memcpy(copy, sEmitterPositions, sizeof(copy));
        if (sEmitterSequence == before) {
            memcpy(sHeardEmitters, copy, sizeof(copy));
            return;
        }
    }
}

static WolfVoice* AllocateVoice(void) {
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        if (!gWolfVoices[i].isUsed) {
            memset(&gWolfVoices[i], 0, sizeof(gWolfVoices[i]));
            gWolfVoices[i].isUsed = true;
            return &gWolfVoices[i];
        }
    }
    return NULL;
}

// Z2SoundInfo::getSeInfo: the table's random bits raise the pitch and lower the volume a little at each start.
static void DrawProperty(WolfVoice* voice, const WolfSound* sound) {
    voice->propertyVolume = sound->volume;
    voice->propertyPitch = sound->pitch;
    u32 pitchBits = (sound->randomBits & 0xF0) >> 4;
    if (pitchBits > 8) {
        f32 semitones = 16.0f + (pitchBits - 8.0f) * ((24.0f - 16.0f) / (15.0f - 8.0f));
        voice->propertyPitch += semitones / 48.0f * WolfAudio_RandomUnit();
    } else {
        voice->propertyPitch += (pitchBits / 48.0f) * WolfAudio_RandomUnit();
    }
    u32 volumeBits = sound->randomBits >> 28;
    if (volumeBits != 0) {
        voice->propertyVolume -= CLAMP((volumeBits / 15.0f) * WolfAudio_RandomUnit(), 0.0f, 1.0f);
    }
}

// JAISoundParams::mixOutAll with no fader or category scaling.
static void MixOutVoice(WolfVoice* voice) {
    voice->mixParams.volume = voice->auxVolume * voice->propertyVolume;
    voice->mixParams.pitch = voice->auxPitch * voice->propertyPitch;
    voice->mixParams.fxmix = 0.0f;
    voice->mixParams.pan = 0.5f;
    voice->mixParams.dolby = 0.0f;
}

static void EndLevel(const WolfVoice* voice) {
    if (voice->levelSlot >= 0) {
        sLevelEndedGeneration[voice->levelSlot] = voice->levelGeneration;
    }
}

static void StartCommandVoice(const Command* command) {
    WolfVoice* voice = WolfOot_AreNewNotesBlocked() ? NULL : AllocateVoice();
    if (voice == NULL) {
        if (command->levelSlot >= 0) {
            sLevelEndedGeneration[command->levelSlot] = command->generation;
        }
        return;
    }
    const WolfSound* sound = &gSounds[command->sound];
    voice->sound = command->sound;
    voice->levelSlot = command->levelSlot;
    voice->levelGeneration = command->generation;
    voice->emitter = command->emitter;
    voice->auxPitch = command->pitch;
    voice->auxVolume = command->volume;
    voice->auxPitchTarget = command->pitch;
    voice->auxVolumeTarget = command->volume;
    DrawProperty(voice, sound);
    MixOutVoice(voice);
    voice->track = WolfTrack_StartSequence(voice, sound->sequenceStart);
    voice->isTrackDone = voice->track == NULL;
}

static WolfVoice* FindLevelVoice(const Command* command) {
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        WolfVoice* voice = &gWolfVoices[i];
        if (voice->isUsed && voice->levelSlot == command->levelSlot && voice->levelGeneration == command->generation) {
            return voice;
        }
    }
    return NULL;
}

// JAISe::stopTrack_: the sequence stops and its notes release along their envelopes.
static void ApplyLevelCommand(const Command* command) {
    WolfVoice* voice = FindLevelVoice(command);
    if (voice == NULL) {
        return;
    }
    if (command->kind == COMMAND_STOP) {
        voice->isStopping = true;
        if (voice->track != NULL) {
            WolfTrack_RequestStop(voice->track);
        }
        return;
    }
    voice->auxPitchTarget = command->pitch;
    voice->auxVolumeTarget = command->volume;
    voice->auxPitchStep = fabsf(command->pitch - voice->auxPitch) / AUX_GLIDE_SUBFRAMES;
    voice->auxVolumeStep = fabsf(command->volume - voice->auxVolume) / AUX_GLIDE_SUBFRAMES;
}

static void ReadCommands(void) {
    while (sCommandTail != sCommandHead) {
        const Command* command = &sCommands[sCommandTail % COMMAND_QUEUE_SIZE];
        if (command->kind == COMMAND_START) {
            StartCommandVoice(command);
        } else {
            ApplyLevelCommand(command);
        }
        sCommandTail++;
    }
}

static f32 GlideAux(f32 value, f32 target, f32 step) {
    if (fabsf(target - value) <= step) {
        return target;
    }
    return value < target ? value + step : value - step;
}

static void UpdateVoiceAux(WolfVoice* voice) {
    if (voice->auxPitch == voice->auxPitchTarget && voice->auxVolume == voice->auxVolumeTarget) {
        return;
    }
    voice->auxPitch = GlideAux(voice->auxPitch, voice->auxPitchTarget, voice->auxPitchStep);
    voice->auxVolume = GlideAux(voice->auxVolume, voice->auxVolumeTarget, voice->auxVolumeStep);
    MixOutVoice(voice);
    if (voice->track != NULL) {
        WolfTrack_ForceParamUpdate(voice->track);
    }
}

static void RunVoiceSequence(WolfVoice* voice) {
    if (voice->isTrackDone || voice->track == NULL) {
        return;
    }
    if (!WolfTrack_RunSubframe(voice->track)) {
        voice->isTrackDone = true;
    }
}

// JAISe::JAISound_tryDie_: a voice ends once its track has closed and its last notes have released.
static void RetireVoice(WolfVoice* voice) {
    if (!voice->isTrackDone || WolfChannel_IsVoiceSounding(voice)) {
        return;
    }
    if (voice->track != NULL) {
        WolfTrack_ReleaseTree(voice->track);
    }
    EndLevel(voice);
    voice->isUsed = false;
}

static void ComputeVoicesForUpdate(u32 subframes) {
    CopyEmitters();
    WolfEmitterPos defaultPos = GetDefaultEmitter();
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        WolfVoice* voice = &gWolfVoices[i];
        if (!voice->isUsed) {
            continue;
        }
        const WolfEmitterPos* pos = voice->emitter >= 0 ? &sHeardEmitters[voice->emitter] : &defaultPos;
        WolfOot_ComputeVoice(voice, pos, gSounds[voice->sound].isVoice);
        voice->ootStepsLeft = subframes;
        if (!voice->hasOotOutput) {
            voice->oot = voice->ootTarget;
            voice->hasOotOutput = true;
        }
    }
}

static void RenderSubframe(void) {
    static f32 sWetLeft[WOLF_AUDIO_SUBFRAME];
    static f32 sWetRight[WOLF_AUDIO_SUBFRAME];
    memset(sPendingLeft, 0, sizeof(sPendingLeft));
    memset(sPendingRight, 0, sizeof(sPendingRight));
    memset(sWetLeft, 0, sizeof(sWetLeft));
    memset(sWetRight, 0, sizeof(sWetRight));
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        if (gWolfVoices[i].isUsed) {
            UpdateVoiceAux(&gWolfVoices[i]);
            memset(gWolfVoices[i].dry, 0, sizeof(gWolfVoices[i].dry));
            memset(gWolfVoices[i].send, 0, sizeof(gWolfVoices[i].send));
        }
    }
    WolfChannel_UpdateAll();
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        if (gWolfVoices[i].isUsed) {
            RunVoiceSequence(&gWolfVoices[i]);
        }
    }
    WolfChannel_RenderAll();
    for (s32 i = 0; i < WOLF_VOICES; i++) {
        if (gWolfVoices[i].isUsed) {
            WolfOot_MixVoice(&gWolfVoices[i], sPendingLeft, sPendingRight, sWetLeft, sWetRight);
            RetireVoice(&gWolfVoices[i]);
        }
    }
    WolfOot_ProcessReverb(sWetLeft, sWetRight, sPendingLeft, sPendingRight);
    sPendingRead = 0;
}

static s16 MixSample(s16 mixed, f32 addition) {
    return (s16)CLAMP(mixed + addition * 32767.0f, -32768.0f, 32767.0f);
}

// The host calls this on its audio thread right after OoT's synthesis: interleaved stereo at 32 kHz. TP's sequencer
// and DSP run per 80-sample subframe, so a subframe rendered past the end of one call finishes the next.
void MixWolfVoice(int16_t* samples, uint32_t frameCount) {
    if (gSounds == NULL) {
        return;
    }
    WolfOot_ReadLiveState();
    ReadCommands();
    u32 pending = WOLF_AUDIO_SUBFRAME - sPendingRead;
    u32 subframes = frameCount > pending ? (frameCount - pending + WOLF_AUDIO_SUBFRAME - 1) / WOLF_AUDIO_SUBFRAME : 1;
    ComputeVoicesForUpdate(subframes);
    for (u32 frame = 0; frame < frameCount; frame++) {
        if (sPendingRead >= WOLF_AUDIO_SUBFRAME) {
            RenderSubframe();
        }
        samples[frame * 2] = MixSample(samples[frame * 2], sPendingLeft[sPendingRead]);
        samples[frame * 2 + 1] = MixSample(samples[frame * 2 + 1], sPendingRight[sPendingRead]);
        sPendingRead++;
    }
}
