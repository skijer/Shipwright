// The words the wolf's buttons show in place of item icons, spelt in OoT's do-action lettering.
#ifndef WOLF_SKILLS_LABEL_H
#define WOLF_SKILLS_LABEL_H

#include "wolf_internal.h"

typedef enum {
    WOLF_WORD_SENSE,
    WOLF_WORD_DIG,
    WOLF_WORD_HOWL,
    WOLF_WORD_LINK,
    WOLF_WORD_COUNT,
    WOLF_WORD_NONE = WOLF_WORD_COUNT,
} WolfButtonWord;

// A 32x32 RGBA32 icon holding the word in the game's language, NULL when the game's textures lack its letters.
const char* GetWolfButtonWordTexture(WolfButtonWord word);

#endif
