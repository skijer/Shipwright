// Rayman 2's ceiling and net hang ("Gi", rayman2-spike/out/powerups/ceiling_hang.md). OoT has no hangable nets, so
// Rayman hangs from any ceiling his head meets in a jump or the helicopter, by the user's choice.
#ifndef RAYMAN_CEILING_HANG_H
#define RAYMAN_CEILING_HANG_H

#include "rayman_powerups.h"

void RaymanCeilingHang_Register(const SOHModApi* api);
bool RaymanCeilingHang_Watch(const RaymanPowerupContext* context);

#endif
