#ifndef WOLF_POE_KINDS_H
#define WOLF_POE_KINDS_H

// Each game's Poes, as TP's wolf states reach into them: wolf_poe_oot.c for OoT's, wolf_poe_mm.c for MM's.
#include "wolf_poe.h"

SkelAnime* GetPoeSkelAnime(Actor* poe);
AnimationHeader* GetPoeDamagedAnim(Actor* poe);
ColliderCylinder* GetPoeCollider(Actor* poe);
// TP's revive refills the Poe to its spawn health.
u8 GetPoeSpawnHealth(const Actor* poe);
s32 GetPoeBiteDamage(const Actor* poe);
// Runs the Poe's own lethal-hit branch, the blow aimed from the attacker.
void StrikePoeDead(PlayState* play, Actor* poe, Actor* attacker);
// The Poe's own hit branches that take no damage.
bool IsPoeHitShrugged(Actor* poe, const ColliderCylinder* collider);

#endif
