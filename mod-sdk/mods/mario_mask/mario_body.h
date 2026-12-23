#ifndef MARIO_BODY_H
#define MARIO_BODY_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

struct SM64MarioState;

void MarioBody_Register(const SOHModApi* api);
void MarioBody_Enter(PlayState* play, Player* player);
void MarioBody_Exit(PlayState* play, Player* player);
void MarioBody_Update(PlayState* play, Player* player);
void MarioBody_Draw(PlayState* play, Player* player);
// SM64's cap pickup: `ticks` at its 30 Hz, with the cap music.
void MarioBody_PutOnCap(uint32_t capFlag, uint16_t ticks);
void MarioBody_TakeOffCap(void);
// The metal cap or the golden flower: nothing hurts him, and he hurts what he runs into.
bool MarioBody_IsMetal(void);
void MarioBody_SetFacing(int16_t yaw);
void MarioBody_SetForwardSpeed(float speed);
// False while the game drives Link and Mario only stands in for him.
bool MarioBody_IsDriven(void);
bool MarioBody_IsAirborne(void);
// The SM64 action, for items that take Mario over.
uint32_t MarioBody_GetAction(void);
void MarioBody_SetAction(uint32_t action);
void MarioBody_WearCap(bool isWorn);
// Knocked the way `yaw` points, by SM64 segments of damage; it costs him nothing by itself.
void MarioBody_Knock(int16_t yaw, int32_t strength);
// Sent flying the way `yaw` points, at speeds in SM64 units per tick.
void MarioBody_Throw(int16_t yaw, float speed, float rise);
void MarioBody_CatchFire(void);
// What SM64 alone would take from him, four per segment: long falls.
int32_t MarioBody_TakeOwnDamage(void);
const struct SM64MarioState* MarioBody_GetState(void);
// In SM64 units per tick.
void MarioBody_SetVelocity(Vec3f velocity);
// His head joint as he is shown, in game units: x up, y ahead. False without a Mario.
bool MarioBody_GetHead(MtxF* outHead);
// Between his hands as he swims holding something, and the way his body points.
bool MarioBody_GetHeldBelow(Vec3f* outPosition, int16_t* outPitch, int16_t* outYaw);
// What is strapped to his back moves with his torso: the space of a Mario standing at the origin, facing +z.
bool MarioBody_GetBack(MtxF* outBack);
// SM64's bounce off the top of an enemy; false when Mario does not land on it.
bool MarioBody_BounceOn(Vec3f position, float height);
// A small Mario for get-item models, looping SM64 `animation` with `capFlags` at the current matrix.
void MarioBody_DrawFigure(PlayState* play, int32_t animation, uint32_t capFlags);

#endif
