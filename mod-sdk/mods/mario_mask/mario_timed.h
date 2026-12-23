#ifndef MARIO_TIMED_H
#define MARIO_TIMED_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"
#include "mario_render.h"

typedef enum MarioTimedPower {
    MARIO_TIMED_NONE,
    MARIO_TIMED_WING,
    MARIO_TIMED_METAL,
    MARIO_TIMED_VANISH,
    MARIO_TIMED_FIRE,
    MARIO_TIMED_ICE,
    MARIO_TIMED_GOLD,
    MARIO_TIMED_CLOUD,
    MARIO_TIMED_COUNT
} MarioTimedPower;

typedef enum MarioTimedPhase { MARIO_TIMED_READY, MARIO_TIMED_ACTIVE, MARIO_TIMED_COOLDOWN } MarioTimedPhase;

// One power at a time: putting one on takes off the other. Taken off early, it recharges in proportion to its use.
bool MarioTimed_Toggle(MarioTimedPower power);
void MarioTimed_TakeOff(void);
MarioTimedPower MarioTimed_GetActive(void);
// The caps bring SM64's cap music.
bool MarioTimed_HasMusic(void);
MarioTimedPhase MarioTimed_GetPhase(MarioTimedPower power);
// 1 when ready; drains while active and fills back while it recharges.
float MarioTimed_GetCharge(MarioTimedPower power);
int32_t MarioTimed_GetSecondsLeft(MarioTimedPower power);
// Runs in and out of Mario, so the powers recharge while Link plays.
void MarioTimed_Update(PlayState* play);
// The active flower's clothes; NULL for his own.
const MarioSuit* MarioTimed_GetSuit(void);

#endif
