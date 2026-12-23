#ifndef MARIO_PUFFS_H
#define MARIO_PUFFS_H

#include "mario_host.h"

typedef enum MarioPuff {
    MARIO_PUFF_FIRE,
    MARIO_PUFF_ICE,
    MARIO_PUFF_GOLD,
    MARIO_PUFF_COIN,
    MARIO_PUFF_COUNT
} MarioPuff;

// Small short-lived bits, all local: what the thrown balls leave behind.
void MarioPuffs_Trail(MarioPuff kind, Vec3f position);
// Several thrown out from one point.
void MarioPuffs_Burst(MarioPuff kind, Vec3f position);
// The torches' flame at `position`, `size` across, in fire's or ice's colours.
void MarioPuffs_DrawFlame(PlayState* play, MarioPuff kind, Vec3f position, float size, int32_t frame);
void MarioPuffs_Update(void);
void MarioPuffs_Draw(PlayState* play);
void MarioPuffs_Reset(void);

#endif
