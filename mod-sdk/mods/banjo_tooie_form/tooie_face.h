// The form's eyelids and mouth: Link's face while Banjo plays Link's animation, his own blinking the rest of the time.
#ifndef TOOIE_FACE_H
#define TOOIE_FACE_H

#include "tooie_host.h"

typedef struct TooieFacePose {
    // Degrees the jaw hangs open.
    float jawPitch;
    // Degrees the head turns to where Link's eyes look: Banjo's pupils are painted on.
    float glanceYaw;
    float glancePitch;
} TooieFacePose;

// Shuts the lids as far as Link's eyes are and gives the turns the retarget applies.
TooieFacePose TooieFace_FollowLink(const Player* player, BtBanjo* banjo);
void TooieFace_Blink(BtBanjo* banjo);

#endif
