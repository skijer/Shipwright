#ifndef TOOIE_SWIM_H
#define TOOIE_SWIM_H

#include "tooie_host.h"

#define TOOIE_SWIM_SEPARATE_CVAR "gMods.BanjoTooieForm.SeparateSwim"

// Banjo's swimming in three levels, as OoT's scales: 1 paddles at the surface, 2 dives with 6 bubbles of air (60 s),
// 3 also swims fast with double air (10 bubbles, 100 s).
typedef enum TooieSwimLevel {
    TOOIE_SWIM_LEVEL_PADDLE = 1,
    TOOIE_SWIM_LEVEL_DIVE = 2,
    TOOIE_SWIM_LEVEL_DEEP = 3,
} TooieSwimLevel;

void TooieSwim_Register(const SOHModApi* api);
// The separate-swim option's own level (the rando's Banjo Swim items), else diving, or more with Link's golden scale.
TooieSwimLevel TooieSwim_GetLevel(void);

#endif
