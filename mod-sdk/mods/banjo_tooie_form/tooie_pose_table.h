#ifndef TOOIE_POSE_TABLE_H
#define TOOIE_POSE_TABLE_H

#include <stdint.h>

// Banjo-Tooie animation asset ids (asset type 6) of the pair's skeleton, named by what Banjo does in them.
enum TooieAnimationId {
    TOOIE_ANIM_CROUCH_ENTER = 0x01,
    TOOIE_ANIM_WALK_CREEP = 0x02,
    TOOIE_ANIM_WALK = 0x03,
    TOOIE_ANIM_CLIMB_MOVE = 0x0A,
    TOOIE_ANIM_RUN = 0x0C,
    TOOIE_ANIM_JIG_JIGGY = 0x2E,
    TOOIE_ANIM_SWIM_MOVE = 0x39,
    TOOIE_ANIM_LEDGE_CLIMB = 0x56,
    TOOIE_ANIM_SWIM_IDLE = 0x57,
    TOOIE_ANIM_STAND_IDLE = 0x6F,
    TOOIE_ANIM_KAZOOIE_PECK = 0x95,
    TOOIE_ANIM_CLIMB_IDLE = 0xB1,
    TOOIE_ANIM_CROUCH_IDLE = 0x10C,
};

typedef enum TooiePosePlayback {
    // Banjo's clip stretched over Link's, frame for frame.
    TOOIE_POSE_FOLLOW_LINK,
    TOOIE_POSE_LOOP,
    // Advanced by the distance Link covers.
    TOOIE_POSE_STRIDE,
} TooiePosePlayback;

// Where Link is in playing the ocarina: the concert (tooie_concert.c) takes these frames over when it can.
typedef enum TooieConcertCue {
    TOOIE_CONCERT_NONE,
    TOOIE_CONCERT_START,
    TOOIE_CONCERT_PLAY,
    TOOIE_CONCERT_END,
} TooieConcertCue;

typedef struct TooiePose {
    const char* linkAnimation;
    uint16_t tooieAnimation;
    uint8_t playback;
    // A window of Banjo's clip in percent of its length; 0 to 100 plays all of it.
    uint8_t firstPercent;
    uint8_t lastPercent;
    // Link's frames the entry covers, so one Link clip can map to several of Banjo's; 0 to 0 covers all of them.
    int16_t linkFirstFrame;
    int16_t linkLastFrame;
    uint8_t concertCue;
} TooiePose;

// `linkAnimation` is the name after "gPlayerAnim_"; NULL when Banjo has no pose for that frame of it.
const TooiePose* TooiePoseTable_Find(const char* linkAnimation, float linkFrame);

#endif
