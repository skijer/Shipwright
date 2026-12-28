#ifndef TOOIE_TERMITE_CLIMB_H
#define TOOIE_TERMITE_CLIMB_H

#include "tooie_host.h"

// Banjo-Kazooie's termite walks up slopes too steep for the pair; in Hyrule A at any wall climbs it, with the Claw
// Clamber Boots' checks: the wall must end on a safe floor, and the termite steps onto it at the top.
void TooieTermiteClimb_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input);
// Lays the drawn termite against the wall it climbs.
void TooieTermiteClimb_ShapeMesh(BtMesh* mesh);
// A new scene (or a void out) freed the foothold with its other actors.
void TooieTermiteClimb_ForgetScene(void);
bool TooieTermiteClimb_IsClimbing(void);
uint32_t TooieTermiteClimb_CountClimbs(void);

#endif
