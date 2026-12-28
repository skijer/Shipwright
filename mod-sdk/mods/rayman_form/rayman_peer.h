// The Raymans of the other players in the network room, replayed from the animations they send.
#ifndef RAYMAN_PEER_H
#define RAYMAN_PEER_H

#include "rayman_host.h"

// Draws the peer's Rayman on his Link, riding on Link's limbs until his first animation arrives.
void RaymanPeer_Draw(PlayState* play, Player* player);

#endif
