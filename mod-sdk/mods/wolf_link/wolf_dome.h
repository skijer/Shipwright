// Midna's binding dome, s_ball_yami from the player's TP disc: the floor through its own texture, the band baked.
#ifndef WOLF_DOME_H
#define WOLF_DOME_H

#include "skinned_model.h"

bool WolfDome_Load(const SOHModApi* api);
// frame counts TP ticks since the dome opened; scale is the whole model scale in OoT units.
void WolfDome_Draw(PlayState* play, const Vec3f* center, f32 scale, f32 frame);
// One of the WOLF_DOME_BIND_* particle textures, or NULL while the dome blob is not loaded.
const WolfTexture* WolfDome_GetBindTexture(u32 bindTexture);
// One of the WOLF_DOME_SENSE_* textures, or NULL while the dome blob is not loaded.
const WolfTexture* WolfDome_GetSenseTexture(u32 senseTexture);

#endif
