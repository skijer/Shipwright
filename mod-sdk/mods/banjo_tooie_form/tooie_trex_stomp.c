#include "tooie_trex_stomp.h"

#include <math.h>

#define TRANSFORM_DADDY_TREX 0x13
// A footfall's spheres stay out this many frames, so a boulder the foot comes down beside is still struck.
#define STOMP_FRAMES 2
#define POUND_AHEAD 18.0f
#define POUND_RISE 10.0f
#define POUND_RADIUS 34.0f
#define STUN_RADIUS 110.0f

// The walk cycle sets a foot down at its start and halfway through.
#define SECOND_FOOTFALL 0.5f
#define MIN_STOMP_SPEED 20.0f

static int32_t sStompFrames;
static float sLastProgress;
static bool sWasGrounded;

static bool HasCrossed(float from, float to, float mark) {
    return from < mark && to >= mark;
}

static bool IsFootfall(const BtPlayerState* state) {
    const float speed = sqrtf(state->velocity[0] * state->velocity[0] + state->velocity[2] * state->velocity[2]);
    const bool isLanding = state->isGrounded && !sWasGrounded;
    const bool isStepping = state->isGrounded && speed * TOOIE_GAME_UNITS_PER_BT_UNIT > MIN_STOMP_SPEED &&
                            (HasCrossed(sLastProgress, state->animationProgress, SECOND_FOOTFALL) ||
                             state->animationProgress < sLastProgress);

    return isLanding || isStepping;
}

void TooieTrexStomp_Follow(const BtPlayerState* state) {
    const bool isFootfall = state->transformation == TRANSFORM_DADDY_TREX && IsFootfall(state);

    sLastProgress = state->animationProgress;
    sWasGrounded = state->isGrounded;
    if (isFootfall) {
        sStompFrames = STOMP_FRAMES;
    }
}

static BtHitSphere MakeSphere(const BtPlayerState* state, int32_t hitType, float ahead, float rise, float radius) {
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    BtHitSphere sphere = { hitType };

    sphere.position[0] = state->position[0] + sinf(yaw) * ahead * TOOIE_BT_UNITS_PER_GAME_UNIT;
    sphere.position[1] = state->position[1] + rise * TOOIE_BT_UNITS_PER_GAME_UNIT;
    sphere.position[2] = state->position[2] + cosf(yaw) * ahead * TOOIE_BT_UNITS_PER_GAME_UNIT;
    sphere.radius = radius * TOOIE_BT_UNITS_PER_GAME_UNIT;
    return sphere;
}

// Bill Drill's hit is the Megaton Hammer's and the roar's a Deku Nut's flash (tooie_attacks.c).
uint32_t TooieTrexStomp_AppendHitSpheres(const BtPlayerState* state, BtHitSphere* spheres, uint32_t capacity) {
    if (sStompFrames <= 0 || state->transformation != TRANSFORM_DADDY_TREX || capacity < 2) {
        sStompFrames = 0;
        return 0;
    }
    sStompFrames--;
    spheres[0] = MakeSphere(state, BT_HIT_BILL_DRILL, POUND_AHEAD, POUND_RISE, POUND_RADIUS);
    spheres[1] = MakeSphere(state, BT_HIT_ROAR, 0.0f, POUND_RISE, STUN_RADIUS);
    return 2;
}
