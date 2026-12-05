#ifndef MM_SONG_JINGLE_H
#define MM_SONG_JINGLE_H

#include "soh/ModApi/ModApi.h"

// Sings an Ocarina of Time song's jingle with one of 2ship's OCARINA_INSTRUMENT_* in place of Audio_PlayFanfare.
// Returns false, leaving the fanfare to the caller, when the song has no single-voice jingle or mm.o2r is missing.
#define MM_SONG_JINGLE_SERVICE "mm.ocarina.jingle"
typedef bool (*MmSongJingleFunc)(uint8_t instrumentId, int32_t songId);

void MmSongJingle_Init(const SOHModApi* api);

#endif
