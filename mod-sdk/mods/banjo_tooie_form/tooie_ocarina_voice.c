#include "tooie_ocarina_voice.h"

#include <math.h>

#include "bk_music_bank.h"
#include "bk_synth.h"
#include "tooie_audio.h"
#include "tooie_body.h"
#include "tooie_concert.h"

// Programs of Banjo-Kazooie's opening (COMUSIC_8_STARTUP_MUSICAL); Banjo-Tooie's bank keeps them, samples and all.
#define PROGRAM_XYLOPHONE 1
#define PROGRAM_SAXOPHONE 8
#define PROGRAM_BANJO 44
#define PROGRAM_VIOLIN 48
#define PROGRAM_KAZOO 49
#define NOTE_VELOCITY 127
#define FULL_CHANNEL 127
#define PAN_CENTRE 64
#define PART_MAX 2
#define CENTS_PER_KEY 100.0f
#define CENTS_PER_OCTAVE 1200.0f
// AudioOcarina_StartNote's defaults, for the ocarina the transformations keep.
#define OCARINA_VOLUME (87.0f / 127.0f)
#define OCARINA_SFX_PORT_PITCH 0xD05
#define OCARINA_SFX_PORT_INSTRUMENT 0xD07

typedef struct Part {
    int32_t program;
    // The key OCARINA_PITCH_C4 plays: the octave the opening plays the instrument in.
    int32_t keyOfC4;
    uint8_t channelVolume;
    uint8_t pan;
} Part;

typedef struct Performance {
    uint8_t pitch;
    bool isOnOcarina;
    uint32_t noteIds[PART_MAX];
} Performance;

// The pair keeps the opening's mix: channel 2's kazoo at volume 120, pan 75; channel 1's banjo at 80, pan 55.
static const Part kArrangements[][PART_MAX] = {
    [TOOIE_INSTRUMENT_BANJO] = { { PROGRAM_BANJO, 48, FULL_CHANNEL, PAN_CENTRE } },
    [TOOIE_INSTRUMENT_KAZOO] = { { PROGRAM_KAZOO, 60, FULL_CHANNEL, PAN_CENTRE } },
    [TOOIE_INSTRUMENT_BANJO_AND_KAZOO] = { { PROGRAM_KAZOO, 60, FULL_CHANNEL, 75 }, { PROGRAM_BANJO, 48, 85, 55 } },
    [TOOIE_INSTRUMENT_XYLOPHONE] = { { PROGRAM_XYLOPHONE, 60, FULL_CHANNEL, PAN_CENTRE } },
    [TOOIE_INSTRUMENT_VIOLIN] = { { PROGRAM_VIOLIN, 60, FULL_CHANNEL, PAN_CENTRE } },
    [TOOIE_INSTRUMENT_SAXOPHONE] = { { PROGRAM_SAXOPHONE, 48, FULL_CHANNEL, PAN_CENTRE } },
};

static const SOHModApi* sApi;
static Performance sNote = { OCARINA_PITCH_NONE };
// The sound effect reads them for as long as the note sounds.
static f32 sOcarinaBend = 1.0f;
static f32 sOcarinaVolume = OCARINA_VOLUME;

static TooieInstrument GetInstrument(void) {
    const BtBanjo* banjo = TooieBody_GetBanjo();

    return banjo == NULL ? TOOIE_INSTRUMENT_NONE : TooieConcert_GetInstrument(banjo);
}

static bool FindBkNote(int32_t program, int32_t key, BkSynthNote* note) {
    const BkInstrument* instrument = BkMusicBank_GetInstrument(program);
    const BkSound* sound = instrument == NULL ? NULL : BkMusicBank_FindSound(instrument, key, NOTE_VELOCITY);

    if (sound == NULL) {
        return false;
    }
    note->sound = *sound;
    note->pitch = powf(2.0f, ((key - sound->keyBase) * CENTS_PER_KEY + sound->detuneCents) / CENTS_PER_OCTAVE);
    note->vibrato = instrument->vibrato;
    return true;
}

// Banjo-Tooie's copy of the instrument, decoded straight through: no loop state and no vibrato.
static bool FindTooieNote(int32_t program, int32_t key, BkSynthNote* note) {
    BtSound sound;

    if (!bt_get_instrument_note(program, key, NOTE_VELOCITY, &sound)) {
        return false;
    }
    note->sound = (BkSound){ 0 };
    note->sound.sampleVolume = (uint8_t)(sound.gain * FULL_CHANNEL);
    note->sound.samplePan = (uint8_t)(PAN_CENTRE + sound.pan * PAN_CENTRE);
    note->sound.envelope.attackMicros = (int32_t)(sound.attackSeconds * 1e6f);
    note->sound.envelope.decayMicros = sound.decaySeconds < 0.0f ? -1 : (int32_t)(sound.decaySeconds * 1e6f);
    note->sound.envelope.releaseMicros = (int32_t)(sound.releaseSeconds * 1e6f);
    note->sound.envelope.attackVolume = (uint8_t)(sound.attackLevel * FULL_CHANNEL);
    note->sound.envelope.decayVolume = (uint8_t)(sound.decayLevel * FULL_CHANNEL);
    note->sound.wave.samples = sound.samples;
    note->sound.wave.sampleCount = sound.sampleCount;
    if (sound.isLooping) {
        note->sound.wave.loopSamples = sound.samples + sound.loopStart;
        note->sound.wave.loopStart = sound.loopStart;
        note->sound.wave.loopEnd = sound.loopEnd;
    }
    note->pitch = sound.pitchRatio * sound.sampleRate / BK_SYNTH_RATE;
    note->vibrato = (BkOscillator){ 0 };
    return true;
}

static bool FindNote(const Part* part, uint8_t pitch, BkSynthNote* note) {
    const int32_t key = part->keyOfC4 + pitch;

    note->velocity = NOTE_VELOCITY;
    note->channelVolume = part->channelVolume;
    note->pan = part->pan;
    return FindBkNote(part->program, key, note) || FindTooieNote(part->program, key, note);
}

static bool StartOnInstruments(uint8_t pitch, float bend) {
    const TooieInstrument instrument = GetInstrument();
    bool hasStarted = false;

    if (instrument == TOOIE_INSTRUMENT_NONE) {
        return false;
    }
    for (int32_t index = 0; index < PART_MAX; index++) {
        const Part* part = &kArrangements[instrument][index];
        BkSynthNote note;

        if (part->program != 0 && FindNote(part, pitch, &note)) {
            sNote.noteIds[index] = BkSynth_StartNote(&note, bend);
            hasStarted = true;
        }
    }
    return hasStarted;
}

// AudioOcarina_StartNote with the plain ocarina.
static void StartOnOcarina(uint8_t pitch, float bend) {
    sOcarinaBend = bend;
    Audio_QueueCmdS8(0x6 << 24 | SEQ_PLAYER_SFX << 16 | OCARINA_SFX_PORT_INSTRUMENT, OCARINA_INSTRUMENT_DEFAULT - 1);
    Audio_QueueCmdS8(0x6 << 24 | SEQ_PLAYER_SFX << 16 | OCARINA_SFX_PORT_PITCH, pitch);
    Audio_PlaySfxGeneral(NA_SE_OC_OCARINA, &gSfxDefaultPos, 4, &sOcarinaBend, &sOcarinaVolume, &gSfxDefaultReverb);
    sNote.isOnOcarina = true;
}

static void ReleaseNote(void) {
    for (int32_t index = 0; index < PART_MAX; index++) {
        if (sNote.noteIds[index] != 0) {
            BkSynth_ReleaseNote(sNote.noteIds[index]);
        }
        sNote.noteIds[index] = 0;
    }
    if (sNote.isOnOcarina) {
        Audio_StopSfxById(NA_SE_OC_OCARINA);
    }
    sNote.isOnOcarina = false;
    sNote.pitch = OCARINA_PITCH_NONE;
}

static void BendNote(float bend) {
    sOcarinaBend = bend;
    for (int32_t index = 0; index < PART_MAX; index++) {
        if (sNote.noteIds[index] != 0) {
            BkSynth_BendNote(sNote.noteIds[index], bend);
        }
    }
}

// The host reports the held pitch every update; a new pitch strikes a new note.
void TooieOcarinaVoice_Sing(uint8_t pitch, float bend) {
    if (pitch == OCARINA_PITCH_NONE) {
        ReleaseNote();
        return;
    }
    if (pitch == sNote.pitch) {
        BendNote(bend);
        return;
    }
    ReleaseNote();
    sNote.pitch = pitch;
    if (!StartOnInstruments(pitch, bend)) {
        StartOnOcarina(pitch, bend);
    }
}

// Message_Update's choice of instrument for a teacher's demonstration: only the plain ocarina's are Link's to sound.
static bool IsDemonstratedOnOcarina(uint16_t ocarinaAction) {
    return ocarinaAction >= OCARINA_ACTION_TEACH_SARIA && ocarinaAction != OCARINA_ACTION_TEACH_EPONA &&
           ocarinaAction != OCARINA_ACTION_TEACH_LULLABY && ocarinaAction != OCARINA_ACTION_TEACH_STORMS;
}

// Playbacks echo Link's songs, but for the teachers', the scarecrows' and Skull Kid's own performances.
static bool IsLinksPlayback(const MessageContext* msgCtx) {
    switch (msgCtx->msgMode) {
        case MSGMODE_SONG_DEMONSTRATION_STARTING:
        case MSGMODE_SONG_DEMONSTRATION_SELECT_INSTRUMENT:
        case MSGMODE_SONG_DEMONSTRATION:
        case MSGMODE_SONG_DEMONSTRATION_DONE:
            return IsDemonstratedOnOcarina(msgCtx->ocarinaAction);
        case MSGMODE_SCARECROW_LONG_PLAYBACK:
        case MSGMODE_SCARECROW_PLAYBACK:
        case MSGMODE_MEMORY_GAME_START:
        case MSGMODE_MEMORY_GAME_LEFT_SKULLKID_PLAYING:
        case MSGMODE_MEMORY_GAME_LEFT_SKULLKID_WAIT:
        case MSGMODE_MEMORY_GAME_RIGHT_SKULLKID_PLAYING:
        case MSGMODE_MEMORY_GAME_RIGHT_SKULLKID_WAIT:
            return false;
        default:
            return true;
    }
}

// The host plays a playback's notes on the ocarina itself, then reports each one: the instruments take it over.
static void FollowPlayback(uint8_t pitch, float bend) {
    const bool isPlaybackOurs =
        sApi->IsFormActive(TOOIE_FORM_KEY) && gPlayState != NULL && IsLinksPlayback(&gPlayState->msgCtx);

    if (!isPlaybackOurs) {
        return;
    }
    ReleaseNote();
    if (pitch != OCARINA_PITCH_NONE && StartOnInstruments(pitch, bend)) {
        Audio_StopSfxById(NA_SE_OC_OCARINA);
        sNote.pitch = pitch;
    }
}

static void StopWithoutForm(void) {
    if (sNote.pitch != OCARINA_PITCH_NONE && !sApi->IsFormActive(TOOIE_FORM_KEY)) {
        ReleaseNote();
        BkSynth_ReleaseAll();
    }
}

void TooieOcarinaVoice_Register(const SOHModApi* api) {
    sApi = api;
    BkSynth_Register(api);
    SOH_REGISTER_HOOK(api, OnOcarinaPlaybackNote, FollowPlayback);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, StopWithoutForm);
}
