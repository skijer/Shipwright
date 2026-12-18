// The Powder Keg power-up (rayman2-spike/out/powerups/keg_carry.md, rocket_barrel.md): D-Left puts Cask_10's keg in
// Rayman's hands to carry and throw; lit with D-Left again while he stands, it becomes the rocket barrel ride.
#ifndef RAYMAN_POWDER_KEG_H
#define RAYMAN_POWDER_KEG_H

#include "rayman_powerups.h"

#define RAYMAN_POWDER_KEG_ITEM_KEY "rayman_form.item.powder_keg"
#define RAYMAN_POWDER_KEG_ICON_RESOURCE "textures/rayman_form/gRaymanPowderKegIconTex"

void RaymanPowderKeg_Register(const SOHModApi* api);
// D-Left: a keg in his hands, or the carried keg lit while he stands still.
bool RaymanPowderKeg_Use(const RaymanPowerupContext* context);
bool RaymanPowderKeg_CanUse(const RaymanPowerupContext* context);
// Lifts a resting keg he walks into and catches a falling one.
bool RaymanPowderKeg_Watch(const RaymanPowerupContext* context);

#endif
