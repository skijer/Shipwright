// The 32x32 RGBA icon of an action: its character's model caught in the move, or the selected egg's sprite.
#ifndef TOOIE_ACTION_ICONS_H
#define TOOIE_ACTION_ICONS_H

#include "tooie_actions.h"

// NULL for NONE, and for a moment while the icon is painted the first time.
const void* TooieActionIcons_Find(TooieAction action);

#endif
