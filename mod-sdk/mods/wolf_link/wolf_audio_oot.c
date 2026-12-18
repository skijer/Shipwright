#include "wolf_audio.h"

#include <math.h>
#include <string.h>
#include "variables.h"
#include "soh/Enhancements/audio/AudioSettings.h"

// Player sfx and Link's voice: distance class 0 and 2, both judged behind the screen at -65 (sVoiceBankParams,
// sPlayerBankParams).
#define SFX_PARAMS_PLAYER 0x400
#define SFX_PARAMS_VOICE 0x402
#define SFX_NO_DISTANCE 0x2000
#define SFX_NO_DISTANCE_PITCH 0x8000
#define SFX_NO_REVERB_DISTANCE 0x1000
#define SFX_NO_FILTER_DETUNE 0x800
#define SFX_FAR_BEHIND 0x400
#define SFX_ALWAYS_FILTERED 0x200
#define SOUND_OUTPUT_SURROUND 2
#define SOUND_MODE_STEREO 0
#define SOUND_MODE_HEADSET 1
#define SOUND_MODE_MONO 3
#define STEREO_BEHIND 0x10
#define STEREO_TOGGLE_LEFT 0x14
#define STEREO_TOGGLE_RIGHT 0x18
#define MUTE_STOPS_NOTES 0x08
#define MUTE_BLOCKS_NOTES (0x40 | 0x10)
#define MUTE_SOFTENS 0x20
#define REVERB_RING_MAX 0x4000
#define Q15 32768.0f

extern HOST_DATA u8 sAudioBaseFilter;
extern HOST_DATA u8 sAudioExtraFilter;
extern HOST_DATA u8 sAudioBaseFilter2;
extern HOST_DATA s8 sSoundOutputMode;
extern HOST_DATA s8 sAudioEnvReverb;
extern HOST_DATA s8 sAudioCodeReverb;
extern HOST_DATA s8 sSpecReverb;
extern HOST_DATA f32 sBehindScreenZ[2];

// The live state of the SFX player's first channel, where OoT plays Link's own sounds.
typedef struct {
    s8 soundMode;
    bool hasStereoEffects;
    Stereo stereo;
    f32 channelScale;
    bool isMuted;
    u8 muteBehavior;
    f32 muteVolumeScale;
    s32 reverbIndex;
    bool isMirrored;
} OotLiveState;

typedef struct {
    u32 windowSize;
    u32 downsampleRate;
    f32 decay;
    f32 volume;
    f32 leakRightToLeft;
    f32 leakLeftToRight;
    s16 filters[2][WOLF_FILTER_TAPS];
    bool hasFilter[2];
} ReverbParams;

typedef struct {
    ReverbParams settings;
    bool isActive;
    f32 ring[2][REVERB_RING_MAX];
    u32 slot;
    u32 phase;
    f32 delayedFrom[2];
    f32 delayedTo[2];
    s16 filterHistory[2][WOLF_FILTER_TAPS];
} ReverbState;

static OotLiveState sLive;
static ReverbState sReverb;

static void UpdateVoiceFilter(WolfVoice* voice, u8 filter);

static const SequenceChannel* GetPlayerSfxChannel(void) {
    const SequenceChannel* channel = gAudioContext.seqPlayers[SEQ_PLAYER_SFX].channels[0];
    return IS_SEQUENCE_CHANNEL_VALID(channel) ? channel : NULL;
}

static void ReadReverbParams(const SynthesisReverb* reverb, ReverbParams* out) {
    memset(out, 0, sizeof(*out));
    out->windowSize = reverb->windowSize;
    out->downsampleRate = MAX(reverb->downsampleRate, 1);
    out->decay = reverb->unk_0C / Q15;
    out->volume = reverb->unk_0A / Q15;
    out->leakRightToLeft = reverb->leakRtl / Q15;
    out->leakLeftToRight = reverb->leakLtr / Q15;
    const s16* filters[2] = { reverb->filterLeft, reverb->filterRight };
    for (s32 side = 0; side < 2; side++) {
        out->hasFilter[side] = filters[side] != NULL;
        if (out->hasFilter[side]) {
            memcpy(out->filters[side], filters[side], sizeof(out->filters[side]));
        }
    }
}

static bool IsSameReverbShape(const ReverbParams* a, const ReverbParams* b) {
    return a->windowSize == b->windowSize && a->downsampleRate == b->downsampleRate;
}

// AudioSynth_DoOneAudioUpdate runs a reverb only while its useReverb is set; a new window restarts the ring.
static void ReadLiveReverb(s32 reverbIndex) {
    bool isValid = reverbIndex >= 0 && reverbIndex < gAudioContext.numSynthesisReverbs;
    const SynthesisReverb* reverb = isValid ? &gAudioContext.synthesisReverbs[reverbIndex] : NULL;
    if (reverb == NULL || !reverb->useReverb || reverb->windowSize == 0 || reverb->windowSize > REVERB_RING_MAX) {
        sReverb.isActive = false;
        return;
    }
    ReverbParams settings;
    ReadReverbParams(reverb, &settings);
    if (!sReverb.isActive || !IsSameReverbShape(&settings, &sReverb.settings)) {
        memset(&sReverb, 0, sizeof(sReverb));
    }
    sReverb.settings = settings;
    sReverb.isActive = true;
}

// Assumes it runs on the audio thread, right after OoT's synthesis, which owns gAudioContext.
void WolfOot_ReadLiveState(void) {
    const SequencePlayer* player = &gAudioContext.seqPlayers[SEQ_PLAYER_SFX];
    const SequenceChannel* channel = GetPlayerSfxChannel();
    memset(&sLive, 0, sizeof(sLive));
    sLive.soundMode = gAudioContext.soundMode;
    sLive.channelScale = player->appliedFadeVolume * player->gameVolume;
    sLive.isMuted = player->muted;
    sLive.muteVolumeScale = player->muteVolumeScale;
    sLive.isMirrored = AudioSettings_GetMirroredWorld() != 0;
    if (channel != NULL) {
        sLive.hasStereoEffects = channel->stereoHeadsetEffects;
        sLive.stereo = channel->stereo;
        sLive.channelScale *= channel->volumeScale;
        sLive.muteBehavior = channel->muteBehavior;
        sLive.reverbIndex = channel->reverbIndex;
    }
    ReadLiveReverb(sLive.reverbIndex);
}

// The player's sfx channel stops its notes while muted with behaviour 8 (the pause menu, for one).
bool WolfOot_IsVoiceSilenced(void) {
    return sLive.isMuted && (sLive.muteBehavior & MUTE_STOPS_NOTES) != 0;
}

// A muted player channel with behaviour 0x40 or 0x10 starts no new note.
bool WolfOot_AreNewNotesBlocked(void) {
    return sLive.isMuted && (sLive.muteBehavior & MUTE_BLOCKS_NOTES) != 0;
}

// Audio_ComputeSoundVolume.
static f32 ComputeSoundVolume(u16 params, f32 dist) {
    if ((params & SFX_NO_DISTANCE) != 0) {
        return 1.0f;
    }
    if (dist > 10000.0f) {
        return 0.0f;
    }
    static const f32 kBaseDistances[4] = { 10000.0f / 20.0f, 10000.0f / 15.0f, 10000.0f / 10.5f, 10000.0f / 2.6f };
    f32 baseDist = kBaseDistances[params & 3];
    f32 minDist = baseDist / 5.0f;
    f32 volume;
    if (dist < minDist) {
        volume = 1.0f;
    } else if (dist < baseDist) {
        volume = (((baseDist - minDist) - (dist - minDist)) / (baseDist - minDist)) * 0.19f + 0.81f;
    } else {
        volume = (1.0f - ((dist - baseDist) / (10000.0f - baseDist))) * 0.81f;
    }
    return volume * volume;
}

// Audio_ComputeSoundReverb; the sound's own script reverb is TP's fx send, which the voice adds on its own bus.
static s32 ComputeSoundReverb(u16 params, f32 dist, f32 z) {
    s32 distAdd = 0;
    if ((params & SFX_NO_REVERB_DISTANCE) == 0) {
        if (dist < 2500.0f) {
            distAdd = (s8)(z > 0.0f ? (dist / 2500.0f) * 70.0f : (dist / 2500.0f) * 91.0f);
        } else {
            distAdd = 70;
        }
    }
    s32 reverb = distAdd + sAudioEnvReverb + sAudioCodeReverb + sSpecReverb;
    return MIN(reverb, 0x7F);
}

// Audio_ComputeSoundPanSigned.
static u8 ComputeSoundPan(f32 x, f32 z) {
    f32 absX = MIN(fabsf(x), 8000.0f);
    f32 absZ = MIN(fabsf(z), 8000.0f);
    f32 pan;
    if (x == 0.0f && z == 0.0f) {
        pan = 0.5f;
    } else if (absZ <= absX) {
        pan = (16000.0f - absX) / (3.3f * (16000.0f - absZ));
        if (x >= 0.0f) {
            pan = 1.0f - pan;
        }
    } else {
        pan = (x / (5.0769234f * absZ)) + 0.5f;
    }
    if (absZ < 50.0f && absX < 50.0f) {
        pan = ((pan - 0.5f) * SQ(absX / 50.0f)) + 0.5f;
    }
    return (u8)(s8)((pan * 127.0f) + 0.5f);
}

// Audio_ComputeSoundFreqScale for the player and voice banks: a detune while Link's base filter is on, and the
// pitch rising with distance.
static f32 ComputeSoundFreqScale(u16 params, f32 dist) {
    f32 freq = 1.0f;
    if (sAudioBaseFilter2 != 0 && (params & SFX_NO_FILTER_DETUNE) == 0) {
        freq *= 1.0293f - ((gAudioContext.audioRandom & 0xF) / 144.0f);
    }
    if ((params & SFX_NO_DISTANCE) == 0 && (params & SFX_NO_DISTANCE_PITCH) == 0) {
        freq += dist >= 10000.0f ? 0.2f : 0.2f * (dist / 10000.0f);
    }
    return freq;
}

// func_800F37B8: in surround, sounds behind the camera, and farther ones, are low-passed.
static u8 ComputeBehindFilter(u16 params, f32 behindScreenZ, f32 z, f32 dist, u8 pan) {
    u8 lowPass = 0;
    if (z < behindScreenZ) {
        u8 side = pan < 65 ? pan : 0x7F - pan;
        if (side >= 30) {
            lowPass = (u8)(((side * 10) - 300) / 34);
            lowPass = lowPass != 0 ? 0x10 - lowPass : 0;
        }
    }
    if (lowPass == 0 && (params & SFX_ALWAYS_FILTERED) != 0) {
        lowPass = 0xF;
    }
    static const f32 kDistanceFilters[4] = { 15.0f, 12.0f, 9.0f, 6.0f };
    f32 clamped = MIN(dist, 10000.0f / 5.2f);
    return (u8)(lowPass * 0x10 + (u8)((kDistanceFilters[params & 3] * clamped) / (10000.0f / 5.2f)));
}

// Audio_SetSfxProperties' surround stereo bits, which Ship stores as the channel's raw Stereo byte.
static u8 ComputeSurroundStereo(u8 previous, u16 params, f32 behindScreenZ, f32 z, u8 pan) {
    if ((params & SFX_NO_FILTER_DETUNE) != 0) {
        return 0;
    }
    u8 stereo = z < behindScreenZ ? STEREO_BEHIND : 0;
    if (((previous ^ stereo) & STEREO_BEHIND) == 0) {
        return previous;
    }
    return previous ^ (pan < 0x40 ? STEREO_TOGGLE_LEFT : STEREO_TOGGLE_RIGHT);
}

// AudioSynth_ProcessEnvelope's aEnvMixer: a strong side inverts the opposite dry channel.
static void ApplyStereoStrength(WolfOotOutput* out, Stereo stereo, u8 pan) {
    bool strongLeft = pan < 0x20;
    bool strongRight = pan > 0x60;
    switch (stereo.s.bit2) {
        case 1:
            strongLeft = stereo.s.strongLeft;
            strongRight = stereo.s.strongRight;
            break;
        case 2:
            strongLeft = stereo.s.strongLeft || strongLeft;
            strongRight = stereo.s.strongRight || strongRight;
            break;
        case 3:
            strongLeft = stereo.s.strongLeft != strongLeft;
            strongRight = stereo.s.strongRight != strongRight;
            break;
        default:
            break;
    }
    out->isLeftInverted = strongRight;
    out->isRightInverted = strongLeft;
}

// Audio_InitNoteSub's pan law for the output mode and channel; Ship's master volume is the mix host's to apply.
static void ComputePan(WolfOotOutput* out, f32 velocity, u8 pan, Stereo stereo) {
    f32 left;
    f32 right;
    pan &= 0x7F;
    out->isLeftInverted = false;
    out->isRightInverted = false;
    if (sLive.hasStereoEffects && sLive.soundMode == SOUND_MODE_HEADSET) {
        left = gHeadsetPanVolume[pan];
        right = gHeadsetPanVolume[0x7F - pan];
    } else if (sLive.hasStereoEffects && sLive.soundMode == SOUND_MODE_STEREO) {
        left = gStereoPanVolume[pan];
        right = gStereoPanVolume[0x7F - pan];
        ApplyStereoStrength(out, stereo, pan);
    } else if (sLive.soundMode == SOUND_MODE_MONO) {
        left = 0.707f;
        right = 0.707f;
    } else {
        out->isLeftInverted = stereo.s.strongRight;
        out->isRightInverted = stereo.s.strongLeft;
        left = gDefaultPanVolume[pan];
        right = gDefaultPanVolume[0x7F - pan];
    }
    velocity = CLAMP(velocity, 0.0f, 1.0f);
    out->dryLeft = velocity * left;
    out->dryRight = velocity * right;
}

// Audio_SequenceChannelProcessSound: the channel's volume, rounded to hundredths, squared.
static f32 ComputeChannelVelocity(f32 volume) {
    f32 channelVolume = floorf((volume * sLive.channelScale) * 100.0f) / 100.0f;
    if (sLive.isMuted && (sLive.muteBehavior & MUTE_SOFTENS) != 0) {
        channelVolume *= sLive.muteVolumeScale;
    }
    return WolfOot_IsVoiceSilenced() ? 0.0f : channelVolume * channelVolume;
}

static u8 ComputeFilter(u16 params, f32 behindScreenZ, f32 z, f32 dist, u8 pan) {
    u8 filter = sAudioBaseFilter | sAudioExtraFilter;
    if (filter != 0 || sSoundOutputMode != SOUND_OUTPUT_SURROUND || (params & SFX_NO_DISTANCE) != 0) {
        return filter;
    }
    return ComputeBehindFilter(params, behindScreenZ, z, dist, pan);
}

// Audio_SetSfxProperties for a voice at pos, as Audio_PlaySfxGeneral plays Link's sounds from projectedPos.
void WolfOot_ComputeVoice(WolfVoice* voice, const WolfEmitterPos* pos, bool isVoiceBank) {
    u16 params = isVoiceBank ? SFX_PARAMS_VOICE : SFX_PARAMS_PLAYER;
    f32 dist = pos->isDefault ? 0.0f : sqrtf(SQ(pos->x) + SQ(pos->y) + SQ(pos->z));
    f32 behindScreenZ = sBehindScreenZ[(params & SFX_FAR_BEHIND) != 0 ? 1 : 0];
    u8 pan = ComputeSoundPan(pos->x, pos->z);
    f32 volume = (u8)(ComputeSoundVolume(params, dist) * 127.0f) / 127.0f;
    Stereo stereo = sLive.stereo;
    if (sSoundOutputMode == SOUND_OUTPUT_SURROUND) {
        voice->surroundStereo = ComputeSurroundStereo(voice->surroundStereo, params, behindScreenZ, pos->z, pan);
        stereo.asByte = voice->surroundStereo | STEREO_BEHIND;
    }
    WolfOotOutput* out = &voice->ootTarget;
    ComputePan(out, ComputeChannelVelocity(volume), pan, stereo);
    out->reverb = ComputeSoundReverb(params, dist, pos->z) / 128.0f;
    out->freqScale = ComputeSoundFreqScale(params, dist);
    out->filter = ComputeFilter(params, behindScreenZ, pos->z, dist, pan);
    UpdateVoiceFilter(voice, out->filter);
    out->isWetLeftInverted = sLive.soundMode != SOUND_MODE_MONO && stereo.s.stereoHeadsetEffects;
    out->isWetRightInverted = sLive.soundMode != SOUND_MODE_MONO && stereo.s.usesHeadsetPanEffects;
}

// AudioHeap_LoadFilter: the high nibble picks a low-pass, the low nibble a high-pass, both averaged together.
static void LoadFilter(u8 filter, s16* taps) {
    u32 lowPass = (filter >> 4) & 0xF;
    u32 highPass = filter & 0xF;
    for (u32 i = 0; i < WOLF_FILTER_TAPS; i++) {
        if (highPass == 0) {
            taps[i] = sLowPassFilterData[8 * lowPass + i];
        } else if (lowPass == 0) {
            taps[i] = sHighPassFilterData[8 * (highPass - 1) + i];
        } else {
            taps[i] = (s16)((sLowPassFilterData[8 * lowPass + i] + sHighPassFilterData[8 * (highPass - 1) + i]) / 2);
        }
    }
}

// aFilter: each output is the eight samples before it weighed by the taps in reverse, so it lags one sample.
static f32 FilterSample(const s16* taps, s16* history, f32 input) {
    s64 sum = 0x4000;
    for (u32 k = 0; k < WOLF_FILTER_TAPS; k++) {
        sum += (s64)history[WOLF_FILTER_TAPS - 1 - k] * taps[k];
    }
    memmove(history, history + 1, (WOLF_FILTER_TAPS - 1) * sizeof(s16));
    history[WOLF_FILTER_TAPS - 1] = (s16)CLAMP(input * 32767.0f, -32768.0f, 32767.0f);
    return (f32)CLAMP(sum >> 15, -32768, 32767) / 32767.0f;
}

// aFilter blends the taps it is given with the last ones, so a filter change settles over a few updates.
static void UpdateVoiceFilter(WolfVoice* voice, u8 filter) {
    if (filter == 0) {
        memset(voice->filter, 0, sizeof(voice->filter));
        memset(voice->filterHistory, 0, sizeof(voice->filterHistory));
        memset(voice->sendHistory, 0, sizeof(voice->sendHistory));
        return;
    }
    s16 taps[WOLF_FILTER_TAPS];
    LoadFilter(filter, taps);
    for (u32 i = 0; i < WOLF_FILTER_TAPS; i++) {
        voice->filter[i] = (s16)((voice->filter[i] + taps[i]) / 2);
    }
}

static void StepOotOutput(WolfVoice* voice, WolfOotOutput* to) {
    const WolfOotOutput* target = &voice->ootTarget;
    f32 share = 1.0f / MAX(voice->ootStepsLeft, 1u);
    *to = *target;
    to->dryLeft = voice->oot.dryLeft + (target->dryLeft - voice->oot.dryLeft) * share;
    to->dryRight = voice->oot.dryRight + (target->dryRight - voice->oot.dryRight) * share;
    to->reverb = voice->oot.reverb + (target->reverb - voice->oot.reverb) * share;
    if (voice->ootStepsLeft > 0) {
        voice->ootStepsLeft--;
    }
}

static f32 Invert(f32 sample, bool isInverted) {
    return isInverted ? -sample : sample;
}

// One subframe of AudioSynth_ProcessNote's filter and envelope mixer, gains ramping to the update's target. The wet
// side is the dry one times the reverb amount; TP's own fx send joins it as the sound's script reverb would.
void WolfOot_MixVoice(WolfVoice* voice, f32* outLeft, f32* outRight, f32* wetLeft, f32* wetRight) {
    WolfOotOutput next;
    StepOotOutput(voice, &next);
    const WolfOotOutput* from = &voice->oot;
    bool isFiltered = next.filter != 0;
    for (s32 n = 0; n < WOLF_AUDIO_SUBFRAME; n++) {
        f32 t = (n + 1) / (f32)WOLF_AUDIO_SUBFRAME;
        f32 dry = isFiltered ? FilterSample(voice->filter, voice->filterHistory, voice->dry[n]) : voice->dry[n];
        f32 send = isFiltered ? FilterSample(voice->filter, voice->sendHistory, voice->send[n]) : voice->send[n];
        f32 gainLeft = Invert(from->dryLeft + (next.dryLeft - from->dryLeft) * t, next.isLeftInverted);
        f32 gainRight = Invert(from->dryRight + (next.dryRight - from->dryRight) * t, next.isRightInverted);
        f32 reverb = from->reverb + (next.reverb - from->reverb) * t;
        f32 wet = dry * reverb + send * (127.0f / 128.0f);
        outLeft[n] += dry * gainLeft;
        outRight[n] += dry * gainRight;
        wetLeft[n] += Invert(wet * gainLeft, next.isWetLeftInverted);
        wetRight[n] += Invert(wet * gainRight, next.isWetRightInverted);
    }
    voice->oot = next;
}

static void SwapIfMirrored(f32* outLeft, f32* outRight) {
    if (!sLive.isMirrored) {
        return;
    }
    for (s32 n = 0; n < WOLF_AUDIO_SUBFRAME; n++) {
        f32 left = outLeft[n];
        outLeft[n] = outRight[n];
        outRight[n] = left;
    }
}

static void CaptureDelayedSlot(void) {
    const ReverbParams* settings = &sReverb.settings;
    u32 oldest = sReverb.slot % settings->windowSize;
    u32 next = (sReverb.slot + 1) % settings->windowSize;
    for (s32 side = 0; side < 2; side++) {
        sReverb.delayedFrom[side] = sReverb.ring[side][oldest];
        sReverb.delayedTo[side] = sReverb.ring[side][next];
    }
}

static f32 FilterWet(s32 side, f32 wet) {
    if (!sReverb.settings.hasFilter[side]) {
        return wet;
    }
    return FilterSample(sReverb.settings.filters[side], sReverb.filterHistory[side], wet);
}

// One sample of the reverb: the ring, windowSize slots of downsampleRate samples, is read back as it was then.
static void ProcessReverbSample(f32 sendLeft, f32 sendRight, f32* outLeft, f32* outRight) {
    const ReverbParams* settings = &sReverb.settings;
    if (sReverb.phase == 0) {
        CaptureDelayedSlot();
    }
    f32 t = sReverb.phase / (f32)settings->downsampleRate;
    f32 delayedLeft = sReverb.delayedFrom[0] + (sReverb.delayedTo[0] - sReverb.delayedFrom[0]) * t;
    f32 delayedRight = sReverb.delayedFrom[1] + (sReverb.delayedTo[1] - sReverb.delayedFrom[1]) * t;
    *outLeft += delayedLeft * settings->volume;
    *outRight += delayedRight * settings->volume;
    f32 wetLeft = delayedLeft * settings->decay + delayedRight * settings->decay * settings->leakRightToLeft;
    f32 wetRight = delayedRight * settings->decay + delayedLeft * settings->decay * settings->leakLeftToRight;
    wetLeft = FilterWet(0, wetLeft + sendLeft);
    wetRight = FilterWet(1, wetRight + sendRight);
    if (sReverb.phase == 0) {
        sReverb.ring[0][sReverb.slot % settings->windowSize] = wetLeft;
        sReverb.ring[1][sReverb.slot % settings->windowSize] = wetRight;
    }
    sReverb.phase++;
    if (sReverb.phase >= settings->downsampleRate) {
        sReverb.phase = 0;
        sReverb.slot++;
    }
}

// AudioSynth_DoOneAudioUpdate's reverb on the voices' sends alone: OoT's own reverb already carries the game's.
void WolfOot_ProcessReverb(const f32* wetLeft, const f32* wetRight, f32* outLeft, f32* outRight) {
    if (sReverb.isActive) {
        for (s32 n = 0; n < WOLF_AUDIO_SUBFRAME; n++) {
            ProcessReverbSample(wetLeft[n], wetRight[n], &outLeft[n], &outRight[n]);
        }
    }
    SwapIfMirrored(outLeft, outRight);
}
