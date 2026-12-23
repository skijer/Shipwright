// Z2WolfHowlMgr on the game's ocarina: the wolf form's voice, so each note and song is sung with WL_V_HOWL.
#include "wolf_internal.h"

#define HOWL_GLIDE_RISE 7.0f
#define HOWL_GLIDE_FALL 7.0f
#define HOWL_RELEASE_TICKS 30.0f
#define HOWL_RELEASE_VOLUME_CURVE 2.0f
#define HOWL_RELEASE_PITCH_DROP 0.97f
#define HOWL_CENTER_PITCH OCARINA_PITCH_B4
#define SEMITONES_PER_OCTAVE 12.0f

typedef struct {
    bool isNoteHeld;
    bool isSounding;
    f32 targetPitch;
    f32 pitch;
    f32 releaseTicks;
} HowlVoice;

static HowlVoice sHowl;

// Z2Calc::getParamByExp's exponential curve, rising from 0 to 1 as progress goes from 0 to 1.
static f32 RiseByExp(f32 progress, f32 exponent) {
    return (expf(exponent * CLAMP(progress, 0.0f, 1.0f)) - 1.0f) / (expf(exponent) - 1.0f);
}

// WL_V_HOWL sounds a B4 at TP's centre pitch, so each note sits its interval away and the songs stay in tune
// with their fanfares; OoT's bend applies on top.
static f32 GetNotePitch(u8 note, f32 bend) {
    return powf(2.0f, ((f32)note - HOWL_CENTER_PITCH) / SEMITONES_PER_OCTAVE) * bend;
}

void SingWolfHowlNote(uint8_t note, float bend) {
    if (note == OCARINA_PITCH_NONE) {
        sHowl.isNoteHeld = false;
        return;
    }
    sHowl.targetPitch = GetNotePitch(note, bend);
    if (!sHowl.isSounding) {
        sHowl.pitch = sHowl.targetPitch;
    }
    sHowl.isNoteHeld = true;
    sHowl.isSounding = true;
    sHowl.releaseTicks = 0.0f;
}

// calcPitchMod: the howl glides a seventh of the way to the note each TP tick, and sags as it is released.
static f32 GlidePitch(f32 ticks) {
    f32 glide = sHowl.targetPitch > sHowl.pitch ? HOWL_GLIDE_RISE : HOWL_GLIDE_FALL;
    sHowl.pitch = sHowl.targetPitch + (sHowl.pitch - sHowl.targetPitch) * powf(1.0f - 1.0f / glide, ticks);
    if (sHowl.isNoteHeld) {
        return sHowl.pitch;
    }
    f32 release = sHowl.releaseTicks / HOWL_RELEASE_TICKS;
    return sHowl.pitch * (1.0f - (1.0f - HOWL_RELEASE_PITCH_DROP) * RiseByExp(release, 1.0f));
}

static void UpdateHowlVoice(PlayState* play, WolfBody* body) {
    if (!sHowl.isSounding) {
        return;
    }
    f32 ticks = TpTicks();
    f32 volume = 1.0f;
    if (!sHowl.isNoteHeld) {
        sHowl.releaseTicks += ticks;
        if (sHowl.releaseTicks >= HOWL_RELEASE_TICKS) {
            sHowl.isSounding = false;
            return;
        }
        volume = RiseByExp(1.0f - sHowl.releaseTicks / HOWL_RELEASE_TICKS, HOWL_RELEASE_VOLUME_CURVE);
    }
    PlayVoiceLevelTuned("WL_V_HOWL", GlidePitch(ticks), volume);
}

#ifdef S2H_MOD
// 2Ship's forms have no ocarina voice: while the wolf plays, MM's ocarina bank is muted and each note is howled.
static bool sIsOcarinaMuted;

static void HowlOcarinaNote(u8 note, f32 bendFreq, s8 instrument) {
    if (sIsOcarinaMuted) {
        SingWolfHowlNote(note, bendFreq);
    }
}

static void HowlPlaybackNote(u8 note, f32 bendFreq) {
    if (sIsOcarinaMuted) {
        SingWolfHowlNote(note, bendFreq);
    }
}

static void MuteOcarinaWhileWolfPlays(void) {
    bool shouldMute = gIsWolf && gPlayState != NULL && gPlayState->msgCtx.ocarinaMode == OCARINA_MODE_ACTIVE;
    if (shouldMute == sIsOcarinaMuted) {
        return;
    }
    AudioSfx_MuteBanks(shouldMute ? (1 << BANK_OCARINA) : 0);
    sIsOcarinaMuted = shouldMute;
    if (!shouldMute) {
        SingWolfHowlNote(OCARINA_PITCH_NONE, 1.0f);
    }
}
#endif

void InitWolfHowl(void) {
    RegisterWolfFrameHook(UpdateHowlVoice);
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(gApi, OnOcarinaNote, HowlOcarinaNote);
    SOH_REGISTER_HOOK(gApi, OnOcarinaPlaybackNote, HowlPlaybackNote);
    SOH_REGISTER_HOOK(gApi, OnGameFrameUpdate, MuteOcarinaWhileWolfPlays);
#endif
}
