// Link's display lists for a hand holding an item (bow, slingshot, ocarina, hookshot, hammer, boomerang, and the
// first-person bow and slingshot arms) draw his hand and the item as one; this copies one without his hand.
#ifndef RAYMAN_HELD_ITEM_MESH_H
#define RAYMAN_HELD_ITEM_MESH_H

#include "rayman_host.h"

// `handList` as Player_Draw's limb callbacks hold it: an asset path or a display list. The copy lasts this frame.
Gfx* RaymanHeldItemMesh_RemoveLinkHand(PlayState* play, Gfx* handList);

#endif
