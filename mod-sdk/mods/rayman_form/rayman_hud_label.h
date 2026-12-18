// Rayman's A-button labels as do-action textures in the game's language. OoT's own label where it has one; the
// others are set from glyphs cut out of the player's own do-action textures, so they share OoT's font.
#ifndef RAYMAN_HUD_LABEL_H
#define RAYMAN_HUD_LABEL_H

#include "rayman_hud.h"

// NULL for RAYMAN_ACTION_NOTHING and when the game's textures lack the glyphs.
const char* RaymanHudLabel_GetTexture(RaymanActionLabel label);

#endif
