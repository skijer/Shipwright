// Builds Midna's lock-on dome, s_ball_yami from AlAnm.arc: the model, a bind-pose clip and its BRK/BTK material tracks.
#pragma once

#include "rarc.h"
#include "wolf_assets.h"

#include <string>
#include <vector>

namespace DomeModel {

struct Dome {
    WolfAssets::Model model;
    // One single-frame bind pose: the dome never moves its joint, only its materials.
    std::vector<WolfAssets::Clip> clips;
    WolfAssets::MaterialAnimations materialAnimations;
};

struct Sources {
    const std::vector<Rarc::File>& alAnmFiles;
    // res/Particle/common-r.jpc: its bind, then its sense textures follow the dome's own.
    const std::vector<uint8_t>& particles;
    // Always.arc's moya.bti, the scent puff, last.
    const std::vector<uint8_t>& scentTexture;
};

bool Read(const Sources& sources, Dome& out, std::string& error);

} // namespace DomeModel
