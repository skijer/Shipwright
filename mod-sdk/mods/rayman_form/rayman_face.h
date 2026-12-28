// Rayman 2's faces on Rayman while the game drives Link: his idle blink, a moving mouth while a textbox prints, a
// grin over a new item, a scream as he dies, and whatever face Link's own animation asks for.
#ifndef RAYMAN_FACE_H
#define RAYMAN_FACE_H

#include "rayman_parts.h"

// Advances the face's timers by one frame; call once a frame.
RaymanFace RaymanFace_Update(PlayState* play, Player* player);
// The face of another player in the network room, on the same clock without moving it on.
RaymanFace RaymanFace_ReadPeer(PlayState* play, Player* player);

#endif
