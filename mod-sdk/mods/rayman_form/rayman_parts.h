// What each entry of Rayman's objects table is: which body part, and which face or hand shape it shows.
// Read from his animations (rayman2-spike/tools/cut_face_survey.py) and front renders (out/cut/cut_heads.png).
#ifndef RAYMAN_PARTS_H
#define RAYMAN_PARTS_H

#include "rayman_host.h"

typedef enum RaymanPartGroup {
    RAYMAN_PART_TORSO,
    RAYMAN_PART_HEAD,
    RAYMAN_PART_RIGHT_HAND,
    RAYMAN_PART_LEFT_HAND,
    RAYMAN_PART_RIGHT_FOOT,
    RAYMAN_PART_LEFT_FOOT,
    RAYMAN_PART_GROUP_COUNT,
} RaymanPartGroup;

// Head objects: the faces Rayman 2 swaps in on the head channel.
typedef enum RaymanFace {
    RAYMAN_FACE_NEUTRAL = 26,
    RAYMAN_FACE_EYES_CLOSED = 33,
    RAYMAN_FACE_EYES_HALF = 34,
    RAYMAN_FACE_LOOK_ASIDE = 35,
    RAYMAN_FACE_LOOK_OTHER_SIDE = 40,
    RAYMAN_FACE_WIDE_EYES = 41,
    RAYMAN_FACE_SQUINT = 42,
    RAYMAN_FACE_SCREAM = 43,
    RAYMAN_FACE_LOOK_DOWN = 44,
    RAYMAN_FACE_SQUEEZED_SHUT = 45,
    RAYMAN_FACE_BURNT = 48,
    RAYMAN_FACE_MOUTH_OPEN = 51,
} RaymanFace;

#define RAYMAN_SCARF 0
// The empty hair object the helicopter leaves on a hair channel, inside the run of faces.
#define RAYMAN_NO_HAIR 39

// Hand objects: the right hand is 4-9, the left 10-15, in the same shapes.
#define RAYMAN_HAND_RELAXED_RIGHT 4
#define RAYMAN_HAND_FIST_RIGHT 8
#define RAYMAN_HAND_OPEN_RIGHT 9
#define RAYMAN_HAND_RELAXED_LEFT 10
#define RAYMAN_HAND_FIST_LEFT 14
#define RAYMAN_HAND_OPEN_LEFT 15

RaymanPartGroup RaymanParts_GetGroup(int16_t object);
bool RaymanParts_IsFace(int16_t object);
// The object a group is placed by: the torso, a face, a hand or a shoe, not the scarf or the hair riding on them.
bool RaymanParts_IsAnchor(int16_t object);

#endif
