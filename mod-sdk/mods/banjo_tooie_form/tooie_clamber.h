#ifndef TOOIE_CLAMBER_H
#define TOOIE_CLAMBER_H

#include "tooie_host.h"

// Claw Clamber Boots climb any wall Banjo walks into: each one ahead of him becomes a libbt clamber path, onto the
// ledge at its top or, where there is none, up to where he hangs on.
void TooieClamber_Register(const SOHModApi* api);
// Turns the input's view to face the trail ahead, keeping where the stick points in the world.
void TooieClamber_FaceTrail(BtInput* input);
uint32_t TooieClamber_CountPathsDeclared(void);
bool TooieClamber_IsClimbing(void);
// Where Link faces, in degrees: up a wall Banjo's own yaw only turns him about the wall, so Link faces the wall itself.
float TooieClamber_FindLinkYaw(const BtPlayerState* state);

#endif
