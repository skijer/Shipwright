// What each character and transformation does in Hyrule, as the pause page's description (C-Up) tells it.
#ifndef TOOIE_FORM_INFO_H
#define TOOIE_FORM_INFO_H

#include "tooie_unlocks.h"

#define TOOIE_FORM_INFO_MAX_USES 8

typedef struct TooieFormInfo {
    const char* subtitle;
    // The portrait that tells it: the character itself, or Humba Wumba or Mumbo for their magic.
    int32_t speakerSprite;
    // "KEY: what it does" lines; the page paints the part before the colon as the key. NULL ends the list.
    const char* uses[TOOIE_FORM_INFO_MAX_USES];
} TooieFormInfo;

// NULL for what the page never shows (Golden Goliath).
const TooieFormInfo* TooieFormInfo_Get(TooieUnlockForm form);

#endif
