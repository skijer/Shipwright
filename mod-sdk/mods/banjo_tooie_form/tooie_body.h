#ifndef TOOIE_BODY_H
#define TOOIE_BODY_H

#include "tooie_host.h"

void TooieBody_Register(const SOHModApi* api);
void TooieBody_Reset(PlayState* play, Player* player);
// One Banjo-Tooie frame from the controller and the camera, against the collision around Link; Link follows Banjo.
void TooieBody_Update(PlayState* play, Player* player);
void TooieBody_Draw(PlayState* play, Player* player);
// In first person the camera looks through Kazooie's eyes, blending in and out as libbt asks.
void TooieBody_ResolveView(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up);
bool TooieBody_ReadState(BtPlayerState* outState, BtView* outView);
// The player libbt steps; NULL before the form's first step.
const BtBanjo* TooieBody_GetBanjo(void);
// Banjo as drawn this frame; NULL before his first step.
const BtMesh* TooieBody_GetMesh(void);
// The egg Z with C-down fires now; R cycles it.
BtEggType TooieBody_GetSelectedEgg(void);
// Clockwork Kazooie (or the split-up half) holds the controller while the pair waits.
bool TooieBody_IsPartnerControlled(void);
// The Banjo-Tooie clip Banjo is posed with while the game drives Link; -1 while Banjo moves himself.
int32_t TooieBody_GetPoseAnimation(void);
bool TooieBody_ReadPartnerState(BtPlayerState* outState);
Vec3f TooieBody_GetControlledOffset(void);

#endif
