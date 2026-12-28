// The randomizer items' 32x32 icons: blank textures shipped with the mod, painted from the player's Banjo-Tooie ROM.
#ifndef TOOIE_ITEM_ICONS_H
#define TOOIE_ITEM_ICONS_H

#include "tooie_host.h"

#define TOOIE_GLOWBO_MODEL 0x766
#define TOOIE_JIGGY_MODEL 0x610
#define TOOIE_JIGGY_SPRITE 0xBE6
#define TOOIE_ITEM_ICON_SIZE 32

// The "__OTR__" texture path of a sprite's icon (below zero: the Glowbo's or the Mumbo Token's), or NULL for a sprite
// without one.
const char* TooieItemIcons_GetPath(int32_t spriteId);
// Paints every icon once the ROM is in; trackers, textboxes and the save editor show them from then on.
void TooieItemIcons_PaintOnce(void);
// Paints one icon into a caller's TOOIE_ITEM_ICON_SIZE squared RGBA buffer, for what never is an item too.
bool TooieItemIcons_Paint(int32_t spriteId, uint8_t* outRgba);

#endif
