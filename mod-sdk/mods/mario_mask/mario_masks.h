#ifndef MARIO_MASKS_H
#define MARIO_MASKS_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

// Link's masks on Mario: worn as Link wears them, drawn on his own head.

// The transformation masks and the Giant's Mask, which only Link's body can use.
bool MarioMasks_IsForLinkOnly(uint8_t item);
// Takes Mario off and puts that mask on Link.
void MarioMasks_PutOnLink(const SOHModApi* api, PlayState* play, Player* player, uint8_t item);
// Puts a mask on Mario or takes it off; false when the item is none.
bool MarioMasks_IsWearable(uint8_t item);
void MarioMasks_Wear(PlayState* play, Player* player, uint8_t item);
// What B does with the worn mask instead of Mario's own move: the Blast, Bremen and Kamaro's masks.
bool MarioMasks_UseB(PlayState* play, Player* player, bool isPressed);
// While Link's body marches or dances under a mask.
bool MarioMasks_IsBusy(const Player* player);
void MarioMasks_Update(PlayState* play, Player* player);
void MarioMasks_Draw(PlayState* play, Player* player);

#endif
