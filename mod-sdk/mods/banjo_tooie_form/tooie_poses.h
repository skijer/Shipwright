#ifndef TOOIE_POSES_H
#define TOOIE_POSES_H

#include "tooie_host.h"

typedef struct TooiePoseState {
    const void* linkAnimation;
    int32_t animation;
    // Through the chosen window of Banjo's clip, 0 to 1, for the clips Banjo plays at his own pace.
    float progress;
    Vec3f lastPosition;
    bool hasLastPosition;
} TooiePoseState;

void TooiePoses_Reset(TooiePoseState* state);
// The clip's name without the game's resource path and gPlayerAnim_ prefix, or NULL for a clip outside the archive.
const char* TooiePoses_NameLinkAnimation(const void* animation);
// Poses `banjo` as the game poses Link this frame: Link's own animation on Banjo's skeleton, or Banjo's clip where the
// pose table has one. Assumes Banjo stands where Link does and Link's action func has run (call it from the draw).
void TooiePoses_Follow(TooiePoseState* state, PlayState* play, Player* player, BtBanjo* banjo);
// After a step of Banjo's own play: eases out of the last pose the game gave him, or holds up a bottled catch.
void TooiePoses_ReturnToPlay(PlayState* play, Player* player, BtBanjo* banjo);
// The whole Jiggy jig (bsjig) with the Jiggy dancing in Banjo's paw, while the game drives Link and whatever his clip.
void TooiePoses_SetJigging(bool isJigging);
// Where the posed model's feet are, over the floor they stand on; false for a model without foot points.
bool TooiePoses_ReadFeet(const BtBanjo* banjo, Vec3f* outLeft, Vec3f* outRight);
// In the paw Banjo raises, between both when they rise together, or at the chest of a model without paw points.
Vec3f TooiePoses_GetHands(Player* player, const BtBanjo* banjo);
// Player_Draw puts the get-item model and the carried actor in Link's hands; the takeover skips it, so Banjo's
// hands hold them.
void TooiePoses_PlaceHeldItems(PlayState* play, Player* player, const BtBanjo* banjo);

#endif
