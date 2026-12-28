// What the retarget's paws do beyond copying Link's arms: hold what his hands hold, raise what he got, drink.
#ifndef TOOIE_RETARGET_HANDS_H
#define TOOIE_RETARGET_HANDS_H

#include "tooie_retarget_solve.h"

// Game units to stand back from what Link's hands work, eased; call it once a frame.
float TooieHands_GetStandoff(const Player* player);
// Assumes the body already stands where it will.
void TooieHands_Solve(TooieSolve* solve, const Player* player);

#endif
