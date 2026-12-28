#include "bk_synth.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VOICE_MAX 8
#define COMMAND_RING 64
#define HOST_OUTPUT_RATE 32000.0f
// n_alEnvmixerPull's subframe; parameter changes land on its boundaries.
#define SUBFRAME_SAMPLES 184
#define SUBFRAME_ROUNDING 0x5C
#define RAMP_STEP_SAMPLES 8
#define PAN_LEVELS 128
#define PAN_CENTRE 64
#define FULL_LEVEL 127
#define SEQUENCE_VOLUME 0x7FFF
#define UNITY_PITCH 32768.0f
#define MAX_RATIO 1.99996f
#define MICROS_PER_SECOND 1000000.0f
// AL_USEC_PER_FRAME: updateOsc's period.
#define OSCILLATOR_MICROS 16000
#define OSCILLATOR_VIBRATO 0x80
#define OSCILLATOR_RATE_CYCLE 259
#define OSCILLATOR_DELAY_SHIFT 14
#define DEPTH_CENTS_BASE 1.03099298f
#define TWO_PI 6.28318531f
#define CENTS_PER_OCTAVE 1200.0f
// The form's notes stand next to OoT's sound effects at the ocarina's loudness (captured 2026-12-17).
#define OUTPUT_GAIN 1.0f

_Static_assert((COMMAND_RING & (COMMAND_RING - 1)) == 0, "the ring is indexed with a mask");

typedef enum CommandKind {
    COMMAND_START,
    COMMAND_BEND,
    COMMAND_RELEASE,
    COMMAND_RELEASE_ALL,
} CommandKind;

typedef struct Command {
    CommandKind kind;
    uint32_t noteId;
    float bend;
    BkSynthNote note;
} Command;

typedef struct Ramp {
    float current;
    float target;
    float step;
} Ramp;

typedef struct Voice {
    bool isActive;
    uint32_t noteId;
    BkSynthNote note;
    int64_t age;
    // Position in the voice's stream: the wave, then its loop over and over.
    double position;
    float bend;
    float vibrato;
    int32_t envGain;
    int32_t velocity;
    int64_t decayAt;
    int64_t stopAt;
    bool isReleasing;
    Ramp left;
    Ramp right;
    int64_t nextOscillatorAt;
    int32_t oscillatorStep;
    int32_t oscillatorPeriod;
    float oscillatorCents;
} Voice;

static Command sCommands[COMMAND_RING];
// One writer per cursor: the game thread moves the head, the audio thread the tail.
static volatile uint32_t sCommandHead;
static volatile uint32_t sCommandTail;
static volatile int32_t sPeak;
static uint32_t sLastNoteId;
static Voice sVoices[VOICE_MAX];
static float sSubframe[SUBFRAME_SAMPLES][2];
static int32_t sSubframeUsed = SUBFRAME_SAMPLES;
// The two console samples the host's output falls between, and how far along it is.
static float sPrevious[2];
static float sNext[2];
static float sBetween = 1.0f;

// _n_timeToSamples.
static int64_t TimeToSamples(int32_t micros) {
    return (int64_t)((float)micros * BK_SYNTH_RATE / MICROS_PER_SECOND + 0.5f) & ~0xF;
}

static int64_t RoundToSubframe(int64_t samples) {
    return ((samples + SUBFRAME_ROUNDING) / SUBFRAME_SAMPLES) * SUBFRAME_SAMPLES;
}

static float CentsToRatio(float cents) {
    return powf(2.0f, cents / CENTS_PER_OCTAVE);
}

// eqpower[]: the envelope mixer's equal-power pan law.
static float GetPanGain(int32_t pan) {
    return roundf(32767.0f * cosf((float)pan * (TWO_PI / 4.0f) / (PAN_LEVELS - 1))) / 32768.0f;
}

// __n_vsVol without tremolo or the 0x7D controller, both at full.
static float CalculateVolume(const Voice* voice) {
    const uint32_t gain = ((uint32_t)FULL_LEVEL * voice->velocity * voice->envGain * FULL_LEVEL) >> 13;
    const uint32_t level =
        ((uint32_t)voice->note.sound.sampleVolume * SEQUENCE_VOLUME * voice->note.channelVolume) >> 14;

    return (float)((int16_t)((gain * level) >> 15));
}

// __n_vsPan.
static int32_t CalculatePan(const Voice* voice) {
    const int32_t pan = voice->note.pan - PAN_CENTRE + voice->note.sound.samplePan;

    return CLAMP(pan, 0, PAN_LEVELS - 1);
}

static void AimRamp(Ramp* ramp, float target, int64_t samples) {
    ramp->target = MAX(target, 1.0f);
    if (samples <= 0) {
        ramp->current = ramp->target;
        ramp->step = 0.0f;
        return;
    }
    ramp->step = (ramp->target - MAX(ramp->current, 1.0f)) * RAMP_STEP_SAMPLES / (float)samples;
}

// AL_FILTER_SET_VOLUME: a linear ramp from where the volume is to the new level over the rounded segment.
static void SetVolume(Voice* voice, float volume, int32_t micros) {
    const int64_t samples = RoundToSubframe(TimeToSamples(micros));
    const int32_t pan = CalculatePan(voice);

    AimRamp(&voice->left, volume * GetPanGain(pan), samples);
    AimRamp(&voice->right, volume * GetPanGain(PAN_LEVELS - 1 - pan), samples);
}

static void StepRamp(Ramp* ramp) {
    const bool isRising = ramp->step > 0.0f;

    ramp->current += ramp->step;
    if ((isRising && ramp->current >= ramp->target) || (!isRising && ramp->current <= ramp->target)) {
        ramp->current = ramp->target;
        ramp->step = 0.0f;
    }
}

// initOsc for vibrato (type 0x80): sine cents that start after the delay and step every AL_USEC_PER_FRAME.
static void StartVibrato(Voice* voice) {
    const BkOscillator* vibrato = &voice->note.vibrato;

    voice->vibrato = 1.0f;
    voice->nextOscillatorAt = -1;
    if (vibrato->type != OSCILLATOR_VIBRATO || vibrato->delay == 0) {
        return;
    }
    voice->oscillatorPeriod = OSCILLATOR_RATE_CYCLE - vibrato->rate;
    voice->oscillatorCents = powf(DEPTH_CENTS_BASE, (float)vibrato->depth);
    voice->nextOscillatorAt = TimeToSamples(vibrato->delay << OSCILLATOR_DELAY_SHIFT);
}

static void StepVibrato(Voice* voice) {
    if (voice->nextOscillatorAt < 0 || voice->age < voice->nextOscillatorAt) {
        return;
    }
    voice->oscillatorStep = (voice->oscillatorStep + 1) % MAX(voice->oscillatorPeriod, 1);
    voice->vibrato =
        CentsToRatio(sinf((float)voice->oscillatorStep / voice->oscillatorPeriod * TWO_PI) * voice->oscillatorCents);
    voice->nextOscillatorAt += TimeToSamples(OSCILLATOR_MICROS);
}

static void StartVoice(Voice* voice, const Command* command) {
    const BkEnvelope* envelope = &command->note.sound.envelope;

    memset(voice, 0, sizeof(*voice));
    voice->isActive = true;
    voice->noteId = command->noteId;
    voice->note = command->note;
    voice->bend = command->bend;
    voice->velocity = command->note.velocity;
    voice->envGain = envelope->attackVolume;
    voice->decayAt = RoundToSubframe(TimeToSamples(envelope->attackMicros));
    voice->stopAt = -1;
    voice->left.current = 1.0f;
    voice->right.current = 1.0f;
    SetVolume(voice, CalculateVolume(voice), envelope->attackMicros);
    StartVibrato(voice);
}

static void ReleaseVoice(Voice* voice) {
    const int32_t release = voice->note.sound.envelope.releaseMicros;

    if (!voice->isActive || voice->isReleasing) {
        return;
    }
    voice->isReleasing = true;
    voice->decayAt = -1;
    voice->velocity = 0;
    voice->envGain = 0;
    SetVolume(voice, 0.0f, release);
    voice->stopAt = voice->age + MAX(RoundToSubframe(TimeToSamples(release)), SUBFRAME_SAMPLES);
}

static Voice* TakeVoice(void) {
    Voice* oldest = &sVoices[0];

    for (int32_t index = 0; index < VOICE_MAX; index++) {
        if (!sVoices[index].isActive) {
            return &sVoices[index];
        }
        oldest = (sVoices[index].age > oldest->age) ? &sVoices[index] : oldest;
    }
    return oldest;
}

static void RunCommand(const Command* command) {
    switch (command->kind) {
        case COMMAND_START:
            StartVoice(TakeVoice(), command);
            break;
        case COMMAND_RELEASE_ALL:
            for (int32_t index = 0; index < VOICE_MAX; index++) {
                ReleaseVoice(&sVoices[index]);
            }
            break;
        case COMMAND_BEND:
        case COMMAND_RELEASE:
            for (int32_t index = 0; index < VOICE_MAX; index++) {
                Voice* voice = &sVoices[index];

                if (!voice->isActive || voice->noteId != command->noteId) {
                    continue;
                }
                if (command->kind == COMMAND_BEND) {
                    voice->bend = command->bend;
                } else {
                    ReleaseVoice(voice);
                }
            }
            break;
        default:
            break;
    }
}

static void TakeCommands(void) {
    uint32_t tail = sCommandTail;

    while (tail != sCommandHead) {
        RunCommand(&sCommands[tail & (COMMAND_RING - 1)]);
        tail++;
    }
    sCommandTail = tail;
}

// The voice's stream: the wave from its start, then the loop decoded from its own state for as long as it loops.
static float ReadStream(const BkWave* wave, int64_t index) {
    const int64_t loopLength = (int64_t)wave->loopEnd - wave->loopStart;

    if (index < 0) {
        return 0.0f;
    }
    if (wave->loopSamples == NULL || index < wave->loopEnd) {
        return index < wave->sampleCount ? wave->samples[index] : 0.0f;
    }
    return wave->loopSamples[(index - wave->loopEnd) % loopLength];
}

// The resampler's four-tap interpolation, as a Catmull-Rom spline.
static float ReadInterpolated(const BkWave* wave, double position) {
    const int64_t at = (int64_t)position;
    const float t = (float)(position - at);
    const float p0 = ReadStream(wave, at - 1);
    const float p1 = ReadStream(wave, at);
    const float p2 = ReadStream(wave, at + 1);
    const float p3 = ReadStream(wave, at + 2);

    return p1 + 0.5f * t * (p2 - p0 + t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + t * (3.0f * (p1 - p2) + p3 - p0)));
}

// n_resample: the ratio saturates below two and is quantised to 1/32768.
static float GetPitch(const Voice* voice) {
    const float ratio = fminf(voice->note.pitch * voice->bend * voice->vibrato, MAX_RATIO);

    return floorf(ratio * UNITY_PITCH) / UNITY_PITCH;
}

// False once a wave without a loop runs out.
static bool AdvancePosition(Voice* voice, float pitch) {
    const BkWave* wave = &voice->note.sound.wave;
    const double loopLength = (double)wave->loopEnd - wave->loopStart;

    voice->position += pitch;
    if (wave->loopSamples == NULL) {
        return voice->position < wave->sampleCount;
    }
    if (voice->position >= wave->loopEnd + loopLength) {
        voice->position -= loopLength;
    }
    return true;
}

static void ApplyEnvelopeEvents(Voice* voice) {
    if (voice->decayAt >= 0 && voice->age >= voice->decayAt) {
        voice->decayAt = -1;
        voice->envGain = voice->note.sound.envelope.decayVolume;
        SetVolume(voice, CalculateVolume(voice), voice->note.sound.envelope.decayMicros);
    }
    if (voice->stopAt >= 0 && voice->age >= voice->stopAt) {
        voice->isActive = false;
    }
}

static void RenderVoice(Voice* voice) {
    ApplyEnvelopeEvents(voice);
    StepVibrato(voice);
    if (!voice->isActive) {
        return;
    }
    const float pitch = GetPitch(voice);

    for (int32_t sample = 0; sample < SUBFRAME_SAMPLES; sample++) {
        const float value = ReadInterpolated(&voice->note.sound.wave, voice->position) / 32768.0f;

        if (sample % RAMP_STEP_SAMPLES == 0) {
            StepRamp(&voice->left);
            StepRamp(&voice->right);
        }
        sSubframe[sample][0] += value * voice->left.current;
        sSubframe[sample][1] += value * voice->right.current;
        if (!AdvancePosition(voice, pitch)) {
            voice->isActive = false;
            break;
        }
    }
    voice->age += SUBFRAME_SAMPLES;
}

static void RenderSubframe(void) {
    memset(sSubframe, 0, sizeof(sSubframe));
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        if (sVoices[index].isActive) {
            RenderVoice(&sVoices[index]);
        }
    }
    sSubframeUsed = 0;
}

static void ReadConsoleSample(float out[2]) {
    if (sSubframeUsed >= SUBFRAME_SAMPLES) {
        TakeCommands();
        RenderSubframe();
    }
    out[0] = sSubframe[sSubframeUsed][0];
    out[1] = sSubframe[sSubframeUsed][1];
    sSubframeUsed++;
}

static int16_t Saturate(float value) {
    return (int16_t)fmaxf(-32768.0f, fminf(32767.0f, value));
}

// Audio thread: the console's output, resampled to the host's rate.
static void Mix(int16_t* samples, uint32_t frameCount) {
    const float step = BK_SYNTH_RATE / HOST_OUTPUT_RATE;

    for (uint32_t frame = 0; frame < frameCount; frame++) {
        sBetween += step;
        while (sBetween >= 1.0f) {
            sBetween -= 1.0f;
            memcpy(sPrevious, sNext, sizeof(sNext));
            ReadConsoleSample(sNext);
        }
        for (int32_t side = 0; side < 2; side++) {
            const float value = sPrevious[side] + (sNext[side] - sPrevious[side]) * sBetween;
            const int16_t output = Saturate(value * OUTPUT_GAIN);

            samples[frame * 2 + side] = output;
            sPeak = MAX(sPeak, abs(output));
        }
    }
}

static void QueueCommand(const Command* command) {
    const uint32_t head = sCommandHead;

    if (head - sCommandTail >= COMMAND_RING) {
        return;
    }
    sCommands[head & (COMMAND_RING - 1)] = *command;
    sCommandHead = head + 1;
}

uint32_t BkSynth_StartNote(const BkSynthNote* note, float bend) {
    Command command = { COMMAND_START };

    sLastNoteId = (sLastNoteId == UINT32_MAX) ? 1 : sLastNoteId + 1;
    command.noteId = sLastNoteId;
    command.bend = bend;
    command.note = *note;
    QueueCommand(&command);
    return sLastNoteId;
}

void BkSynth_BendNote(uint32_t noteId, float bend) {
    const Command command = { COMMAND_BEND, noteId, bend };

    QueueCommand(&command);
}

void BkSynth_ReleaseNote(uint32_t noteId) {
    const Command command = { COMMAND_RELEASE, noteId };

    QueueCommand(&command);
}

void BkSynth_ReleaseAll(void) {
    const Command command = { COMMAND_RELEASE_ALL };

    QueueCommand(&command);
}

int32_t BkSynth_TakePeak(void) {
    const int32_t peak = sPeak;

    sPeak = 0;
    return peak;
}

void BkSynth_Register(const SOHModApi* api) {
    api->RegisterAudioMixInGroup(Mix, SOH_AUDIO_GROUP_SFX, NULL);
}
