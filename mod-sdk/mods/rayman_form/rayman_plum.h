// The Plum power-up (rayman2-spike/out/powerups/plum.md): its button, none until the player picks one, puts a Plum_10
// plum in Rayman's hands to carry and throw. It floats on lava and water, so he can stand on it and cross, pushing it with his fist; on the ground it is a
// step up.
#ifndef RAYMAN_PLUM_H
#define RAYMAN_PLUM_H

#include "rayman_powerups.h"

#define RAYMAN_PLUM_ITEM_KEY "rayman_form.item.plum"
#define RAYMAN_PLUM_ICON_RESOURCE "textures/rayman_form/gRaymanPlumIconTex"

void RaymanPlum_Register(const SOHModApi* api);
bool RaymanPlum_Summon(const RaymanPowerupContext* context);
bool RaymanPlum_CanSummon(const RaymanPowerupContext* context);
// Lifts a resting plum he walks into and catches a falling one.
bool RaymanPlum_Watch(const RaymanPowerupContext* context);
bool RaymanPlum_PaintIcon(uint8_t* icon);

#endif
