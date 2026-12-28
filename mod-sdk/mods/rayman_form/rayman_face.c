#include "rayman_face.h"

#include <math.h>

#include "rayman_anim.h"
#include "rayman_link_skeleton.h"
#include "rayman_moves.h"

// Rayman 2's idle chain (states 0, 77, 78, 79): A13 at 23 fps, the blink A14 at 23, A13 at 30, A14 at 23, then over.
#define BLINK_ANIM 14
#define BLINK_CHAIN_LENGTH 4
#define SCREAM_SECONDS 0.6f
#define MOUTH_OPEN_SECONDS 0.15f
#define MOUTH_SHUT_SECONDS 0.1f
// Player_DrawImpl's eye and mouth textures, counted from 1 in the face joint.
#define LINK_EYES_HALF 2
#define LINK_EYES_CLOSED 3
#define LINK_EYES_LEFT 4
#define LINK_EYES_RIGHT 5
#define LINK_EYES_SHOCK 6
#define LINK_EYES_DOWN 7
#define LINK_EYES_SHUT 8
#define LINK_MOUTH_HALF 2
#define LINK_MOUTH_OPEN 3

typedef struct ChainLink {
    uint16_t anim;
    float framesPerSecond;
} ChainLink;

static const ChainLink kIdleChain[BLINK_CHAIN_LENGTH] = {
    { RAYMAN_ANIM_IDLE, 23.0f },
    { BLINK_ANIM, 23.0f },
    { RAYMAN_ANIM_IDLE, 30.0f },
    { BLINK_ANIM, 23.0f },
};

typedef struct FaceClock {
    float idleSeconds;
    float talkSeconds;
    float deadSeconds;
} FaceClock;

static FaceClock sClock;

static RaymanFace FindFace(const RaymanPose* pose) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        if (RaymanParts_IsFace(pose->objectIndex[channel])) {
            return (RaymanFace)pose->objectIndex[channel];
        }
    }
    return RAYMAN_FACE_NEUTRAL;
}

static float GetChainLinkSeconds(int32_t index) {
    return RaymanAnim_GetFrameCount(kIdleChain[index].anim) / kIdleChain[index].framesPerSecond;
}

static RaymanFace GetBlinkFace(void) {
    static RaymanPose sBlinkPose;
    float chainSeconds = 0.0f;

    for (int32_t index = 0; index < BLINK_CHAIN_LENGTH; index++) {
        chainSeconds += GetChainLinkSeconds(index);
    }
    if (chainSeconds <= 0.0f) {
        return RAYMAN_FACE_NEUTRAL;
    }

    float seconds = fmodf(sClock.idleSeconds, chainSeconds);

    for (int32_t index = 0; index < BLINK_CHAIN_LENGTH; index++) {
        const float linkSeconds = GetChainLinkSeconds(index);

        if (seconds >= linkSeconds) {
            seconds -= linkSeconds;
            continue;
        }
        if (kIdleChain[index].anim != BLINK_ANIM ||
            !RaymanAnim_EvaluatePose(BLINK_ANIM, seconds * kIdleChain[index].framesPerSecond, &sBlinkPose)) {
            return RAYMAN_FACE_NEUTRAL;
        }
        return FindFace(&sBlinkPose);
    }
    return RAYMAN_FACE_NEUTRAL;
}

static RaymanFace MapLinkEyes(int32_t eyes) {
    switch (eyes) {
        case LINK_EYES_HALF:
            return RAYMAN_FACE_EYES_HALF;
        case LINK_EYES_CLOSED:
            return RAYMAN_FACE_EYES_CLOSED;
        case LINK_EYES_LEFT:
            return RAYMAN_FACE_LOOK_ASIDE;
        case LINK_EYES_RIGHT:
            return RAYMAN_FACE_LOOK_OTHER_SIDE;
        case LINK_EYES_SHOCK:
            return RAYMAN_FACE_WIDE_EYES;
        case LINK_EYES_DOWN:
            return RAYMAN_FACE_LOOK_DOWN;
        case LINK_EYES_SHUT:
            return RAYMAN_FACE_SQUEEZED_SHUT;
        default:
            return RAYMAN_FACE_NEUTRAL;
    }
}

// Rayman's heads open the mouth only wide-eyed (the scream) or with eyes open, so an open mouth picks between them.
static bool GetLinkAnimFace(const Player* player, RaymanFace* face) {
    const uint16_t joint = RaymanLinkSkeleton_GetFace(player);
    const int32_t eyes = joint & 0xF;
    const int32_t mouth = (joint >> 4) & 0xF;

    if (mouth == LINK_MOUTH_HALF || mouth == LINK_MOUTH_OPEN) {
        *face = (eyes == LINK_EYES_SHOCK) ? RAYMAN_FACE_SCREAM : RAYMAN_FACE_MOUTH_OPEN;
        return true;
    }
    if (eyes == 0) {
        return false;
    }
    *face = MapLinkEyes(eyes);
    return true;
}

static bool IsTextPrinting(PlayState* play) {
    return play->msgCtx.msgMode == MSGMODE_TEXT_DISPLAYING;
}

static bool IsReadingSign(const Player* player) {
    return (player->stateFlags1 & PLAYER_STATE1_TALKING) && player->talkActor != NULL &&
           player->talkActor->id == ACTOR_EN_KANBAN;
}

static RaymanFace GetTalkingFace(void) {
    const float flap = fmodf(sClock.talkSeconds, MOUTH_OPEN_SECONDS + MOUTH_SHUT_SECONDS);

    return (flap < MOUTH_OPEN_SECONDS) ? RAYMAN_FACE_MOUTH_OPEN : RAYMAN_FACE_NEUTRAL;
}

static RaymanFace GetDyingFace(const Player* player) {
    RaymanFace face;

    if (sClock.deadSeconds < SCREAM_SECONDS) {
        return RAYMAN_FACE_SCREAM;
    }
    return GetLinkAnimFace(player, &face) ? face : RAYMAN_FACE_SQUEEZED_SHUT;
}

static RaymanFace ChooseFace(PlayState* play, Player* player) {
    RaymanFace face;

    if (player->stateFlags1 & PLAYER_STATE1_DEAD) {
        return GetDyingFace(player);
    }
    if (player->unk_862 != 0) {
        return RAYMAN_FACE_MOUTH_OPEN;
    }
    if (IsReadingSign(player)) {
        return RAYMAN_FACE_LOOK_DOWN;
    }
    if (IsTextPrinting(play)) {
        return GetTalkingFace();
    }
    if (GetLinkAnimFace(player, &face)) {
        return face;
    }
    return GetBlinkFace();
}

RaymanFace RaymanFace_Update(PlayState* play, Player* player) {
    const float delta = Rayman_GetDeltaSeconds();
    const RaymanFace face = ChooseFace(play, player);

    sClock.idleSeconds += delta;
    sClock.talkSeconds = IsTextPrinting(play) ? sClock.talkSeconds + delta : 0.0f;
    sClock.deadSeconds = (player->stateFlags1 & PLAYER_STATE1_DEAD) ? sClock.deadSeconds + delta : 0.0f;
    return face;
}

RaymanFace RaymanFace_ReadPeer(PlayState* play, Player* player) {
    return ChooseFace(play, player);
}
