#ifndef LIBBT_FX_H
#define LIBBT_FX_H

/*
 * The game's particle emitters (core2/1E93440, 1E8DFA0, 1E8EFC0), the fx overlays the player's moves
 * call and the player's dynamic lights (core2/1EA1DA0). Emitted particles queue for bt_take_particles.
 */
#include "port.h"

/* Sum of the lights reaching position: rgb 0..1 and the strongest intensity in [3]. */
void GetPlayerLightColor(const f32 position[3], f32 outColor[4]);

/* Queues a particle a port module set up itself, as the game's own draw code would show it. */
void EmitParticle(const BtParticle* particle);

/* Per player and step: the area hits swung last step clear and the sonar ring ages (attacks.c). */
void BeginPlayerHits(PlayerState* player, f32 deltaSeconds);
void ForgetPlayerHits(PlayerState* player);

#endif
