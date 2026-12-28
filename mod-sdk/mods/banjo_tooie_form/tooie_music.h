#ifndef TOOIE_MUSIC_H
#define TOOIE_MUSIC_H

#include "tooie_host.h"

void TooieMusic_Register(const SOHModApi* api);
// Game thread, after bt_banjo_step: starts, fades and stops the Banjo-Tooie tunes Banjo's moves asked for.
void TooieMusic_PlayQueued(void);
// Game thread: drops what libbt asked for and stops every tune, as a scene change or the form leaving does.
void TooieMusic_StopAll(void);
// Game thread, every frame, paused too: follows the BGM's pause softening and frees the tunes that ran out.
void TooieMusic_FollowGameMusic(void);
// Game thread: a short pickup tune over the level music, which keeps playing under it.
void TooieMusic_PlayJingle(int32_t trackId);
// Game thread: whether the form plays the track now, for in-game probes.
bool TooieMusic_IsPlaying(int32_t trackId);
// Audio thread, every mix: applies the game thread's starts, fades and stops.
void TooieMusic_TakeCommands(void);
// Audio thread: adds the playing tunes to left and right in the 16-bit range, scaled by gain.
void TooieMusic_Mix(float* left, float* right, uint32_t frameCount, float gain);

#endif
