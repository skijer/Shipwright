// Finds every note a JAudio2 sound effect sequence can play, whatever its random draws turn out to be.
#pragma once

#include "tp_audio_archive.h"

#include <cstdint>
#include <vector>

namespace TpAudio::Detail {

// Ports the game would set before playing (ground type, hit kind...) read as 0.
std::vector<Note> CollectSoundNotes(ByteView sequences, uint32_t start);

} // namespace TpAudio::Detail
