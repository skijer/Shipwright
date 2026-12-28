// The pause page's description of a character or transformation, opened with C-Up: a Banjo-Tooie textbox where the
// form's teller (the character, Humba Wumba or Mumbo) talks through what it does in Hyrule.
#ifndef TOOIE_PAUSE_INFO_H
#define TOOIE_PAUSE_INFO_H

#include "tooie_pause_style.h"
#include "tooie_unlocks.h"

typedef struct TooiePauseInfoView {
    TooieUnlockForm form;
    const char* title;
    TooieBox box;
    // Frames the page has been drawn: the teller's portrait talks along.
    uint32_t frame;
} TooiePauseInfoView;

void TooiePauseInfo_Draw(Gfx** gfx, const TooiePauseInfoView* view);

#endif
