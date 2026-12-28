// What a peer's Rayman shows, sent a few times a second over the network room.
#ifndef RAYMAN_NET_H
#define RAYMAN_NET_H

#include "rayman_host.h"

typedef struct RaymanNetAnim {
    float frame;
    float framesPerTick;
    uint16_t anim;
    uint8_t loops;
    // His parts ride on Link's limbs instead of playing the animation.
    uint8_t followsLink;
    uint8_t hasGoldenGloves;
    uint8_t padding[3];
} RaymanNetAnim;

void RaymanNet_Register(const SOHModApi* api);
// Call every frame the local Rayman is drawn; a new animation goes out as soon as the host's rate allows.
void RaymanNet_Publish(const RaymanNetAnim* shown);
void RaymanNet_Withdraw(void);
bool RaymanNet_ReadPeer(const Player* player, RaymanNetAnim* outShown);
// The player's colour in the network room; false outside of one.
bool RaymanNet_GetPlayerColor(const Player* player, Color_RGB8* outColor);

#endif
