// Banjo Story Mode's eggs: what a blue egg adds to a seed's when the bow, boomerang or hookshot it stands for is owned.
#ifndef TOOIE_STORY_EGGS_H
#define TOOIE_STORY_EGGS_H

#include "tooie_host.h"

// Opens what a seed opens and what an arrow opens; a damage table reads the higher flag, the arrow.
#define TOOIE_BLUE_EGG_DAMAGE (DMG_SLINGSHOT | DMG_ARROW_NORMAL)

// The damage flags of a blue egg on its way from one point to the other this frame.
uint32_t TooieStoryEggs_FindDamage(PlayState* play, Vec3f from, Vec3f to);
// The egg passed through a lit torch, which sets an arrow alight; it stays burning once it has left the flame.
bool TooieStoryEggs_IsInFlame(PlayState* play, Vec3f from, Vec3f to);
// Takes along the first token or pickup on the egg's way, as the boomerang does; true when the egg is spent on it.
bool TooieStoryEggs_Fetch(PlayState* play, Vec3f from, Vec3f to);
void TooieStoryEggs_Register(const SOHModApi* api);

void TooieStoryEggs_PayForEgg(BtEggType egg);

#endif
