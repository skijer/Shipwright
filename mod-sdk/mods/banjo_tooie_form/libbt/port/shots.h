#ifndef LIBBT_SHOTS_H
#define LIBBT_SHOTS_H

/*
 * The transformations' shots (shots.c) ride Kazooie's egg machinery (eggs.c): they share its ids, events,
 * blasts and world sweep, and show up in bt_get_eggs next to the eggs.
 */
#include "port.h"

u32 TakeEggId(void);
void QueueEggEvent(BtEggEventType type, u32 eggId, BtEggType eggType, const f32 position[3], f32 radius);
/* Moves to toward from until a sphere of radius there clears the static collision; true on a hit. */
bool SweepSphere(const f32 from[3], f32 to[3], f32 radius, f32 normal[3]);
void AddExplosion(BtEggType eggType, const f32 position[3], f32 maxRadius);
void ShakeCamera(f32 amount);
/* fxegg's sparkle, which fxsparkle shares: one sprite puff of the emitter kind at position. */
void EmitSparkle(f32 position[3], s32 kind, s32 spriteId, f32 scale);

void StepShots(f32 deltaSeconds);
u32 CopyShots(BtEgg* outShots, u32 capacity);
bool HitShot(u32 shotId);
void ClearShots(void);

#endif
