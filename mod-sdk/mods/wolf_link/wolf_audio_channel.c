#include "wolf_audio.h"

#include <math.h>
#include <string.h>

#define OSC_STOPPED 0
#define OSC_ATTACK 1
#define OSC_HELD 2
#define OSC_RELEASE 3
#define OSC_DIRECT_RELEASE 4
#define ENVELOPE_LOOP 0xD
#define ENVELOPE_HOLD 0xE
#define ENVELOPE_STOP 0xF
#define LAST_ENVELOPE_MODE 10
#define CURVE_POINTS 16
#define COPIED_POINTS 16
#define OSCILLATOR_PROGRAMS 0xF0
// JASChannel::updateDSPChannel steps envelopes by 48000 / dac rate and LFOs by 32028.5 / dac rate per subframe.
#define OSC_TICK (48000.0f / WOLF_AUDIO_RATE)
#define LFO_TICK (32028.5f / WOLF_AUDIO_RATE)
#define LFO_CYCLE (1.0f / 72.0f)
// JASDsp::TChannel::setPitch saturates at 0x7FFF, in 4096ths.
#define MAX_PITCH (32767.0f / 4096.0f)
#define TWO_PI 6.2831853f

typedef struct {
    f32 volume;
    f32 pitch;
    f32 pan;
    f32 fxmix;
    f32 dolby;
    f32 vibrato;
    f32 tremolo;
} EffectParams;

typedef struct {
    WolfOscData data;
    WolfEnvPoint attack[COPIED_POINTS];
    WolfEnvPoint release[COPIED_POINTS];
} OscCopy;

static WolfChannel sChannels[WOLF_CHANNEL_POOL];
static OscCopy sOscCopies[WOLF_CHANNEL_POOL][WOLF_OSCILLATORS];

// JASOscillator's curve tables: linear, square, square root and sample cell.
static const f32 kCurves[4][CURVE_POINTS + 1] = {
    { 1.0f, 0.9375f, 0.875f, 0.8125f, 0.75f, 0.6875f, 0.625f, 0.5625f, 0.5f, 0.4375f, 0.375f, 0.3125f, 0.25f, 0.1875f,
      0.125f, 0.0625f, 0.0f },
    { 1.0f, 0.968246f, 0.935414f, 0.901388f, 0.866025f, 0.829156f, 0.790569f, 0.75f, 0.707107f, 0.661438f, 0.612372f,
      0.559017f, 0.5f, 0.433013f, 0.353553f, 0.25f, 0.0f },
    { 1.0f, 0.878906f, 0.765625f, 0.660156f, 0.5625f, 0.472656f, 0.390625f, 0.316406f, 0.25f, 0.191406f, 0.140625f,
      0.097656f, 0.0625f, 0.035156f, 0.015625f, 0.003906f, 0.0f },
    { 1.0f, 0.970489f, 0.781274f, 0.546281f, 0.399792f, 0.289315f, 0.212104f, 0.157476f, 0.112613f, 0.08179f, 0.057985f,
      0.043642f, 0.030824f, 0.023713f, 0.015259f, 0.009156f, 0.0f },
};

// JASDrumSet::getParam's oscillator: no table, so it holds at 1.
static const WolfOscData kPercussionOsc = { WOLF_OSC_TARGET_VOLUME, 1.0f, NULL, NULL, 1.0f, 0.0f };

static void InitOscillator(WolfOscillator* osc, const WolfOscData* data) {
    memset(osc, 0, sizeof(*osc));
    osc->data = data;
    if (data == NULL) {
        return;
    }
    if (data->attack == NULL) {
        osc->state = OSC_HELD;
        osc->value = 1.0f;
        return;
    }
    osc->to = data->attack[0].value / 32768.0f;
    osc->curve = (u8)data->attack[0].mode;
    osc->state = OSC_ATTACK;
}

static void UpdateOscillatorValue(WolfOscillator* osc, f32 duration) {
    const f32* curve = kCurves[osc->curve & 3];
    f32 position = duration > 0.0f ? CURVE_POINTS * (osc->time / duration) : (f32)CURVE_POINTS;
    u32 index = MIN((u32)position, (u32)CURVE_POINTS - 1);
    f32 fraction = position - index;
    f32 weight = (1.0f - fraction) * curve[index] + fraction * curve[index + 1];
    osc->value = osc->from * weight + osc->to * (1.0f - weight);
}

static bool AdvanceOscillatorPoint(WolfOscillator* osc, const WolfEnvPoint* table) {
    osc->time -= table[osc->point].time;
    osc->value = osc->to;
    osc->point++;
    osc->from = osc->value;
    const WolfEnvPoint* next = &table[osc->point];
    switch (next->mode) {
        case ENVELOPE_STOP:
            osc->state = OSC_STOPPED;
            return false;
        case ENVELOPE_HOLD:
            osc->state = OSC_HELD;
            return false;
        case ENVELOPE_LOOP:
            osc->point = (u16)next->value;
            return true;
        default:
            osc->curve = (u8)next->mode;
            osc->to = next->value / 32768.0f;
            return true;
    }
}

// JASOscillator::update.
static void UpdateOscillator(WolfOscillator* osc) {
    if (osc->state == OSC_DIRECT_RELEASE) {
        f32 duration = (f32)(osc->directRelease & 0x3FFF);
        if (osc->time < duration) {
            UpdateOscillatorValue(osc, duration);
        } else {
            osc->value = osc->to;
            osc->state = OSC_STOPPED;
        }
        return;
    }
    if (osc->state == OSC_HELD || osc->state == OSC_STOPPED) {
        return;
    }
    const WolfEnvPoint* table = osc->state == OSC_ATTACK ? osc->data->attack : osc->data->release;
    if (table == NULL) {
        osc->state = OSC_HELD;
        return;
    }
    while (osc->time >= table[osc->point].time) {
        if (!AdvanceOscillatorPoint(osc, table)) {
            return;
        }
    }
    UpdateOscillatorValue(osc, table[osc->point].time);
}

static void IncrementOscillator(WolfOscillator* osc, f32 amount) {
    if (osc->state != OSC_ATTACK && osc->state != OSC_RELEASE && osc->state != OSC_DIRECT_RELEASE) {
        return;
    }
    osc->time += amount * osc->data->rate;
    UpdateOscillator(osc);
}

static f32 GetOscillatorValue(const WolfOscillator* osc) {
    return osc->value * osc->data->scale + osc->data->vertex;
}

// JASOscillator::release: a direct release fades from the current value over its own time and curve.
static void ReleaseOscillator(WolfOscillator* osc) {
    if (osc->data->release == NULL && osc->directRelease == 0) {
        osc->state = OSC_STOPPED;
        return;
    }
    if (osc->directRelease != 0) {
        osc->time = 0.0f;
        osc->from = osc->value;
        osc->to = 0.0f;
        osc->point = 0;
        osc->curve = (u8)((osc->directRelease >> 14) & 3);
        osc->state = OSC_DIRECT_RELEASE;
        UpdateOscillator(osc);
        return;
    }
    if (osc->data->attack != osc->data->release) {
        osc->time = 0.0f;
        osc->from = osc->value;
        osc->to = osc->data->release[0].value / 32768.0f;
        osc->point = 0;
        osc->curve = (u8)osc->data->release[0].mode;
    }
    osc->state = OSC_RELEASE;
    UpdateOscillator(osc);
}

static f32 GetLfoValue(const WolfLfo* lfo) {
    if (lfo->delayLeft != 0 || lfo->depth == 0.0f) {
        return 0.0f;
    }
    return lfo->depth * sinf(TWO_PI * lfo->phase);
}

static void IncrementLfo(WolfLfo* lfo, f32 amount) {
    if (lfo->delayLeft != 0) {
        lfo->delayLeft--;
        return;
    }
    lfo->phase += amount * (LFO_CYCLE * lfo->pitch);
    if (lfo->phase >= 1.0f) {
        lfo->phase -= 1.0f;
    }
}

static void ResetLfo(WolfLfo* lfo) {
    lfo->delayLeft = lfo->delay;
    lfo->phase = 0.0f;
}

static void InitEffectParams(EffectParams* effect) {
    effect->volume = 1.0f;
    effect->pitch = 1.0f;
    effect->pan = 0.5f;
    effect->fxmix = 0.0f;
    effect->dolby = 0.0f;
    effect->vibrato = 1.0f;
    effect->tremolo = 1.0f;
}

// JASChannel::effectOsc.
static void ApplyOscillatorEffect(const WolfOscillator* osc, EffectParams* effect) {
    f32 value = GetOscillatorValue(osc);
    switch (osc->data->target) {
        case WOLF_OSC_TARGET_VOLUME:
            effect->volume *= value;
            break;
        case WOLF_OSC_TARGET_PITCH:
            effect->pitch *= value;
            break;
        case WOLF_OSC_TARGET_PAN:
            effect->pan += value - 0.5f;
            break;
        case WOLF_OSC_TARGET_FXMIX:
            effect->fxmix += value;
            break;
        case WOLF_OSC_TARGET_DOLBY:
            effect->dolby += value;
            break;
        case WOLF_OSC_TARGET_VIBRATO:
            effect->vibrato *= value;
            break;
        case WOLF_OSC_TARGET_TREMOLO:
            effect->tremolo *= value;
            break;
        default:
            break;
    }
}

// JASChannel::updateEffectorParam as the auto mixer (bus 0 = 0xFFFF, which every sound effect connects) sets it.
static void ComputeChannelVolume(WolfChannel* channel, const EffectParams* effect) {
    f32 velocity = channel->velocity / 127.0f;
    f32 volume = channel->soundParams.volume * effect->volume * channel->params.volume *
                 (effect->tremolo * GetLfoValue(&channel->tremolo) + 1.0f) * velocity * velocity;
    channel->targetVolume = CLAMP(volume, 0.0f, 1.0f);
    f32 fxmix = channel->soundParams.fxmix + effect->fxmix + channel->params.fxmix;
    channel->fxmix = CLAMP(fxmix, 0.0f, 1.0f);
}

static void ComputeChannelPitch(WolfChannel* channel, const EffectParams* effect) {
    f32 octaves = channel->params.bend + (channel->key + channel->keySweep) / 12.0f +
                  effect->vibrato * GetLfoValue(&channel->vibrato);
    f32 pitch = channel->soundParams.pitch * effect->pitch * exp2f(octaves) * channel->params.pitch;
    channel->step = CLAMP(pitch, 0.0f, MAX_PITCH);
}

static void DetachChannel(WolfChannel* channel) {
    if (channel->track != NULL) {
        WolfTrack_OnChannelStop(channel);
        channel->track = NULL;
    }
}

// The DSP frees a channel at once; it fades out over one more subframe so the cut never clicks.
static void EndChannel(WolfChannel* channel) {
    DetachChannel(channel);
    channel->isEnding = true;
    channel->targetVolume = 0.0f;
}

// JASChannel::initialUpdateDSPChannel; the mixer volume starts from silence for the same reason.
static void StartChannel(WolfChannel* channel) {
    if (channel->track != NULL) {
        WolfTrack_ApplyChannelParams(channel);
    }
    EffectParams effect;
    InitEffectParams(&effect);
    for (u32 i = 0; i < WOLF_OSCILLATORS; i++) {
        if (channel->oscillators[i].data != NULL) {
            UpdateOscillator(&channel->oscillators[i]);
            ApplyOscillatorEffect(&channel->oscillators[i], &effect);
        }
    }
    ResetLfo(&channel->vibrato);
    ResetLfo(&channel->tremolo);
    ComputeChannelVolume(channel, &effect);
    ComputeChannelPitch(channel, &effect);
    channel->volume = 0.0f;
    channel->hasStarted = true;
}

static bool AdvanceOscillators(WolfChannel* channel, EffectParams* effect) {
    for (u32 i = 0; i < WOLF_OSCILLATORS; i++) {
        WolfOscillator* osc = &channel->oscillators[i];
        if (osc->data == NULL) {
            continue;
        }
        IncrementOscillator(osc, OSC_TICK);
        ApplyOscillatorEffect(osc, effect);
        if (i == 0 && osc->state == OSC_STOPPED) {
            return false;
        }
    }
    return true;
}

static void TickUpdateTimer(WolfChannel* channel) {
    if (channel->updateTimer == 0) {
        return;
    }
    channel->updateTimer--;
    if (channel->updateTimer == 0 && channel->track != NULL) {
        WolfTrack_OnChannelTimer(channel);
    }
}

// JASChannel::updateDSPChannel. A releasing channel with no envelope to release would ring forever, so it ends.
static void UpdateChannel(WolfChannel* channel) {
    if (channel->track != NULL) {
        WolfTrack_ApplyChannelParams(channel);
    }
    IncrementLfo(&channel->vibrato, LFO_TICK);
    IncrementLfo(&channel->tremolo, LFO_TICK);
    TickUpdateTimer(channel);
    EffectParams effect;
    InitEffectParams(&effect);
    bool hasEnvelope = channel->oscillators[0].data != NULL;
    if (!AdvanceOscillators(channel, &effect) || (!hasEnvelope && channel->status == WOLF_CHANNEL_RELEASING)) {
        EndChannel(channel);
        return;
    }
    ComputeChannelVolume(channel, &effect);
    ComputeChannelPitch(channel, &effect);
    if (channel->keySweepCount != 0) {
        channel->keySweep += (channel->keySweepTarget - channel->keySweep) / channel->keySweepCount;
        channel->keySweepCount--;
    }
}

static const WolfKeyRegion* FindRegion(const WolfInstrument* instrument, u32 key) {
    for (u32 i = 0; i < instrument->regionCount; i++) {
        const WolfKeyRegion* region = &instrument->regions[i];
        bool isMatch = instrument->isPercussion ? key == region->key : key <= region->key;
        if (isMatch) {
            return region;
        }
    }
    return NULL;
}

static WolfChannel* AllocateChannel(void) {
    for (s32 i = 0; i < WOLF_CHANNEL_POOL; i++) {
        if (!sChannels[i].isUsed) {
            memset(&sChannels[i], 0, sizeof(sChannels[i]));
            sChannels[i].isUsed = true;
            return &sChannels[i];
        }
    }
    return NULL;
}

static void InitChannelParams(WolfChannelParams* params) {
    params->volume = 1.0f;
    params->pitch = 1.0f;
    params->bend = 0.0f;
    params->pan = 0.5f;
    params->fxmix = 0.0f;
    params->dolby = 0.0f;
}

static void InitLfo(WolfLfo* lfo) {
    memset(lfo, 0, sizeof(*lfo));
    lfo->pitch = 1.0f;
}

static void SetInstrumentSound(WolfChannel* channel, const WolfInstrument* instrument, const WolfKeyRegion* region) {
    const WolfWave* wave = channel->wave;
    channel->soundParams.volume = instrument->volume * region->volume;
    channel->soundParams.pitch = instrument->pitch * region->pitch * (wave->sampleRate / WOLF_AUDIO_RATE);
    channel->soundParams.pan = instrument->isPercussion ? region->pan : 0.5f;
    channel->soundParams.fxmix = 0.0f;
    channel->soundParams.dolby = 0.0f;
}

// JASBank::noteOn with JASBasicInst::getParam or JASDrumSet::getParam; oscillator programs (0xF0 on) and waves no
// mod sound reaches yield no channel.
WolfChannel* WolfChannel_NoteOn(WolfVoice* voice, u16 bank, u16 program, u32 key, u32 velocity) {
    const WolfInstrument* instrument = program < OSCILLATOR_PROGRAMS ? WolfAudio_FindInstrument(bank, program) : NULL;
    const WolfKeyRegion* region = instrument != NULL ? FindRegion(instrument, key) : NULL;
    if (region == NULL || region->wave < 0) {
        return NULL;
    }
    WolfChannel* channel = AllocateChannel();
    if (channel == NULL) {
        return NULL;
    }
    channel->voice = voice;
    channel->wave = &gWolfAudio.waves[region->wave];
    channel->status = WOLF_CHANNEL_PLAYING;
    SetInstrumentSound(channel, instrument, region);
    channel->key = instrument->isPercussion ? 0 : (s32)key - channel->wave->baseKey;
    channel->velocity = velocity;
    InitLfo(&channel->vibrato);
    InitLfo(&channel->tremolo);
    InitChannelParams(&channel->params);
    if (instrument->isPercussion) {
        InitOscillator(&channel->oscillators[0], &kPercussionOsc);
    } else {
        InitOscillator(&channel->oscillators[0], instrument->oscillators[0]);
        InitOscillator(&channel->oscillators[1], instrument->oscillators[1]);
    }
    WolfChannel_SetDirectRelease(channel, region->release);
    return channel;
}

static void CopyEnvelope(WolfEnvPoint* to, const WolfEnvPoint* from) {
    for (u32 i = 0; i < COPIED_POINTS; i++) {
        to[i] = from[i];
        if (from[i].mode > LAST_ENVELOPE_MODE) {
            return;
        }
    }
    to[COPIED_POINTS - 1].mode = ENVELOPE_STOP;
}

// A track's oscillator lives in the track, which may be reused while the channel still releases, so it is copied.
void WolfChannel_SetOscillator(WolfChannel* channel, u32 index, const WolfOscData* data) {
    OscCopy* copy = &sOscCopies[channel - sChannels][index];
    copy->data = *data;
    if (data->attack != NULL) {
        CopyEnvelope(copy->attack, data->attack);
        copy->data.attack = copy->attack;
    }
    if (data->release != NULL) {
        CopyEnvelope(copy->release, data->release);
        copy->data.release = data->release == data->attack ? copy->attack : copy->release;
    }
    InitOscillator(&channel->oscillators[index], &copy->data);
}

void WolfChannel_SetDirectRelease(WolfChannel* channel, u16 release) {
    channel->oscillators[0].directRelease = release;
}

void WolfChannel_SetKeySweepTarget(WolfChannel* channel, s32 target, u32 count) {
    if (count == 0) {
        channel->keySweep = (f32)target;
    } else {
        channel->keySweep = 0.0f;
        channel->keySweepTarget = (f32)target;
    }
    channel->keySweepCount = count;
}

void WolfChannel_Release(WolfChannel* channel, u16 directRelease) {
    if (channel->status != WOLF_CHANNEL_PLAYING) {
        return;
    }
    if (directRelease != 0) {
        WolfChannel_SetDirectRelease(channel, directRelease);
    }
    for (u32 i = 0; i < WOLF_OSCILLATORS; i++) {
        if (channel->oscillators[i].data != NULL) {
            ReleaseOscillator(&channel->oscillators[i]);
        }
    }
    channel->status = WOLF_CHANNEL_RELEASING;
}

void WolfChannel_Free(WolfChannel* channel) {
    channel->track = NULL;
}

// JASDSPChannel::updateAll: one update per subframe, the first being the channel's start.
void WolfChannel_UpdateAll(void) {
    for (s32 i = 0; i < WOLF_CHANNEL_POOL; i++) {
        WolfChannel* channel = &sChannels[i];
        if (!channel->isUsed) {
            continue;
        }
        if (channel->isEnding) {
            channel->isUsed = false;
        } else if (!channel->hasStarted) {
            StartChannel(channel);
        } else {
            UpdateChannel(channel);
        }
    }
}

static f32 ReadWaveSample(const WolfWave* wave, s64 index) {
    if (index < 0) {
        return 0.0f;
    }
    if (wave->isLooping && index >= (s64)wave->loopEnd) {
        u32 loopLength = wave->loopEnd - wave->loopStart;
        index = wave->loopStart + (index - wave->loopStart) % loopLength;
    }
    return index < (s64)wave->sampleCount ? wave->pcm[index] / 32768.0f : 0.0f;
}

// Catmull-Rom over four samples: cheap, and clean enough that pitched-up waves do not crunch.
static f32 InterpolateWave(const WolfWave* wave, f64 position) {
    s64 index = (s64)position;
    f32 t = (f32)(position - (f64)index);
    f32 y0 = ReadWaveSample(wave, index - 1);
    f32 y1 = ReadWaveSample(wave, index);
    f32 y2 = ReadWaveSample(wave, index + 1);
    f32 y3 = ReadWaveSample(wave, index + 2);
    f32 c1 = 0.5f * (y2 - y0);
    f32 c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    f32 c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * t + c2) * t + c1) * t + y1;
}

static bool AdvanceWave(WolfChannel* channel, f64 step) {
    const WolfWave* wave = channel->wave;
    channel->position += step;
    if (wave->isLooping) {
        while (channel->position >= wave->loopEnd) {
            channel->position -= wave->loopEnd - wave->loopStart;
        }
        return true;
    }
    return channel->position < wave->sampleCount;
}

// The DSP ramps each channel's mixer volume across the subframe; a one-shot wave that runs out ends its channel.
static void RenderChannel(WolfChannel* channel) {
    WolfVoice* voice = channel->voice;
    f64 step = (f64)channel->step * voice->oot.freqScale;
    f32 from = channel->volume;
    f32 delta = (channel->targetVolume - from) / WOLF_AUDIO_SUBFRAME;
    for (s32 n = 0; n < WOLF_AUDIO_SUBFRAME; n++) {
        f32 sample = InterpolateWave(channel->wave, channel->position) * (from + delta * (n + 1));
        voice->dry[n] += sample;
        voice->send[n] += sample * channel->fxmix;
        if (!AdvanceWave(channel, step)) {
            EndChannel(channel);
            break;
        }
    }
    channel->volume = channel->targetVolume;
}

void WolfChannel_RenderAll(void) {
    for (s32 i = 0; i < WOLF_CHANNEL_POOL; i++) {
        if (sChannels[i].isUsed && sChannels[i].hasStarted) {
            RenderChannel(&sChannels[i]);
        }
    }
}

bool WolfChannel_IsVoiceSounding(const WolfVoice* voice) {
    for (s32 i = 0; i < WOLF_CHANNEL_POOL; i++) {
        if (sChannels[i].isUsed && sChannels[i].voice == voice) {
            return true;
        }
    }
    return false;
}

void WolfChannel_StopAll(void) {
    for (s32 i = 0; i < WOLF_CHANNEL_POOL; i++) {
        sChannels[i].isUsed = false;
    }
}
