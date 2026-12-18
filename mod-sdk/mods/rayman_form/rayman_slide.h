// The slide (rayman2-spike/out/powerups/slide.md): on the floors where OoT's own Link slips down a slope, Rayman slides
// as on water_20's ice track, gathering speed down the fall line, leaning with the stick and jumping with A.
#ifndef RAYMAN_SLIDE_H
#define RAYMAN_SLIDE_H

#include "rayman_powerups.h"

#define RAYMAN_SLIDE_ITEM_KEY "rayman_form.item.slide"
#define RAYMAN_SLIDE_ICON_RESOURCE "textures/rayman_form/gRaymanSlideIconTex"

void RaymanSlide_Register(const SOHModApi* api);
// Starts the slide the moment he stands on a slide floor.
bool RaymanSlide_Watch(const RaymanPowerupContext* context);
bool RaymanSlide_PaintIcon(uint8_t* icon);

#endif
