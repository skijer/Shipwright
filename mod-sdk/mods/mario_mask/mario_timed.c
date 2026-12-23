#include "mario_timed.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_sounds.h"

#define VIS_PER_SECOND 60.0f

typedef struct TimedKind {
    uint32_t capFlag;
    float seconds;
    float cooldownSeconds;
    MarioSuit suit;
} TimedKind;

typedef struct TimedState {
    MarioTimedPhase phase;
    float elapsed;
    float cooldown;
} TimedState;

static const TimedKind kKinds[MARIO_TIMED_COUNT] = {
    [MARIO_TIMED_WING] = { SM64_MARIO_WING_CAP, 30.0f, 30.0f },
    [MARIO_TIMED_METAL] = { SM64_MARIO_METAL_CAP, 60.0f, 180.0f },
    [MARIO_TIMED_VANISH] = { SM64_MARIO_VANISH_CAP, 30.0f, 15.0f },
    [MARIO_TIMED_FIRE] = { 0, 60.0f, 90.0f, { { 255, 246, 236 }, { 255, 246, 236 }, { 226, 16, 16 } } },
    [MARIO_TIMED_ICE] = { 0, 60.0f, 90.0f, { { 120, 205, 255 }, { 120, 205, 255 }, { 226, 16, 16 } } },
    [MARIO_TIMED_GOLD] = { SM64_MARIO_METAL_CAP, 60.0f, 90.0f },
    [MARIO_TIMED_CLOUD] = { 0, 60.0f, 90.0f, { { 250, 250, 255 }, { 226, 16, 16 }, { 250, 250, 255 } } },
};

static TimedState sStates[MARIO_TIMED_COUNT];
static MarioTimedPower sActive = MARIO_TIMED_NONE;

static void PutOn(MarioTimedPower power) {
    const TimedKind* kind = &kKinds[power];

    sActive = power;
    sStates[power] = (TimedState){ MARIO_TIMED_ACTIVE, 0.0f, 0.0f };
    if (kind->capFlag != 0) {
        MarioBody_PutOnCap(kind->capFlag, (uint16_t)(kind->seconds * SM64_TICKS_PER_SECOND));
        return;
    }
    MARIO_PLAY_SM64(MARIO_SOUND_POWER_UP);
}

void MarioTimed_TakeOff(void) {
    if (sActive == MARIO_TIMED_NONE) {
        return;
    }

    const TimedKind* kind = &kKinds[sActive];
    TimedState* state = &sStates[sActive];

    if (kind->capFlag != 0) {
        MarioBody_TakeOffCap();
    }
    state->cooldown = fminf(state->elapsed / kind->seconds, 1.0f) * kind->cooldownSeconds;
    state->phase = MARIO_TIMED_COOLDOWN;
    state->elapsed = 0.0f;
    sActive = MARIO_TIMED_NONE;
}

bool MarioTimed_Toggle(MarioTimedPower power) {
    if (!MarioBody_IsDriven()) {
        return false;
    }
    if (sActive == power) {
        MarioTimed_TakeOff();
        return true;
    }
    if (sStates[power].phase == MARIO_TIMED_COOLDOWN) {
        MARIO_PLAY_SM64(MARIO_SOUND_BUZZ);
        return false;
    }
    MarioTimed_TakeOff();
    PutOn(power);
    return true;
}

MarioTimedPower MarioTimed_GetActive(void) {
    return sActive;
}

bool MarioTimed_HasMusic(void) {
    return kKinds[sActive].capFlag != 0;
}

MarioTimedPhase MarioTimed_GetPhase(MarioTimedPower power) {
    return sStates[power].phase;
}

float MarioTimed_GetCharge(MarioTimedPower power) {
    const TimedState* state = &sStates[power];

    switch (state->phase) {
        case MARIO_TIMED_ACTIVE:
            return fmaxf(1.0f - state->elapsed / kKinds[power].seconds, 0.0f);
        case MARIO_TIMED_COOLDOWN:
            return fminf(state->elapsed / fmaxf(state->cooldown, 0.01f), 1.0f);
        default:
            return 1.0f;
    }
}

int32_t MarioTimed_GetSecondsLeft(MarioTimedPower power) {
    const TimedState* state = &sStates[power];

    switch (state->phase) {
        case MARIO_TIMED_ACTIVE:
            return (int32_t)ceilf(kKinds[power].seconds - state->elapsed);
        case MARIO_TIMED_COOLDOWN:
            return (int32_t)ceilf(state->cooldown - state->elapsed);
        default:
            return 0;
    }
}

void MarioTimed_Update(PlayState* play) {
    if (play == NULL || play->pauseCtx.state != 0) {
        return;
    }

    const float seconds = ((R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3) / VIS_PER_SECOND;

    for (int32_t power = MARIO_TIMED_NONE + 1; power < MARIO_TIMED_COUNT; power++) {
        TimedState* state = &sStates[power];

        state->elapsed += seconds;
        if (state->phase == MARIO_TIMED_ACTIVE && state->elapsed >= kKinds[power].seconds) {
            MarioTimed_TakeOff();
        } else if (state->phase == MARIO_TIMED_COOLDOWN && state->elapsed >= state->cooldown) {
            state->phase = MARIO_TIMED_READY;
        }
    }
}

const MarioSuit* MarioTimed_GetSuit(void) {
    return (sActive >= MARIO_TIMED_FIRE) ? &kKinds[sActive].suit : NULL;
}
