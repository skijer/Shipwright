#include "wolf_audio.h"

#include <math.h>
#include <string.h>

#define FIRST_COMMAND 0xA0
#define EXTENDED_COMMAND 0xB0
#define COMMAND_COUNT 96
#define MAX_PARAMETERS 8
// No sound effect needs more; a sequence that never waits must not hang the audio thread.
#define PARSE_BUDGET 4096
#define REG_CONDITION 3
#define REG_PRODUCT 0x21
#define PORT_REGISTER_FIRST 0x40
#define PORT_REGISTER_LAST 0x4F
#define PARAM_RANGE 32767.0f
#define DEFAULT_TEMPO 120
#define DEFAULT_TIMEBASE 0x30
#define DEFAULT_LATEST_KEY 60
#define DEFAULT_PROGRAM 0xF0
#define DEFAULT_BEND_SENSE 12
#define DEFAULT_NOTE_ON_PRIORITY 0x40
#define DEFAULT_GATE_RATE 100
#define ENVELOPE_COPY_POINTS 16
#define LAST_ENVELOPE_MODE 10
#define GATE_SWEEP 1
#define GATE_TIE 2
#define GATE_UNTIMED 4
#define INTERRUPT_PORT0 2
#define INTERRUPT_PORT1 3
#define INTERRUPT_TIMER 5
#define INTERRUPT_TICK 6

typedef s32 (*CommandHandler)(WolfTrack* track, const u32* args);

typedef struct {
    CommandHandler handler;
    u8 parameterCount;
    u16 parameterTypes;
} CommandInfo;

static WolfTrack sTracks[WOLF_TRACK_POOL];
static WolfEnvPoint sEnvelopeCopies[WOLF_TRACK_POOL][WOLF_OSCILLATORS][ENVELOPE_COPY_POINTS];
static s32 sParseBudget;

// JASTrack::sAdsTable, sEnvOsc and sPitchEnvOsc.
static const WolfEnvPoint kAdsTable[4] = { { 0, 0, 0x7FFF }, { 0, 0, 0x7FFF }, { 0, 0, 0 }, { 0xE, 0, 0 } };
static const WolfOscData kEnvOsc = { WOLF_OSC_TARGET_VOLUME, 1.0f, NULL, NULL, 1.0f, 0.0f };
static const WolfOscData kPitchEnvOsc = { WOLF_OSC_TARGET_PITCH, 1.0f, NULL, NULL, 1.0f, 0.0f };

static void CloseTrack(WolfTrack* track);
static void UpdateSeq(WolfTrack* track, bool isForced, f32 panScale);

static u8 GetSeqByte(u32 offset) {
    return offset < gWolfAudio.sequenceSize ? gWolfAudio.sequences[offset] : 0;
}

static u32 GetSeqBigEndian(u32 offset, u32 length) {
    u32 value = 0;
    for (u32 i = 0; i < length; i++) {
        value = (value << 8) | GetSeqByte(offset + i);
    }
    return value;
}

static u8 ReadByte(WolfTrack* track) {
    u8 value = GetSeqByte(track->cursor);
    track->cursor++;
    return value;
}

static u32 ReadBigEndian(WolfTrack* track, u32 length) {
    u32 value = GetSeqBigEndian(track->cursor, length);
    track->cursor += length;
    return value;
}

// JASSeqReader::readMidiValue: up to four bytes of seven bits; a longer value reads as 0.
static s32 ReadMidiValue(WolfTrack* track) {
    s32 value = ReadByte(track);
    if ((value & 0x80) == 0) {
        return value;
    }
    value &= 0x7F;
    for (s32 i = 0; i < 3; i++) {
        u8 next = ReadByte(track);
        value = (value << 7) | (next & 0x7F);
        if ((next & 0x80) == 0) {
            return value;
        }
    }
    return 0;
}

static bool CallAddress(WolfTrack* track, u32 target) {
    if (track->stackDepth >= WOLF_TRACK_STACK) {
        return false;
    }
    track->returnStack[track->stackDepth] = track->cursor;
    track->stackDepth++;
    track->cursor = target;
    return true;
}

static bool ReturnFromCall(WolfTrack* track) {
    if (track->stackDepth == 0) {
        return false;
    }
    track->stackDepth--;
    track->cursor = track->returnStack[track->stackDepth];
    return true;
}

static s32 GetTransposeTotal(const WolfTrack* track) {
    return track->parent != NULL ? track->transpose + GetTransposeTotal(track->parent) : track->transpose;
}

static WolfTrack* GetRootTrack(WolfTrack* track) {
    while (track->parent != NULL) {
        track = track->parent;
    }
    return track;
}

static void UpdateTempo(WolfTrack* track) {
    if (track->parent == NULL) {
        track->ticksPerSubframe = track->tempoRate * (track->timebase * track->tempo * (4.0f / 3.0f) / WOLF_AUDIO_RATE);
        return;
    }
    track->tempo = track->parent->tempo;
    track->timebase = track->parent->timebase;
    track->ticksPerSubframe = track->parent->ticksPerSubframe;
}

static void InitTimedParams(WolfTrack* track) {
    for (s32 i = 0; i < WOLF_PARAM_COUNT; i++) {
        track->params[i].value = 0.0f;
    }
    track->params[WOLF_PARAM_VOLUME].value = 1.0f;
    track->params[WOLF_PARAM_PAN].value = 0.5f;
    for (s32 i = 0; i < WOLF_PARAM_COUNT; i++) {
        track->params[i].target = track->params[i].value;
        track->params[i].count = 0;
    }
}

static void InitChannelParams(WolfChannelParams* params) {
    params->volume = 1.0f;
    params->pitch = 1.0f;
    params->bend = 0.0f;
    params->pan = 0.5f;
    params->fxmix = 0.0f;
    params->dolby = 0.0f;
}

// JASTrack::init.
static void InitTrack(WolfTrack* track, WolfVoice* voice) {
    memset(track, 0, sizeof(*track));
    track->isUsed = true;
    track->voice = voice;
    InitTimedParams(track);
    track->oscParams[0] = kEnvOsc;
    track->oscParams[1] = kPitchEnvOsc;
    memcpy(track->oscPoints, kAdsTable, sizeof(kAdsTable));
    InitChannelParams(&track->channelParams);
    track->tickCounter = 1.0f;
    track->ticksPerSubframe = 1.0f;
    track->vibratoPitch = 1.0f;
    track->tremoloPitch = 1.0f;
    track->panPower = 1.0f;
    track->tempoRate = 1.0f;
    track->tempo = DEFAULT_TEMPO;
    track->timebase = DEFAULT_TIMEBASE;
    UpdateTempo(track);
    track->latestKey = DEFAULT_LATEST_KEY;
    track->program = DEFAULT_PROGRAM;
    track->bendSense = DEFAULT_BEND_SENSE;
    track->noteOnPriority = DEFAULT_NOTE_ON_PRIORITY;
    track->gateRate = DEFAULT_GATE_RATE;
    track->usesTempo = true;
    track->hasParamChange = true;
}

static WolfTrack* AllocateTrack(WolfVoice* voice) {
    for (s32 i = 0; i < WOLF_TRACK_POOL; i++) {
        if (!sTracks[i].isUsed) {
            InitTrack(&sTracks[i], voice);
            return &sTracks[i];
        }
    }
    return NULL;
}

static void FreeTrack(WolfTrack* track) {
    track->isUsed = false;
}

static WolfEnvPoint* GetEnvelopeCopy(const WolfTrack* track, u32 oscillator) {
    return sEnvelopeCopies[track - sTracks][oscillator];
}

static void ReleaseNote(WolfTrack* track, u32 note, u16 release) {
    WolfChannel* channel = track->channels[note];
    if (channel == NULL) {
        return;
    }
    WolfChannel_Release(channel, release);
    WolfChannel_Free(channel);
    track->channels[note] = NULL;
}

static void ReleaseAllNotes(WolfTrack* track) {
    for (u32 note = 0; note < WOLF_TRACK_NOTES; note++) {
        ReleaseNote(track, note, 0);
    }
}

static void CloseChildAt(WolfTrack* track, u32 index) {
    WolfTrack* child = track->children[index];
    if (child == NULL) {
        return;
    }
    CloseTrack(child);
    FreeTrack(child);
    track->children[index] = NULL;
}

// JASTrack::close: every child closes and, being auto-deleted, goes back to the pool.
static void CloseTrack(WolfTrack* track) {
    for (u32 i = 0; i < WOLF_TRACK_CHILDREN; i++) {
        CloseChildAt(track, i);
    }
    ReleaseAllNotes(track);
    track->parent = NULL;
    track->status = WOLF_TRACK_STOPPED;
}

static void InheritTrack(WolfTrack* child, const WolfTrack* parent) {
    child->usesTempo = parent->usesTempo;
    child->bank = parent->bank;
    child->program = parent->program;
    child->noteOnPriority = parent->noteOnPriority;
    child->releasePriority = parent->releasePriority;
    child->skipSamples = parent->skipSamples;
}

// JASTrack::openChild: a running child is closed and reset in place.
static WolfTrack* OpenChild(WolfTrack* track, u32 index) {
    WolfTrack* child = track->children[index];
    if (child != NULL) {
        if (child->status == WOLF_TRACK_RUN) {
            UpdateSeq(GetRootTrack(track), false, 1.0f);
            CloseTrack(child);
        }
        InitTrack(child, track->voice);
    } else {
        child = AllocateTrack(track->voice);
        if (child == NULL) {
            return NULL;
        }
    }
    child->parent = track;
    track->children[index] = child;
    InheritTrack(child, track);
    return child;
}

static void UpdateTimedParams(WolfTrack* track) {
    for (s32 i = 0; i < WOLF_PARAM_COUNT; i++) {
        WolfMoveParam* param = &track->params[i];
        if (param->count != 0) {
            param->value += (param->target - param->value) / param->count;
            param->count--;
        }
    }
}

static void SetParam(WolfTrack* track, u32 target, f32 value, u32 count) {
    if (target >= WOLF_PARAM_COUNT) {
        return;
    }
    WolfMoveParam* param = &track->params[target];
    param->target = value;
    if (count == 0) {
        param->value = value;
    }
    param->count = count;
}

// JASTrack::updateTrack: a track's channel parameters are its parent's, times its own.
static void UpdateTrack(WolfTrack* track, f32 panScale) {
    UpdateTempo(track);
    f32 volume = track->params[WOLF_PARAM_VOLUME].value * track->params[WOLF_PARAM_VOLUME].value;
    f32 pitch = 1.0f;
    f32 bend = track->params[WOLF_PARAM_PITCH].value * track->bendSense * (1.0f / 3.0f);
    f32 pan = (track->params[WOLF_PARAM_PAN].value - 0.5f) * track->panPower;
    f32 fxmix = track->params[WOLF_PARAM_FXMIX].value;
    f32 dolby = track->params[WOLF_PARAM_DOLBY].value;
    if (track->soundParams != NULL) {
        volume *= track->soundParams->volume;
        pitch *= track->soundParams->pitch;
        pan += track->soundParams->pan - 0.5f;
        fxmix += track->soundParams->fxmix;
        dolby += track->soundParams->dolby;
    }
    pan *= panScale;
    WolfChannelParams* out = &track->channelParams;
    if (track->parent == NULL) {
        WolfChannelParams own = { volume, pitch, bend, pan, fxmix, dolby };
        *out = own;
    } else {
        const WolfChannelParams* parent = &track->parent->channelParams;
        WolfChannelParams chained = { parent->volume * volume,    parent->pitch * pitch, parent->bend + bend,
                                      (parent->pan - 0.5f) + pan, parent->fxmix + fxmix, parent->dolby + dolby };
        *out = chained;
    }
    out->pan += 0.5f;
}

static void UpdateSeq(WolfTrack* track, bool isForced, f32 panScale) {
    isForced = isForced || track->hasParamChange;
    track->hasParamChange = false;
    if (isForced) {
        UpdateTrack(track, panScale);
    }
    f32 childPanScale = panScale * track->panPower;
    for (u32 i = 0; i < WOLF_TRACK_CHILDREN; i++) {
        WolfTrack* child = track->children[i];
        if (child != NULL && child->status == WOLF_TRACK_RUN) {
            UpdateSeq(child, isForced, childPanScale);
        }
    }
}

static u32 SeqTimeToDspTime(const WolfTrack* track, f32 seqTime) {
    if (track->usesTempo) {
        return (u32)(seqTime / track->ticksPerSubframe);
    }
    return (u32)(seqTime * (120.0f / track->timebase) * (7.0f / 10.0f));
}

static void OverwriteOscillators(WolfTrack* track, WolfChannel* channel) {
    for (u32 i = 0; i < WOLF_OSCILLATORS; i++) {
        if (track->oscParams[i].attack != NULL) {
            WolfChannel_SetOscillator(channel, i, &track->oscParams[i]);
        }
    }
}

// JASTrack::channelStart.
static WolfChannel* StartChannel(WolfTrack* track, u32 key, u32 velocity, u32 updateTimer) {
    WolfChannel* channel = WolfChannel_NoteOn(track->voice, track->bank, track->program, key & 0xFF, velocity);
    if (channel == NULL) {
        return NULL;
    }
    channel->track = track;
    channel->updateTimer = updateTimer;
    channel->position = track->skipSamples;
    channel->vibrato.delay = track->vibratoDelay;
    channel->tremolo.delay = track->tremoloDelay;
    channel->params = track->channelParams;
    OverwriteOscillators(track, channel);
    if (track->directRelease != 0) {
        WolfChannel_SetDirectRelease(channel, track->directRelease);
    }
    return channel;
}

static void NoteOn(WolfTrack* track, u32 note, u32 key, u32 velocity) {
    if (note >= WOLF_TRACK_NOTES) {
        return;
    }
    key += (u32)GetTransposeTotal(track);
    ReleaseNote(track, note, 0);
    track->channels[note] = StartChannel(track, key, velocity, 0);
}

static void RetuneTiedChannel(WolfChannel* channel, u32 key, u32 velocity, u32 updateTimer) {
    if (channel == NULL) {
        return;
    }
    channel->key = (s32)key - channel->wave->baseKey;
    channel->velocity = velocity;
    channel->updateTimer = updateTimer;
}

// JASTrack::gateOn: a tied gate retunes the playing note, a sweep glides to the key from the latest one.
static void GateOn(WolfTrack* track, u32 key, u32 velocity, f32 time, u32 flags) {
    key += (u32)GetTransposeTotal(track);
    if (track->gateRate != DEFAULT_GATE_RATE) {
        time *= track->gateRate / 100.0f;
    }
    u32 dspTime = SeqTimeToDspTime(track, time);
    u32 updateTimer = (flags & (GATE_TIE | GATE_UNTIMED)) != 0 ? 0 : dspTime;
    u32 playKey = (flags & GATE_SWEEP) != 0 ? track->latestKey : key;
    if (!track->isTied) {
        ReleaseNote(track, 0, 0);
        track->channels[0] = StartChannel(track, playKey, velocity, updateTimer);
    } else {
        RetuneTiedChannel(track->channels[0], playKey, velocity, updateTimer);
    }
    if ((flags & GATE_SWEEP) != 0 && track->channels[0] != NULL) {
        WolfChannel_SetKeySweepTarget(track->channels[0], (s32)key - (s32)playKey, dspTime);
    }
    track->isTied = (flags & GATE_TIE) != 0;
    track->latestKey = (u8)key;
}

// JASSeqParser::execNoteOnGate: of the flag byte, bit 7 sweeps and bit 6 ties.
static void ExecuteGate(WolfTrack* track, u32 key, u32 velocity, u32 time, u32 flagByte) {
    u32 flags = 0;
    if ((flagByte & 0x40) != 0) {
        flags |= GATE_TIE;
    }
    if ((flagByte & 0x80) != 0) {
        flags |= GATE_SWEEP;
    }
    if (time == 0) {
        flags |= GATE_UNTIMED;
    }
    GateOn(track, key, velocity, (f32)time, flags);
    if (time != 0) {
        track->waitTicks = (s32)time;
    } else {
        track->waitsNoteFinish = true;
    }
}

static void WritePort(WolfTrack* track, u32 port, u16 value) {
    port &= WOLF_TRACK_PORTS - 1;
    track->ports[port] = value;
    track->portsImported |= 1 << port;
    if (port == 0 || port == 1) {
        u32 interrupt = port == 0 ? INTERRUPT_PORT0 : INTERRUPT_PORT1;
        if ((track->interruptMask & (1 << interrupt)) != 0) {
            track->interruptsPending |= 1 << interrupt;
        }
    }
}

static u16 ReadExportedPort(WolfTrack* track, u32 port) {
    port &= WOLF_TRACK_PORTS - 1;
    track->portsExported &= ~(1 << port);
    return track->ports[port];
}

static void RaiseInterrupt(WolfTrack* track, u32 interrupt) {
    if ((track->interruptMask & (1 << interrupt)) != 0) {
        track->interruptsPending |= 1 << interrupt;
    }
}

static s32 FindInterrupt(WolfTrack* track) {
    u32 ready = track->interruptMask & track->interruptsPending;
    for (s32 i = 0; ready != 0; i++, ready >>= 1) {
        if ((ready & 1) != 0) {
            track->interruptsPending &= ~(1 << i);
            return i;
        }
    }
    return -1;
}

static void CheckInterrupt(WolfTrack* track) {
    if (track->isInInterrupt) {
        return;
    }
    s32 interrupt = FindInterrupt(track);
    if (interrupt < 0 || track->interruptTable == 0) {
        return;
    }
    track->interruptReturn = track->cursor;
    track->isInInterrupt = true;
    track->cursor = GetSeqBigEndian(track->interruptTable + (u32)interrupt * 3, 3);
}

static void ReturnFromInterrupt(WolfTrack* track) {
    if (!track->isInInterrupt) {
        return;
    }
    track->cursor = track->interruptReturn;
    track->isInInterrupt = false;
}

static void ProcessTimer(WolfTrack* track) {
    if (track->timer == 0) {
        return;
    }
    track->timer--;
    if (track->timer != 0) {
        return;
    }
    RaiseInterrupt(track, INTERRUPT_TIMER);
    if (track->timerRepeats == 0) {
        track->timer = track->timerReload;
        return;
    }
    track->timerRepeats--;
    if (track->timerRepeats != 0) {
        track->timer = track->timerReload;
    }
}

static u32 ReadCombinedRegister(const WolfTrack* track, u32 id) {
    const u16* regs = track->registers;
    switch (id) {
        case 32:
            return ((regs[0] & 0xFF) << 8) | (regs[1] & 0xFF);
        case 33:
            return ((u32)regs[4] << 16) | regs[5];
        case 34:
            return regs[4] >> 8;
        case 35:
            return regs[4] & 0xFF;
        case 36:
            return regs[5] >> 8;
        case 37:
            return regs[5] & 0xFF;
        case 38:
            return ((u32)regs[6] << 16) | regs[7];
        case 39:
            return ((u32)regs[8] << 16) | regs[9];
        case 40:
        case 41:
            return ((u32)regs[10] << 16) | regs[11];
        default:
            return 0;
    }
}

// JASRegisterParam::write: registers 0-2 hold bytes, 32-41 address pairs and halves of them.
static void WriteRawRegister(WolfTrack* track, u32 id, u32 value) {
    u16* regs = track->registers;
    if (id < WOLF_TRACK_REGISTERS) {
        regs[id] = id <= 2 ? (u8)value : (u16)value;
        return;
    }
    switch (id) {
        case 32:
            regs[0] = (u8)(value >> 8);
            regs[1] = (u8)value;
            break;
        case 33:
        case 38:
        case 39:
        case 40:
        case 41: {
            u32 pair = id == 33 ? 4 : 6 + (id - 38) * 2;
            regs[pair] = (u16)(value >> 16);
            regs[pair + 1] = (u16)value;
            break;
        }
        case 34:
            regs[4] = (u16)((regs[4] & 0xFF) | ((value & 0xFF) << 8));
            break;
        case 35:
            regs[4] = (u16)((regs[4] & 0xFF00) | (value & 0xFF));
            break;
        case 36:
            regs[5] = (u16)((regs[5] & 0xFF) | ((value & 0xFF) << 8));
            break;
        case 37:
            regs[5] = (u16)((regs[5] & 0xFF00) | (value & 0xFF));
            break;
        default:
            break;
    }
}

static u32 ReadChildrenRunning(const WolfTrack* track) {
    u32 running = 0;
    for (u32 i = 0; i < WOLF_TRACK_CHILDREN; i++) {
        if (track->children[i] != NULL && track->children[i]->status == WOLF_TRACK_RUN) {
            running |= 1 << i;
        }
    }
    return running;
}

static u32 ReadTrackRegister(const WolfTrack* track, u32 id) {
    switch (id) {
        case 0x60:
            return ReadChildrenRunning(track);
        case 0x61:
            return track->stackDepth == 0 ? 0 : track->loopCounts[track->stackDepth - 1];
        case 0x62:
            return track->timebase;
        case 0x63:
            return (u32)(s32)track->transpose;
        case 0x64:
            return track->bendSense;
        case 0x65:
            return track->gateRate;
        case 0x66:
            return track->skipSamples;
        case 0x67:
            return track->bank;
        case 0x68:
            return track->program;
        case 0x69:
            return (u32)(track->panPower * PARAM_RANGE);
        case 0x6A:
        case 0x6B:
            return track->noteOnPriority;
        case 0x6C:
            return track->releasePriority;
        case 0x6D:
            return track->directRelease;
        default:
            break;
    }
    switch (id) {
        case 0x6E:
            return (u32)(track->vibratoDepth * 1524.0f);
        case 0x6F:
            return (u32)(track->vibratoDepth * 12192.0f);
        case 0x70:
            return (u32)(track->tremoloDepth * 256.0f);
        case 0x71:
            return (u32)(track->vibratoPitch * 64.0f);
        case 0x72:
            return (u32)(track->tremoloPitch * 64.0f);
        case 0x73:
            return track->vibratoDelay;
        case 0x74:
            return track->tremoloDelay;
        default:
            return 0;
    }
}

static u32 ReadRegister(const WolfTrack* track, u32 id) {
    if (id < PORT_REGISTER_FIRST) {
        return id < WOLF_TRACK_REGISTERS ? track->registers[id] : ReadCombinedRegister(track, id);
    }
    if (id <= PORT_REGISTER_LAST) {
        return track->ports[id - PORT_REGISTER_FIRST];
    }
    return ReadTrackRegister(track, id);
}

static void SetTimebase(WolfTrack* track, u32 value) {
    track->timebase = (u16)value;
    track->hasParamChange = true;
    UpdateTempo(track);
}

static void WriteTrackRegister(WolfTrack* track, u32 id, u32 value) {
    switch (id) {
        case 0x62:
            SetTimebase(track, value);
            return;
        case 0x63:
            track->transpose = (s8)value;
            return;
        case 0x64:
            track->bendSense = (u8)value;
            return;
        case 0x65:
            track->gateRate = (u8)value;
            return;
        case 0x66:
            track->skipSamples = value;
            return;
        case 0x67:
            track->bank = (u8)value;
            return;
        case 0x68:
            track->program = (u8)value;
            return;
        case 0x69:
            track->panPower = value / PARAM_RANGE;
            return;
        case 0x6A:
            track->releasePriority = (u8)(value >> 8);
            track->noteOnPriority = (u8)value;
            return;
        default:
            break;
    }
    switch (id) {
        case 0x6B:
            track->noteOnPriority = (u8)value;
            break;
        case 0x6C:
            track->releasePriority = (u8)value;
            break;
        case 0x6D:
            track->directRelease = (u16)value;
            break;
        case 0x6E:
            track->vibratoDepth = value / 1524.0f;
            break;
        case 0x6F:
            track->vibratoDepth = value / 12192.0f;
            break;
        case 0x70:
            track->tremoloDepth = value / 256.0f;
            break;
        case 0x71:
            track->vibratoPitch = value / 64.0f;
            break;
        case 0x72:
            track->tremoloPitch = value / 64.0f;
            break;
        case 0x73:
            track->vibratoDelay = (u16)value;
            break;
        case 0x74:
            track->tremoloDelay = (u16)value;
            break;
        default:
            break;
    }
}

// JASSeqParser::writeReg: every write also lands in the condition register.
static void WriteRegister(WolfTrack* track, u32 id, u32 value) {
    WriteRawRegister(track, REG_CONDITION, value);
    if (id < PORT_REGISTER_FIRST) {
        WriteRawRegister(track, id, value);
        return;
    }
    if (id <= PORT_REGISTER_LAST) {
        track->ports[id - PORT_REGISTER_FIRST] = (u16)value;
        return;
    }
    WriteTrackRegister(track, id, value);
}

static bool IsConditionMet(const WolfTrack* track, u32 condition) {
    u16 value = (u16)ReadRegister(track, REG_CONDITION);
    switch (condition) {
        case 0:
            return true;
        case 1:
            return value == 0;
        case 2:
            return value != 0;
        case 3:
            return value == 1;
        case 4:
            return value >= 0x8000;
        case 5:
            return value < 0x8000;
        default:
            return false;
    }
}

// JASSeqParser::cmdParamE: a byte widens to the full range, its low bits echoing the high ones when positive.
static f32 ExpandByteParam(u32 byte) {
    s16 value = (s16)(byte << 8);
    if ((byte & 0x80) == 0) {
        value |= (s16)(byte << 1);
    }
    return value / PARAM_RANGE;
}

static s32 CmdNoteOn(WolfTrack* track, const u32* args) {
    NoteOn(track, args[1], args[0], args[2]);
    return 0;
}

static s32 CmdNoteOff(WolfTrack* track, const u32* args) {
    if (args[0] < WOLF_TRACK_NOTES) {
        ReleaseNote(track, args[0], 0);
    }
    return 0;
}

static s32 CmdNote(WolfTrack* track, const u32* args) {
    ExecuteGate(track, args[1], args[2], args[3], args[0]);
    return 0;
}

static s32 CmdSetLastNote(WolfTrack* track, const u32* args) {
    if (args[0] < 256) {
        track->latestKey = (u8)(args[0] + (u32)GetTransposeTotal(track));
    }
    return 0;
}

static s32 CmdParamE(WolfTrack* track, const u32* args) {
    SetParam(track, args[0], ExpandByteParam(args[1] & 0xFF), 0);
    return 0;
}

static s32 CmdParamI(WolfTrack* track, const u32* args) {
    SetParam(track, args[0], (s16)args[1] / PARAM_RANGE, 0);
    return 0;
}

static s32 CmdParamEI(WolfTrack* track, const u32* args) {
    SetParam(track, args[0], ExpandByteParam(args[1] & 0xFF), args[2]);
    return 0;
}

static s32 CmdParamII(WolfTrack* track, const u32* args) {
    SetParam(track, args[0], (s16)args[1] / PARAM_RANGE, args[2]);
    return 0;
}

static s32 CmdOpenTrack(WolfTrack* track, const u32* args) {
    WolfTrack* child = OpenChild(track, args[0] & (WOLF_TRACK_CHILDREN - 1));
    if (child != NULL) {
        child->cursor = args[1];
        child->status = WOLF_TRACK_RUN;
    }
    return 0;
}

static s32 CmdCloseTrack(WolfTrack* track, const u32* args) {
    u32 index = args[0] & (WOLF_TRACK_CHILDREN - 1);
    if (track->children[index] != NULL) {
        UpdateSeq(GetRootTrack(track), false, 1.0f);
        CloseChildAt(track, index);
    }
    return 0;
}

static s32 CmdCall(WolfTrack* track, const u32* args) {
    CallAddress(track, args[0]);
    return 0;
}

static s32 CmdCallF(WolfTrack* track, const u32* args) {
    if (IsConditionMet(track, args[0])) {
        CallAddress(track, args[1]);
    }
    return 0;
}

static s32 CmdRet(WolfTrack* track, const u32* args) {
    ReturnFromCall(track);
    return 0;
}

static s32 CmdRetF(WolfTrack* track, const u32* args) {
    if (IsConditionMet(track, args[0])) {
        ReturnFromCall(track);
    }
    return 0;
}

static s32 CmdJmp(WolfTrack* track, const u32* args) {
    track->cursor = args[0];
    return 0;
}

static s32 CmdJmpF(WolfTrack* track, const u32* args) {
    if (IsConditionMet(track, args[0])) {
        track->cursor = args[1];
    }
    return 0;
}

static s32 CmdJmpTable(WolfTrack* track, const u32* args) {
    track->cursor = GetSeqBigEndian(args[1] + args[0] * 3, 3);
    return 0;
}

static s32 CmdCallTable(WolfTrack* track, const u32* args) {
    CallAddress(track, GetSeqBigEndian(args[1] + args[0] * 3, 3));
    return 0;
}

static s32 CmdLoopStart(WolfTrack* track, const u32* args) {
    if (track->stackDepth < WOLF_TRACK_STACK) {
        track->returnStack[track->stackDepth] = track->cursor;
        track->loopCounts[track->stackDepth] = (u16)args[0];
        track->stackDepth++;
    }
    return 0;
}

// JASSeqReader::loopEnd: a count of 0 or 1 falls through, a larger one repeats.
static s32 CmdLoopEnd(WolfTrack* track, const u32* args) {
    if (track->stackDepth == 0) {
        return 0;
    }
    u16 count = track->loopCounts[track->stackDepth - 1];
    if (count != 0) {
        count--;
    }
    if (count == 0) {
        track->stackDepth--;
        return 0;
    }
    track->loopCounts[track->stackDepth - 1] = count;
    track->cursor = track->returnStack[track->stackDepth - 1];
    return 0;
}

static s32 CmdReadPort(WolfTrack* track, const u32* args) {
    u32 port = args[0] & (WOLF_TRACK_PORTS - 1);
    track->portsImported &= ~(1 << port);
    WriteRegister(track, args[1], track->ports[port]);
    return 0;
}

static s32 CmdWritePort(WolfTrack* track, const u32* args) {
    u32 port = args[0] & (WOLF_TRACK_PORTS - 1);
    track->portsExported |= 1 << port;
    track->ports[port] = (u16)args[1];
    return 0;
}

static s32 CmdCheckPortImport(WolfTrack* track, const u32* args) {
    WriteRawRegister(track, REG_CONDITION, (track->portsImported >> (args[0] & 0xF)) & 1);
    return 0;
}

static s32 CmdCheckPortExport(WolfTrack* track, const u32* args) {
    WriteRawRegister(track, REG_CONDITION, (track->portsExported >> (args[0] & 0xF)) & 1);
    return 0;
}

static s32 CmdParentWritePort(WolfTrack* track, const u32* args) {
    if (track->parent != NULL) {
        WritePort(track->parent, args[0], (u16)args[1]);
    }
    return 0;
}

static s32 CmdChildWritePort(WolfTrack* track, const u32* args) {
    WolfTrack* child = track->children[(args[0] >> 4) & 0xF];
    if (child != NULL) {
        WritePort(child, args[0] & 0xF, (u16)args[1]);
    }
    return 0;
}

static s32 CmdParentReadPort(WolfTrack* track, const u32* args) {
    if (track->parent != NULL) {
        WriteRegister(track, args[1], ReadExportedPort(track->parent, args[0]));
    }
    return 0;
}

static s32 CmdChildReadPort(WolfTrack* track, const u32* args) {
    WolfTrack* child = track->children[(args[0] >> 4) & 0xF];
    if (child != NULL) {
        WriteRegister(track, args[1], ReadExportedPort(child, args[0] & 0xF));
    }
    return 0;
}

static s32 CmdRegLoad(WolfTrack* track, const u32* args) {
    WriteRegister(track, args[0], args[1]);
    return 0;
}

static bool ApplyRegisterOperation(WolfTrack* track, u32 operation, u32* id, u32* operand) {
    u32 current = ReadRegister(track, *id);
    switch (operation) {
        case 0:
            return true;
        case 1:
            *operand += current;
            return true;
        case 2:
            *operand = current - *operand;
            return true;
        case 3:
            *operand = current - *operand;
            *id = REG_CONDITION;
            return true;
        case 4:
            *operand *= current;
            *id = REG_PRODUCT;
            return true;
        case 5:
            *operand &= current;
            return true;
        case 6:
            *operand |= current;
            return true;
        case 7:
            *operand ^= current;
            return true;
        default:
            break;
    }
    switch (operation) {
        case 8:
            *operand = *operand == 0 ? 0 : (WolfAudio_NextRandom() >> 9) % *operand;
            return true;
        case 9:
            *operand = *operand < 32 ? current << *operand : 0;
            return true;
        case 10:
            *operand = *operand < 32 ? current >> *operand : 0;
            return true;
        default:
            return false;
    }
}

static s32 CmdReg(WolfTrack* track, const u32* args) {
    u32 id = args[1];
    u32 operand = args[2];
    if (ApplyRegisterOperation(track, args[0], &id, &operand)) {
        WriteRegister(track, id, operand);
    }
    return 0;
}

static s32 CmdRegUni(WolfTrack* track, const u32* args) {
    if (args[0] == 11) {
        WriteRegister(track, args[1], 0u - ReadRegister(track, args[1]));
    }
    return 0;
}

static s32 CmdRegTableLoad(WolfTrack* track, const u32* args) {
    u32 table = args[2];
    u32 index = args[3];
    switch (args[0]) {
        case 12:
            WriteRegister(track, args[1], GetSeqByte(table + index));
            break;
        case 13:
            WriteRegister(track, args[1], GetSeqBigEndian(table + index * 2, 2));
            break;
        case 14:
            WriteRegister(track, args[1], GetSeqBigEndian(table + index * 3, 3));
            break;
        case 15:
            WriteRegister(track, args[1], GetSeqBigEndian(table + index * 4, 4));
            break;
        case 16:
            WriteRegister(track, args[1], GetSeqBigEndian(table + index, 4));
            break;
        default:
            break;
    }
    return 0;
}

static s32 CmdTempo(WolfTrack* track, const u32* args) {
    track->tempo = (u16)args[0];
    track->hasParamChange = true;
    UpdateTempo(track);
    return 0;
}

static s32 CmdBankProgram(WolfTrack* track, const u32* args) {
    track->bank = (u8)(args[0] >> 8);
    track->program = (u8)args[0];
    return 0;
}

static s32 CmdBank(WolfTrack* track, const u32* args) {
    track->bank = (u8)args[0];
    return 0;
}

static s32 CmdProgram(WolfTrack* track, const u32* args) {
    track->program = (u8)args[0];
    return 0;
}

static s32 CmdEnvScaleSet(WolfTrack* track, const u32* args) {
    if (args[0] < WOLF_OSCILLATORS) {
        track->oscParams[args[0]].scale = args[1] / 16383.0f;
    }
    return 0;
}

// JASTrack::setOscTable points at the sequence's own big-endian table, which the port copies.
static s32 CmdEnvSet(WolfTrack* track, const u32* args) {
    if (args[0] >= WOLF_OSCILLATORS) {
        return 0;
    }
    WolfEnvPoint* points = GetEnvelopeCopy(track, args[0]);
    for (u32 i = 0; i < ENVELOPE_COPY_POINTS; i++) {
        u32 at = args[1] + i * 6;
        WolfEnvPoint point = { (s16)GetSeqBigEndian(at, 2), (s16)GetSeqBigEndian(at + 2, 2),
                               (s16)GetSeqBigEndian(at + 4, 2) };
        points[i] = point;
        if (point.mode > LAST_ENVELOPE_MODE || i == ENVELOPE_COPY_POINTS - 1) {
            points[i].mode = point.mode > LAST_ENVELOPE_MODE ? point.mode : 0xF;
            break;
        }
    }
    track->oscParams[args[0]].attack = points;
    if (args[0] != 0) {
        track->oscParams[args[0]].release = NULL;
    }
    return 0;
}

static s32 CmdSimpleAdsr(WolfTrack* track, const u32* args) {
    track->oscParams[0] = kEnvOsc;
    track->oscParams[0].attack = track->oscPoints;
    track->oscPoints[0].time = (s16)args[0];
    track->oscPoints[1].time = (s16)args[1];
    track->oscPoints[2].time = (s16)args[2];
    track->oscPoints[2].value = (s16)args[3];
    track->directRelease = (u16)args[4];
    return 0;
}

static s32 CmdWait(WolfTrack* track, const u32* args) {
    track->waitTicks = ReadMidiValue(track);
    return 0;
}

static s32 CmdWaitByte(WolfTrack* track, const u32* args) {
    track->waitTicks = (s32)args[0];
    return 0;
}

static s32 CmdSetInterruptTable(WolfTrack* track, const u32* args) {
    track->interruptTable = args[0];
    return 0;
}

static s32 CmdSetInterrupt(WolfTrack* track, const u32* args) {
    track->interruptMask |= (u16)args[0];
    return 0;
}

static s32 CmdDisableInterrupt(WolfTrack* track, const u32* args) {
    track->interruptMask &= (u16)~args[0];
    return 0;
}

static s32 CmdReturnInterrupt(WolfTrack* track, const u32* args) {
    ReturnFromInterrupt(track);
    CheckInterrupt(track);
    return 0;
}

static s32 CmdClearInterrupt(WolfTrack* track, const u32* args) {
    track->isInInterrupt = false;
    CheckInterrupt(track);
    return 0;
}

static s32 CmdInterruptTimer(WolfTrack* track, const u32* args) {
    track->timerRepeats = (u8)args[0];
    track->timer = args[1];
    track->timerReload = args[1];
    return 0;
}

// Z2's seqCallback answers 0 to every command a sound effect sends.
static s32 CmdSyncCpu(WolfTrack* track, const u32* args) {
    WriteRawRegister(track, REG_CONDITION, 0);
    return 0;
}

// JASSeqParser::cmdPrintf: only the bytes it consumes matter here.
static s32 CmdPrintf(WolfTrack* track, const u32* args) {
    u32 argumentCount = 0;
    for (u32 i = 0; i < 128; i++) {
        u8 character = ReadByte(track);
        if (character == 0) {
            break;
        }
        if (character == '\\' && ReadByte(track) == 0) {
            break;
        }
        if (character == '%') {
            if (ReadByte(track) == 0) {
                break;
            }
            argumentCount++;
            i++;
        }
    }
    track->cursor += MIN(argumentCount, 4u);
    return 0;
}

static s32 CmdFinish(WolfTrack* track, const u32* args) {
    return -1;
}

static s32 CmdIgnore(WolfTrack* track, const u32* args) {
    return 0;
}

// JASSeqParser::sCmdInfo from 0xA0: handler, parameter count, two bits of type per parameter (byte, short, address,
// register). The DSP filter and bus commands only steer TP's own mixer, which OoT's sfx channel replaces here.
static const CommandInfo kCommands[COMMAND_COUNT] = {
    [0xB1 - FIRST_COMMAND] = { CmdNoteOn, 3, 0x0000 },
    [0xB2 - FIRST_COMMAND] = { CmdNoteOff, 1, 0x0000 },
    [0xB3 - FIRST_COMMAND] = { CmdNote, 4, 0x0040 },
    [0xB4 - FIRST_COMMAND] = { CmdSetLastNote, 1, 0x0000 },
    [0xB8 - FIRST_COMMAND] = { CmdParamE, 2, 0x0000 },
    [0xB9 - FIRST_COMMAND] = { CmdParamI, 2, 0x0004 },
    [0xBA - FIRST_COMMAND] = { CmdParamEI, 3, 0x0010 },
    [0xBB - FIRST_COMMAND] = { CmdParamII, 3, 0x0014 },
    [0xC1 - FIRST_COMMAND] = { CmdOpenTrack, 2, 0x0008 },
    [0xC2 - FIRST_COMMAND] = { CmdCloseTrack, 1, 0x0000 },
    [0xC3 - FIRST_COMMAND] = { CmdCall, 1, 0x0002 },
    [0xC4 - FIRST_COMMAND] = { CmdCallF, 2, 0x0008 },
    [0xC5 - FIRST_COMMAND] = { CmdRet, 0, 0x0000 },
    [0xC6 - FIRST_COMMAND] = { CmdRetF, 1, 0x0000 },
    [0xC7 - FIRST_COMMAND] = { CmdJmp, 1, 0x0002 },
    [0xC8 - FIRST_COMMAND] = { CmdJmpF, 2, 0x0008 },
    [0xC9 - FIRST_COMMAND] = { CmdJmpTable, 2, 0x000B },
    [0xCA - FIRST_COMMAND] = { CmdCallTable, 2, 0x000B },
    [0xCB - FIRST_COMMAND] = { CmdLoopStart, 1, 0x0001 },
    [0xCC - FIRST_COMMAND] = { CmdLoopEnd, 0, 0x0000 },
    [0xD0 - FIRST_COMMAND] = { CmdReadPort, 2, 0x0000 },
    [0xD1 - FIRST_COMMAND] = { CmdWritePort, 2, 0x000C },
    [0xD2 - FIRST_COMMAND] = { CmdCheckPortImport, 1, 0x0000 },
    [0xD3 - FIRST_COMMAND] = { CmdCheckPortExport, 1, 0x0000 },
    [0xD4 - FIRST_COMMAND] = { CmdParentWritePort, 2, 0x000C },
    [0xD5 - FIRST_COMMAND] = { CmdChildWritePort, 2, 0x000C },
    [0xD6 - FIRST_COMMAND] = { CmdParentReadPort, 2, 0x0000 },
    [0xD7 - FIRST_COMMAND] = { CmdChildReadPort, 2, 0x0000 },
    [0xD8 - FIRST_COMMAND] = { CmdRegLoad, 2, 0x0004 },
    [0xD9 - FIRST_COMMAND] = { CmdReg, 3, 0x0030 },
    [0xDA - FIRST_COMMAND] = { CmdReg, 3, 0x0010 },
    [0xDB - FIRST_COMMAND] = { CmdRegUni, 2, 0x0000 },
    [0xDC - FIRST_COMMAND] = { CmdRegTableLoad, 4, 0x00E0 },
    [0xE0 - FIRST_COMMAND] = { CmdTempo, 1, 0x0001 },
    [0xE1 - FIRST_COMMAND] = { CmdBankProgram, 1, 0x0001 },
    [0xE2 - FIRST_COMMAND] = { CmdBank, 1, 0x0000 },
    [0xE3 - FIRST_COMMAND] = { CmdProgram, 1, 0x0000 },
    [0xE7 - FIRST_COMMAND] = { CmdEnvScaleSet, 2, 0x0004 },
    [0xE8 - FIRST_COMMAND] = { CmdEnvSet, 2, 0x0008 },
    [0xE9 - FIRST_COMMAND] = { CmdSimpleAdsr, 5, 0x0155 },
    [0xEA - FIRST_COMMAND] = { CmdIgnore, 2, 0x0004 },
    [0xEB - FIRST_COMMAND] = { CmdIgnore, 1, 0x0000 },
    [0xEC - FIRST_COMMAND] = { CmdIgnore, 4, 0x0055 },
    [0xED - FIRST_COMMAND] = { CmdIgnore, 1, 0x0002 },
    [0xF0 - FIRST_COMMAND] = { CmdWait, 0, 0x0000 },
    [0xF1 - FIRST_COMMAND] = { CmdWaitByte, 1, 0x0000 },
    [0xF3 - FIRST_COMMAND] = { CmdSetInterruptTable, 1, 0x0002 },
    [0xF4 - FIRST_COMMAND] = { CmdSetInterrupt, 1, 0x0001 },
    [0xF5 - FIRST_COMMAND] = { CmdDisableInterrupt, 1, 0x0001 },
    [0xF6 - FIRST_COMMAND] = { CmdReturnInterrupt, 0, 0x0000 },
    [0xF7 - FIRST_COMMAND] = { CmdClearInterrupt, 0, 0x0000 },
    [0xF8 - FIRST_COMMAND] = { CmdInterruptTimer, 2, 0x0004 },
    [0xF9 - FIRST_COMMAND] = { CmdSyncCpu, 1, 0x0001 },
    [0xFD - FIRST_COMMAND] = { CmdPrintf, 0, 0x0000 },
    [0xFE - FIRST_COMMAND] = { CmdIgnore, 0, 0x0000 },
    [0xFF - FIRST_COMMAND] = { CmdFinish, 0, 0x0000 },
};

static u32 ReadParameter(WolfTrack* track, u32 type) {
    switch (type) {
        case 0:
            return ReadByte(track);
        case 1:
            return ReadBigEndian(track, 2);
        case 2:
            return ReadBigEndian(track, 3);
        case 3:
            return ReadRegister(track, ReadByte(track));
        default:
            return 0;
    }
}

static s32 ParseCommand(WolfTrack* track, u8 command, u16 typeOverride) {
    if (command == EXTENDED_COMMAND) {
        ReadByte(track);
        return 0;
    }
    if (command < FIRST_COMMAND) {
        return -1;
    }
    const CommandInfo* info = &kCommands[command - FIRST_COMMAND];
    u32 args[MAX_PARAMETERS] = { 0 };
    u16 types = info->parameterTypes | typeOverride;
    for (u32 i = 0; i < info->parameterCount; i++, types >>= 2) {
        args[i] = ReadParameter(track, types & 3);
    }
    return info->handler != NULL ? info->handler(track, args) : 0;
}

// JASSeqParser::parseRegCommand: each set mask bit, from the top, makes that parameter a register.
static s32 ParseRegisterCommand(WolfTrack* track, u32 parameterCount) {
    u8 mask = ReadByte(track);
    u16 typeOverride = 0;
    for (u32 i = 0; i < parameterCount; i++) {
        if (((mask << i) & 0x80) != 0) {
            typeOverride |= (u16)(3 << (2 * i));
        }
    }
    return ParseCommand(track, ReadByte(track), typeOverride);
}

static s32 ParseNote(WolfTrack* track, u8 key) {
    u8 flags = ReadByte(track);
    u8 velocity = ReadByte(track);
    if ((flags & 7) != 0) {
        NoteOn(track, flags & 7, key, velocity);
        return 0;
    }
    ExecuteGate(track, key, velocity, (u32)ReadMidiValue(track), flags);
    return 0;
}

static s32 Parse(WolfTrack* track) {
    u8 command = ReadByte(track);
    if ((command & 0x80) == 0) {
        return ParseNote(track, command);
    }
    switch (command & 0xF0) {
        case 0x80:
            if ((command & 7) != 0) {
                ReleaseNote(track, command & 7, 0);
            }
            return 0;
        case 0x90:
            return ParseRegisterCommand(track, (command & 7) + 1);
        default:
            return ParseCommand(track, command, 0);
    }
}

static bool IsNoteStopped(const WolfTrack* track) {
    return track->channels[0] == NULL;
}

// JASSeqCtrl::tickProc.
static s32 TickSequence(WolfTrack* track) {
    RaiseInterrupt(track, INTERRUPT_TICK);
    ProcessTimer(track);
    if (track->waitsNoteFinish) {
        if (!IsNoteStopped(track)) {
            return 0;
        }
        track->waitsNoteFinish = false;
    }
    if (track->waitTicks > 0) {
        track->waitTicks--;
    }
    CheckInterrupt(track);
    while ((track->waitTicks == 0 || track->isInInterrupt) && !track->waitsNoteFinish) {
        if (sParseBudget-- <= 0 || Parse(track) < 0) {
            return -1;
        }
    }
    return 0;
}

// JASTrack::tickProc: a child that finishes is closed and goes back to the pool.
static s32 TickTrack(WolfTrack* track) {
    s32 result = TickSequence(track);
    UpdateTimedParams(track);
    track->hasParamChange = true;
    if (result < 0) {
        return -1;
    }
    for (u32 i = 0; i < WOLF_TRACK_CHILDREN; i++) {
        WolfTrack* child = track->children[i];
        if (child != NULL && child->status == WOLF_TRACK_RUN && TickTrack(child) < 0) {
            UpdateSeq(GetRootTrack(track), false, 1.0f);
            CloseChildAt(track, i);
        }
    }
    return 0;
}

WolfTrack* WolfTrack_StartSequence(WolfVoice* voice, u32 start) {
    WolfTrack* track = AllocateTrack(voice);
    if (track == NULL) {
        return NULL;
    }
    track->soundParams = &voice->mixParams;
    track->cursor = start;
    track->status = WOLF_TRACK_RUN;
    return track;
}

void WolfTrack_RequestStop(WolfTrack* track) {
    if (track->status == WOLF_TRACK_RUN) {
        track->isStopRequested = true;
    }
}

// JASTrack::seqMain.
bool WolfTrack_RunSubframe(WolfTrack* track) {
    if (track->status != WOLF_TRACK_RUN) {
        return false;
    }
    if (track->isStopRequested) {
        UpdateSeq(track, true, 1.0f);
        CloseTrack(track);
        return false;
    }
    while (track->tickCounter >= 1.0f) {
        track->tickCounter -= 1.0f;
        sParseBudget = PARSE_BUDGET;
        if (TickTrack(track) < 0) {
            UpdateSeq(track, false, 1.0f);
            CloseTrack(track);
            return false;
        }
    }
    track->tickCounter += track->ticksPerSubframe;
    UpdateSeq(track, false, 1.0f);
    return true;
}

void WolfTrack_ReleaseTree(WolfTrack* track) {
    if (track->status == WOLF_TRACK_RUN) {
        CloseTrack(track);
    }
    FreeTrack(track);
}

// JASTrack::channelUpdateCallback, CB_TIMER: the gate's time is up.
void WolfTrack_OnChannelTimer(WolfChannel* channel) {
    WolfTrack* track = channel->track;
    WolfChannel_Release(channel, 0);
    WolfChannel_Free(channel);
    if (track->channels[0] == channel) {
        track->channels[0] = NULL;
    }
}

void WolfTrack_OnChannelStop(WolfChannel* channel) {
    WolfTrack* track = channel->track;
    for (u32 i = 0; i < WOLF_TRACK_NOTES; i++) {
        if (track->channels[i] == channel) {
            track->channels[i] = NULL;
            return;
        }
    }
}

// JASTrack::channelUpdateCallback, CB_START and CB_PLAY; DSP filters are the mixer's, which OoT's replaces.
void WolfTrack_ApplyChannelParams(WolfChannel* channel) {
    const WolfTrack* track = channel->track;
    channel->params = track->channelParams;
    channel->vibrato.depth = track->vibratoDepth;
    channel->vibrato.pitch = track->vibratoPitch;
    channel->tremolo.depth = track->tremoloDepth;
    channel->tremolo.pitch = track->tremoloPitch;
}

void WolfTrack_ForceParamUpdate(WolfTrack* track) {
    track->hasParamChange = true;
}
