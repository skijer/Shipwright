// Extracts Wolf Link's sound effects from Twilight Princess's JAudio2 data (Z2Sound.baa and its wave archives).
#pragma once

#include "wolf_assets.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace TpAudio {

// Reads every wolf sound the mod knows by name, through the disc reader (reads only the files it needs): each sound's
// sequence and table entry, the instruments its notes can reach and their waves. extraNames adds sounds found
// elsewhere, such as those the wolf's clips start.
bool ReadWolfSounds(WolfAssets::DiscReader& disc, const std::vector<std::string>& extraNames,
                    WolfAssets::SoundData& out, std::string& error);

// Every sound effect by its JAISoundID, (group << 16) | index, named without the Z2SE_ prefix.
bool ReadSoundNames(WolfAssets::DiscReader& disc, std::map<uint32_t, std::string>& out, std::string& error);

} // namespace TpAudio
