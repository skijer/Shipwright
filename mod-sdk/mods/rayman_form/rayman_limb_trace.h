// Limb trace for rayman_tester runs (rayman2-spike/tools/lh_trace_check.py): each drawn frame, Link's hand and foot
// limbs, the gloves and shoes drawn over them, and Link's own drawn hands when Player_Draw runs. Silent in normal play.
#ifndef RAYMAN_LIMB_TRACE_H
#define RAYMAN_LIMB_TRACE_H

#include "rayman_anim.h"

bool RaymanLimbTrace_IsOn(void);
void RaymanLimbTrace_LogPose(PlayState* play, Player* player, const RaymanPose* pose, int16_t yaw);
// Assumes the limb's matrix is current: Link's own hand or foot as Player_Draw drew it, its origin given apart.
void RaymanLimbTrace_LogDrawnLimb(PlayState* play, int32_t limb, Vec3f origin);

#endif
