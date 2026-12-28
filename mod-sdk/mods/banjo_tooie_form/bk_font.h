// Banjo-Kazooie's bold letters, the ones its menus and level names use, read from the player's optional ROM.
#ifndef BK_FONT_H
#define BK_FONT_H

#include "tooie_host.h"

typedef struct BkFontWord {
    const char* text;
    float centreX;
    float centreY;
    float maxWidth;
    float maxHeight;
    uint8_t alpha;
} BkFontWord;

// Letters only, close together, as large as fits. False without the ROM: nothing is drawn.
bool BkFont_DrawWord(Gfx** gfx, const BkFontWord* word);

#endif
