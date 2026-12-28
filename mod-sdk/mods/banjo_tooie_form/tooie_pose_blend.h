// Eases the form between the poses the game's animations give it and its own moves, so no change of clip snaps.
#ifndef TOOIE_POSE_BLEND_H
#define TOOIE_POSE_BLEND_H

#include "tooie_host.h"

// What poses the form: his own play, one of his clips (its asset id) or Link's animation.
#define TOOIE_POSE_SOURCE_PLAY (-1)
#define TOOIE_POSE_SOURCE_LINK (-2)
#define TOOIE_POSE_SOURCE_CONCERT (-3)

void TooiePoseBlend_Reset(void);
// `banjo` wears the pose `source` gave this frame; while a change of source is recent it leaves wearing the blend.
void TooiePoseBlend_Show(BtBanjo* banjo, int32_t source);

#endif
