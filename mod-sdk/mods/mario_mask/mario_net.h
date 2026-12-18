#ifndef MARIO_NET_H
#define MARIO_NET_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

// What a peer's Mario shows: his SM64 clip and frame, his caps and the particles he spawned since the last send.
typedef struct MarioNetPose {
    uint32_t capFlags;
    uint32_t particleFlags;
    int16_t animation;
    int16_t frame;
    uint8_t particleSerial;
    uint8_t padding[3];
} MarioNetPose;

void MarioNet_Register(const SOHModApi* api);
// Called every frame the local Mario is drawn; sends at most a few times a second, piling up the particles between.
void MarioNet_Publish(int16_t animation, int16_t frame, uint32_t capFlags, uint32_t particleFlags);
void MarioNet_Withdraw(void);
bool MarioNet_ReadPeer(Player* player, MarioNetPose* out);

#endif
