#ifndef SOH_MOD_API_MUSIC_DUCK_H
#define SOH_MOD_API_MUSIC_DUCK_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Game thread. Lowers the game's background music (BGM and sub-BGM, not fanfares or sound effects) to volume, an
// amplitude 0..1, over fadeSeconds, until the owner releases it; the lowest of all owners' ducks wins.
bool MusicDuck_Request(const char* owner, float volume, float fadeSeconds);
void MusicDuck_Release(const char* owner, float fadeSeconds);

#ifdef __cplusplus
}

void MusicDuck_Init();
#endif

#endif
