#ifndef BK_SYNTH_H
#define BK_SYNTH_H

#include "bk_music_bank.h"
#include "tooie_host.h"

// Banjo-Kazooie's sequence player and synthesizer (n_csplayer, n_env, n_resample) for notes the form plays itself:
// the console's 21998 Hz output, linear envelope ramps per 184-sample subframe, equal-power pan, vibrato oscillator.
#define BK_SYNTH_RATE 21998.0f

typedef struct BkSynthNote {
    // Copied with the note; its samples must outlive it.
    BkSound sound;
    // The key's alCents2Ratio, from the sound's key base and detune, at BK_SYNTH_RATE.
    float pitch;
    uint8_t velocity;
    uint8_t channelVolume;
    uint8_t pan;
    BkOscillator vibrato;
} BkSynthNote;

void BkSynth_Register(const SOHModApi* api);
// Game thread. Returns the note's id, 0 when the command queue is full.
uint32_t BkSynth_StartNote(const BkSynthNote* note, float bend);
// The channel's pitch bend, as a ratio on top of the key's pitch.
void BkSynth_BendNote(uint32_t noteId, float bend);
// __n_seqpReleaseVoice: fades out over the envelope's release time.
void BkSynth_ReleaseNote(uint32_t noteId);
void BkSynth_ReleaseAll(void);
// The output peak since the last call, for in-game probes.
int32_t BkSynth_TakePeak(void);

#endif
