// Builds Midna as she rides the wolf: md.bmd with her mask, hands and hair hands attached, her clips and face
// animations.
#pragma once

#include "rarc.h"
#include "wolf_assets.h"

#include <string>
#include <vector>

namespace MidnaModel {

struct Archives {
    const std::vector<Rarc::File>& wmdlFiles;
    const std::vector<Rarc::File>& alAnmFiles;
};

struct Midna {
    WolfAssets::Model model;
    std::vector<WolfAssets::Clip> clips;
    // Clips and texture animations that could not be read, with the reason.
    std::vector<std::string> skippedClips;
};

bool Read(const Archives& archives, Midna& out, std::string& error);

} // namespace MidnaModel
