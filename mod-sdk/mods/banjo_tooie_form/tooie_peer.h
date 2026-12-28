// The Banjos of the other players in the network room, replayed from the looks they send.
#ifndef TOOIE_PEER_H
#define TOOIE_PEER_H

#include "tooie_host.h"

// Draws the peer's Banjo on his Link; he idles until his first look arrives.
void TooiePeer_Draw(PlayState* play, const Player* player);

#endif
