#ifndef TOOIE_EGGS_H
#define TOOIE_EGGS_H

#include "tooie_host.h"

// libbt's eggs and their blasts in the game: an actor each that hurts what it touches and draws the egg's sprite.
void TooieEggs_Register(const SOHModApi* api);
// Once per frame after the players stepped: reports last frame's hits, then steps and places every egg.
void TooieEggs_Update(PlayState* play);
void TooieEggs_Clear(void);
// A blast of the form's own (the detonator) at `position` (Banjo-Tooie units): explosive to what is within radius.
void TooieEggs_Detonate(PlayState* play, const float position[3], float radius);
bool TooieEggs_FindDodongoMouth(PlayState* play, Vec3f* outMouth);
void TooieEggs_DetonateInMouth(PlayState* play, Vec3f mouth);
uint32_t TooieEggs_CountFired(void);
uint32_t TooieEggs_CountEvents(BtEggEventType type, BtEggType eggType);
uint32_t TooieEggs_CountReportedHits(void);

#endif
