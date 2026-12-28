// The Banjo-Tooie page's save editor: a grid of pictures to own or take away, and a number to type for
// everything the file counts.
#ifndef TOOIE_SAVE_EDITOR_H
#define TOOIE_SAVE_EDITOR_H

#include "tooie_host.h"

void TooieSaveEditor_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar, uint8_t column);
bool TooieSaveEditor_IsFileLoaded(void);

#endif
