#include "mario_throws.h"

#include <math.h>

#define FULL_TURN 6.28318531f
#define HALF_TURN 3.14159265f
#define STICK_EDGE 45.0f
#define STICK_BACK (-30)
#define TURN_NEEDED (FULL_TURN * 0.9f)
#define TURN_SHARE_LOST 0.04f
#define READY_FRAMES 10

static float sLastAngle;
static float sTurned;
static bool sWasAtEdge;
static int16_t sReadyFrames;

void MarioThrows_ReadStick(const Input* input) {
    const float x = input->cur.stick_x;
    const float y = input->cur.stick_y;

    sReadyFrames = MAX(sReadyFrames - 1, 0);
    if (hypotf(x, y) < STICK_EDGE) {
        sWasAtEdge = false;
        sTurned = 0.0f;
        return;
    }

    const float angle = atan2f(y, x);
    float step = sWasAtEdge ? angle - sLastAngle : 0.0f;

    if (step > HALF_TURN) {
        step -= FULL_TURN;
    } else if (step < -HALF_TURN) {
        step += FULL_TURN;
    }
    sWasAtEdge = true;
    sLastAngle = angle;
    // Steering slowly around a bend is no spin.
    sTurned = sTurned * (1.0f - TURN_SHARE_LOST) + step;
    if (fabsf(sTurned) >= TURN_NEEDED) {
        sTurned = 0.0f;
        sReadyFrames = READY_FRAMES;
    }
}

MarioThrow MarioThrows_Choose(const Input* input) {
    if (sReadyFrames > 0) {
        sReadyFrames = 0;
        return MARIO_THROW_SPIN;
    }
    if (!(input->cur.button & BTN_R)) {
        return MARIO_THROW_FORWARD;
    }
    return (input->cur.stick_y < STICK_BACK) ? MARIO_THROW_DOWN : MARIO_THROW_UP;
}

void MarioThrows_Reset(void) {
    sTurned = 0.0f;
    sWasAtEdge = false;
    sReadyFrames = 0;
}
