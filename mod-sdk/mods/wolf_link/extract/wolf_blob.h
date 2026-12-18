// Packs the extracted wolf into the blob wolf_link.c reads; WOLF_BLOB_* in wolf_blob_layout.h is the layout.
#pragma once

#include "wolf_assets.h"

#include <cstdint>
#include <vector>

namespace WolfBlob {

struct Contents {
    const WolfAssets::Model* model;
    const std::vector<WolfAssets::Clip>* clips;
    const WolfAssets::SoundData* sounds;
    // Null when the model's materials do not animate.
    const WolfAssets::MaterialAnimations* materialAnimations;
};

std::vector<uint8_t> Build(const Contents& contents);

// The blob as a Ship resource: the header an archive entry needs, then the blob.
std::vector<uint8_t> WrapAsResource(const std::vector<uint8_t>& blob);

} // namespace WolfBlob
