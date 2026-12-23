#ifndef MARIO_THROWS_H
#define MARIO_THROWS_H

#include "mario_cappy.h"

// Called every frame Mario moves: a turn of the stick leaves a spin throw ready for a moment.
void MarioThrows_ReadStick(const Input* input);
// Which throw the cap button makes now. Odyssey's shakes become R with the stick.
MarioThrow MarioThrows_Choose(const Input* input);
void MarioThrows_Reset(void);

#endif
