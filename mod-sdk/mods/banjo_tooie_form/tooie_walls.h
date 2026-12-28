#ifndef TOOIE_WALLS_H
#define TOOIE_WALLS_H

#include "tooie_host.h"

// OoT's ladder and vine walls, as both Claw Clamber Boots trails and Banjo-Tooie's own climbing read them.
#define TOOIE_CLIMBABLE_WALL_FLAGS (WALL_FLAG_LADDER | WALL_FLAG_CLIMBABLE)

Vec3f TooieWalls_Offset(Vec3f origin, Vec3f direction, float distance);
// The wall poly the line from `from` to `to` meets first, when Link could climb it; its normal is horizontal.
bool TooieWalls_FindClimbable(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, Vec3f* outNormal);
// Any steep wall poly the line meets first (Claw Clamber Boots climb everything), but crawlspace holes and push
// blocks, which stay the game's.
bool TooieWalls_FindClamberable(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, Vec3f* outNormal);
// Highest point straight up the climbable wall from `hit` while it stays climbable.
Vec3f TooieWalls_FindTopEdge(PlayState* play, Vec3f hit, Vec3f normal);
// Lowest point straight down the climbable wall from `hit` while it stays climbable.
Vec3f TooieWalls_FindBottomEdge(PlayState* play, Vec3f hit, Vec3f normal);
// The floor just behind a wall's top edge and the point at edge height above it; false when the wall has no ledge.
bool TooieWalls_FindLedgeTop(PlayState* play, Vec3f topEdge, Vec3f normal, Vec3f* outOver, Vec3f* outLedge);
// As TooieWalls_FindLedgeTop, for walls the game never meant to be climbed: the way over the edge is clear, the floor
// is no void or exit, and Banjo has room to stand on it.
bool TooieWalls_FindSafeLedgeTop(PlayState* play, Vec3f topEdge, Vec3f normal, Vec3f* outOver, Vec3f* outLedge);

#endif
