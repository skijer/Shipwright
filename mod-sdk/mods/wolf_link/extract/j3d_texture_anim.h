// Samples J3D texture animations (BTP patterns, BTK matrices) and the JAudio sound data embedded in BCK files.
#pragma once

#include "wolf_assets.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace J3dTextureAnim {

// Raw or Yaz0. Tracks naming a material the model lacks are dropped; a file left with none is not an error.
bool Read(std::span<const uint8_t> file, const std::string& name, const WolfAssets::Model& model,
          WolfAssets::TextureAnimation& out, std::string& error);

// soundNames: JAISoundID ((group << 16) | index) -> name without Z2SE_. Unknown sounds are skipped.
void ReadClipSounds(std::span<const uint8_t> bck, const std::map<uint32_t, std::string>& soundNames,
                    std::vector<WolfAssets::ClipSound>& out);

} // namespace J3dTextureAnim
