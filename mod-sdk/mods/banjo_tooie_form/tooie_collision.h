#ifndef TOOIE_COLLISION_H
#define TOOIE_COLLISION_H

#include "tooie_host.h"

// Hands libbt the scene, moving platforms, water and the props that block Link around Banjo's feet at `center`.
void TooieCollision_Update(PlayState* play, Vec3f center);
// Cylinders of the props that block Link, read once the frame's collision checks are all registered.
void TooieCollision_CaptureActorColliders(PlayState* play);
void TooieCollision_ClearActorColliders(void);
uint32_t TooieCollision_CountTriangles(void);
// Adult Zora's Fountain, ringed by icebergs, is OoT's Freezeezy Peak: only Banjo-Kazooie's walrus swims it unharmed.
bool TooieCollision_IsIcyWaterScene(PlayState* play);

#endif
