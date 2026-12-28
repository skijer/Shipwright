#ifndef TOOIE_DROPS_STATUE_H
#define TOOIE_DROPS_STATUE_H

#include "tooie_host.h"

// A dropped fairy becomes a small golden Banjo statue while Banjo is out: touching it heals as the fairy would.
void TooieDropsStatue_Register(const SOHModApi* api);
uint32_t TooieDropsStatue_Count(void);
uint32_t TooieDropsStatue_CountDraws(void);
bool TooieDropsStatue_ReadPosition(uint32_t index, Vec3f* outPosition);

#endif
