// The wolf's body details other modules read: where it looks, its body pitch, and its broken shackle.
#ifndef WOLF_BODY_H
#define WOLF_BODY_H

#include "wolf_internal.h"

// TP's mMidnaAtnPos: what the wolf looks at, in world space; false when it looks at nothing.
bool GetWolfLookTarget(Vec3f* out);
// TP's mMidnaProcNeckY: the head turn the wolf's own motion gives Midna when nothing is looked at.
s16 GetWolfProcNeckYaw(void);
// TP's shape_angle.x: the body's pitch along the slope, positive nose down.
s16 GetWolfBodyPitch(void);
// TP's mMidnaEyeMoveRateX: how far the wolf's eyes lean into a turn, for Midna's eyes to follow.
f32 GetWolfEyeMoveRateX(void);
// Assumes the wolf was just posed; draws wl_kusari's four links hanging from the left foreleg.
void DrawWolfChain(PlayState* play, Actor* wolf);

#endif
