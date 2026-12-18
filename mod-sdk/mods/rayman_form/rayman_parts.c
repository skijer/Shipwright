#include "rayman_parts.h"

// Object 0 (the scarf) and the torso variants 1-3, 46, 47 ride on the torso; the hair (16, 17, 27-32, 49, 50)
// rides on the head.
RaymanPartGroup RaymanParts_GetGroup(int16_t object) {
    if (object >= 4 && object <= 9) {
        return RAYMAN_PART_RIGHT_HAND;
    }
    if (object >= 10 && object <= 15) {
        return RAYMAN_PART_LEFT_HAND;
    }
    if (object >= 18 && object <= 21) {
        return RAYMAN_PART_RIGHT_FOOT;
    }
    if (object >= 22 && object <= 25) {
        return RAYMAN_PART_LEFT_FOOT;
    }
    if ((object >= 16 && object <= 17) || (object >= 26 && object <= 45) || (object >= 48 && object <= 51)) {
        return RAYMAN_PART_HEAD;
    }
    return RAYMAN_PART_TORSO;
}

bool RaymanParts_IsFace(int16_t object) {
    return object == RAYMAN_FACE_NEUTRAL ||
           (object >= RAYMAN_FACE_EYES_CLOSED && object <= RAYMAN_FACE_SQUEEZED_SHUT && object != RAYMAN_NO_HAIR) ||
           object == RAYMAN_FACE_BURNT || object == RAYMAN_FACE_MOUTH_OPEN;
}

bool RaymanParts_IsAnchor(int16_t object) {
    switch (RaymanParts_GetGroup(object)) {
        case RAYMAN_PART_TORSO:
            return object != RAYMAN_SCARF && object >= 0;
        case RAYMAN_PART_HEAD:
            return RaymanParts_IsFace(object);
        default:
            return true;
    }
}
