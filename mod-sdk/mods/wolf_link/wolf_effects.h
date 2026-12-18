// The wolf's TP effects (dalink effect.inc) rebuilt from OoT's own effect system, sized to the wolf.
#ifndef WOLF_EFFECTS_H
#define WOLF_EFFECTS_H

#include "functions.h"
#include "macros.h"
#include "variables.h"

typedef enum {
    WOLF_FOOT_RUN,
    WOLF_FOOT_SLIP,
    WOLF_FOOT_SMALL_LAND,
    WOLF_FOOT_LAND,
} WolfFootEffect;

void WolfEffects_SpawnFoot(PlayState* play, Actor* actor, const Vec3f* pos, WolfFootEffect effect, f32 scale);
void WolfEffects_SpawnStrongHit(PlayState* play, const Vec3f* pos, f32 scale);
void WolfEffects_SpawnWallRebound(PlayState* play, const Vec3f* pos);
void WolfEffects_SpawnLungeAura(PlayState* play, const Vec3f* neck, f32 scale);
void WolfEffects_SpawnLockDash(PlayState* play, const Vec3f* pos, f32 scale);
// The trail keeps one blur: a frame without a call to Extend cuts it.
void WolfEffects_ExtendTrail(PlayState* play, const Vec3f* from, const Vec3f* to);
void WolfEffects_CutTrail(void);
void WolfEffects_ForgetTrail(void);

#endif
