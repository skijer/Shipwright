#ifndef TOOIE_OCARINA_VOICE_H
#define TOOIE_OCARINA_VOICE_H

#include "tooie_host.h"

// Link's notes sound on the opening concert's instruments from Banjo-Kazooie's bank (Banjo-Tooie's without that
// ROM): Banjo's banjo, Kazooie's kazoo, both for the pair, Mumbo's instrument of the song. Transformations, which
// hold no instrument, keep the ocarina.
void TooieOcarinaVoice_Register(const SOHModApi* api);
// SOHFormDefinition.singOcarinaNote: free play and the melody of a played song.
void TooieOcarinaVoice_Sing(uint8_t pitch, float bend);

#endif
