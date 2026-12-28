#include "tooie_face.h"

#include <math.h>

#include "tooie_link_skeleton.h"

// Banjo-Kazooie's own blink (baeyes.c): the lids fall and rise in this long each, at a wait picked anew each time.
#define LID_SECONDS 0.09f
#define BLINK_WAIT_MIN 1.5f
#define BLINK_WAIT_RANGE 3.5f
#define GLANCE_EASE 0.35f
#define FACE_NIBBLE 0xF
#define BS_SNOOZE_IDLE 0x16F
#define BS_SNOOZE_CRAWL 0x170

// Player_DrawImpl's eye and mouth textures.
enum { LINK_EYES_COUNT = 8, LINK_MOUTH_COUNT = 4 };

typedef struct EyeLook {
    float lidClosedness;
    float glanceYaw;
    float glancePitch;
} EyeLook;

typedef struct FaceClock {
    float untilBlink;
    TooieFacePose shown;
} FaceClock;

// Open, half, closed, looking to the viewer's left, to his right, shocked, looking down, squeezed shut.
static const EyeLook kEyeLooks[LINK_EYES_COUNT] = {
    { 0.0f, 0.0f, 0.0f },  { 0.55f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f },  { 0.0f, -14.0f, 0.0f },
    { 0.0f, 14.0f, 0.0f }, { 0.0f, 0.0f, -6.0f }, { 0.4f, 0.0f, 10.0f }, { 1.0f, 0.0f, 0.0f },
};
static const float kJawPitches[LINK_MOUTH_COUNT] = { 0.0f, 12.0f, 30.0f, 8.0f };
// Player_DrawImpl's sEyeMouthIndexes: the textures of each blink or face the player actor counts through.
static const uint8_t kOwnFaces[][2] = {
    { 0, 0 }, { 1, 0 }, { 2, 0 }, { 0, 0 }, { 1, 0 }, { 2, 0 }, { 4, 0 }, { 5, 1 },
    { 7, 2 }, { 0, 2 }, { 3, 0 }, { 4, 0 }, { 2, 2 }, { 1, 1 }, { 0, 2 }, { 0, 0 },
};

static FaceClock sClock;

static void Ease(float* value, float target) {
    *value += (target - *value) * GLANCE_EASE;
}

TooieFacePose TooieFace_FollowLink(const Player* player, BtBanjo* banjo) {
    const uint16_t joint = TooieLinkSkeleton_GetFace(player);
    const uint8_t* own = kOwnFaces[player->actor.shape.face & FACE_NIBBLE];
    const int32_t animatedEyes = joint & FACE_NIBBLE;
    const int32_t animatedMouth = (joint >> 4) & FACE_NIBBLE;
    const int32_t eyes = (animatedEyes > 0) ? animatedEyes - 1 : own[0];
    const int32_t mouth = (animatedMouth > 0) ? animatedMouth - 1 : own[1];
    const EyeLook* look = &kEyeLooks[MIN(eyes, LINK_EYES_COUNT - 1)];

    bt_banjo_set_eyelids(banjo, look->lidClosedness, look->lidClosedness);
    Ease(&sClock.shown.glanceYaw, look->glanceYaw);
    Ease(&sClock.shown.glancePitch, look->glancePitch);
    sClock.shown.jawPitch = kJawPitches[MIN(mouth, LINK_MOUTH_COUNT - 1)];
    return sClock.shown;
}

// bsbansnooze's idle and crawling states: Banjo sleeps in his Snooze Pack.
static bool IsAsleep(const BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    return state.stateId == BS_SNOOZE_IDLE || state.stateId == BS_SNOOZE_CRAWL;
}

void TooieFace_Blink(BtBanjo* banjo) {
    const float delta = Tooie_GetDeltaSeconds();
    float closedness = 0.0f;

    sClock.untilBlink -= delta;
    if (sClock.untilBlink <= 0.0f) {
        const float phase = -sClock.untilBlink / LID_SECONDS;

        closedness = CLAMP(1.5f - fabsf(phase - 1.0f), 0.0f, 1.0f);
        if (phase > 2.5f) {
            sClock.untilBlink = BLINK_WAIT_MIN + Rand_ZeroOne() * BLINK_WAIT_RANGE;
            closedness = 0.0f;
        }
    }
    if (IsAsleep(banjo)) {
        closedness = 1.0f;
    }
    bt_banjo_set_eyelids(banjo, closedness, closedness);
}
