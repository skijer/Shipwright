#ifndef MARIO_PARTICLES_H
#define MARIO_PARTICLES_H

#include <stdint.h>

#include "mario_host.h"

#define SM64_PARTICLE_SPARKLES (1u << 3)

// SM64's particles of Mario (dust, ground pound stars, punch triangles, sparkles, flames, splashes, bubbles), drawn
// with the textures and meshes of the user's SM64 ROM by an actor of their own.
void MarioParticles_Register(const SOHModApi* api);
// Spawns what SM64 spawns for `particleFlags` (its PARTICLE_* bits) around a Mario standing at `origin`.
void MarioParticles_Emit(PlayState* play, const void* owner, Vec3f origin, int16_t yaw, uint32_t particleFlags);
// What Bowser's key and the Grand Star shed as they fly: call it every frame `origin` moves.
void MarioParticles_ShedTwinkles(const void* owner, Vec3f origin);
// Where `owner` stands this frame: his flames and bubbles follow him.
void MarioParticles_Follow(const void* owner, Vec3f origin, int16_t yaw);
// Spawns the particle actor in the current scene when particles are waiting for it.
void MarioParticles_EnsureActor(PlayState* play);

#endif
