#ifndef TOOIE_INPUT_H
#define TOOIE_INPUT_H

#include "tooie_host.h"

// The controller as the player pressed it this frame. Banjo's code reads this copy: the game's own input has his
// buttons taken out for everyone else (other mods, SoH's item enhancements, Link).
const Input* TooieInput_Read(void);
// Takes the copy and clears Banjo's buttons from the game's input. A script that writes the controller after the
// frame started calls it again.
void TooieInput_Capture(void);
void TooieInput_Register(const SOHModApi* api);

#endif
