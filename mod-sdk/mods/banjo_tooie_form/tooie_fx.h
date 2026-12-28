#ifndef TOOIE_FX_H
#define TOOIE_FX_H

#include "tooie_host.h"

// Banjo-Tooie's player particles (dust, feathers, sparkles, splashes, bubbles) as sprite billboards around Link,
// and its effect models (wing and pack whack shards) through the mesh path.
void TooieFx_Register(const SOHModApi* api);
// A sprite frame facing the camera at `position` (Banjo-Tooie units), scale * BT_SPRITE_UNITS across.
void TooieFx_DrawBillboard(PlayState* play, int32_t spriteId, uint32_t frame, const float position[3], float scale,
                           float alpha);
// An effect model at `position` (Banjo-Tooie units), turned by rotation (pitch, yaw, roll in degrees) and scaled.
void TooieFx_DrawModel(PlayState* play, int32_t modelId, const float position[3], const float rotation[3], float scale,
                       float alpha);
// A get-item model spinning where the current matrix puts its origin (the item held over Link's head).
// A model asset as it stands in the game, in bt_get_model_mesh's layout.
bool TooieFx_ReadModel(int32_t modelId, BtMesh* outMesh);
void TooieFx_DrawGetItemModel(PlayState* play, int32_t modelId, float scale);
// After each step: the D-pad's boots sparkle at Banjo's feet as they go on and again as they come off.
void TooieFx_FollowFootwear(const BtBanjo* banjo, const BtPlayerState* state);
uint32_t TooieFx_CountParticles(void);
uint32_t TooieFx_CountModelParticleDraws(void);

#endif
