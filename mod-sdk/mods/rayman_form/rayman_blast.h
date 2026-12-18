// Rayman 2 explosions as real OoT bomb blasts, so bombable walls, boulders, flowers and enemies react to them.
#ifndef RAYMAN_BLAST_H
#define RAYMAN_BLAST_H

#include "rayman_host.h"

// The blast sphere every Rayman 2 explosion uses until one is measured: the shell's (shell_riding.md).
#define RAYMAN_BLAST_METRES 4.0f

void RaymanBlast_Register(const SOHModApi* api);
// A bomb that blows up at once at `at`, silent under Rayman 2's own explosion sound and harmless to Rayman.
void RaymanBlast_Spawn(PlayState* play, Vec3f at);
// An enemy hit of `damage` OoT health units on Rayman, from a cylinder `radiusMetres` wide around `at`.
void RaymanBlast_Strike(PlayState* play, ColliderCylinder* strike, Vec3f at, float radiusMetres, uint8_t damage);
// The strike cylinder's template: an enemy-type toucher that hits anything.
ColliderCylinderInit* RaymanBlast_GetStrikeInit(void);

#endif
