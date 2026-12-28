#ifndef TOOIE_AUDIO_H
#define TOOIE_AUDIO_H

#include "tooie_host.h"

void TooieAudio_Register(const SOHModApi* api);
// Game thread, right after bt_banjo_step: starts, steers and stops what Banjo-Tooie asked for this frame.
void TooieAudio_PlayQueued(PlayState* play);
int32_t TooieAudio_TakePeak(void);
// A sound of Banjo-Tooie's bank the form plays itself, unpositioned; volume 0..1 as BtSoundEvent's.
void TooieAudio_PlaySound(PlayState* play, int32_t soundId, float pitch, float volume);
// Moves the sounds started since the last call into outEvents, at most capacity; returns how many.
uint32_t TooieAudio_TakePlays(BtSoundEvent* outEvents, uint32_t capacity);

#endif
