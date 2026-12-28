// Banjo Story Mode: OoT's items stand for Banjo-Kazooie's characters, shoes and moves. These read only the OoT items
// owned; whatever no OoT item stands for is unlocked.
#ifndef TOOIE_STORY_H
#define TOOIE_STORY_H

#include "tooie_unlocks.h"

bool TooieStory_IsFormUnlocked(TooieUnlockForm form);
bool TooieStory_IsShoeUnlocked(TooieUnlockShoe shoe);
bool TooieStory_IsMoveUnlocked(TooieUnlockMove move);

#endif
