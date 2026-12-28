// Banjo Story Mode keeps Hyrule passable: what the story still asks of an item its Banjo-Kazooie move cannot do.
#ifndef TOOIE_STORY_GATES_H
#define TOOIE_STORY_GATES_H

#include "tooie_host.h"

void TooieStoryGates_Register(const SOHModApi* api);
// Banjo wears Nayru's Love's boots.
bool TooieStoryGates_IsShielded(void);
uint32_t TooieStoryGates_GetTorpedoFlags(void);
// The Turbo Trainers went on: beside what only Din's Fire lights or burns, its flames burst from them.
void TooieStoryGates_CastDinsFire(PlayState* play);

#endif
