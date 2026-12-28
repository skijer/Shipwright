#ifndef BK_TOKEN_ICON_H
#define BK_TOKEN_ICON_H

#include <stdbool.h>
#include <stdint.h>

#define BK_TOKEN_ICON_SIZE 32

// Banjo-Kazooie's own Mumbo Token facing the player, BK_TOKEN_ICON_SIZE squared in RGBA. False without its ROM.
bool BkTokenIcon_Paint(uint8_t* outRgba);

#endif
