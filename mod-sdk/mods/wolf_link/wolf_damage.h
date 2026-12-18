// TP wolf damage and death (d_a_alink_damage.inc, the wolf procs of d_a_alink_wolf.inc) on OoT's hit responses.
#ifndef WOLF_DAMAGE_H
#define WOLF_DAMAGE_H

#include "wolf_internal.h"

// daAlinkHIO_wlDamNormal_c0: the four flinches share one tuple.
static const TpAnm kFlinchAnm = { 9, 1.0f, 0, 0, 8 };

#define FLINCH_INIT_SPEED 10.0f

#define FLINCH_DECELERATION 1.0f

typedef enum {
    WOLF_DAMAGE_NONE,
    WOLF_DAMAGE_TAKES_OVER,
    WOLF_DAMAGE_FOLLOWS_GAME,
} WolfDamageClaim;

// Assumes body->player is the transformed Link; called every frame before UpdateWolf releases the player.
WolfDamageClaim ClaimWolfDamage(PlayState* play, WolfBody* body, const WolfInput* in);
WolfAnim GetFlinchAnim(s16 blowYaw);
// TP's field_0x3080/0x3082 tumble of the root joint while the wolf flies; call it from AdjustWolfJoint.
void ApplyWolfDamageTumble(u32 bone, WolfJointPose* pose);
// Midna calls this where TP sets ERFLG1_MIDNA_RIDE_SHOCK: as she hops onto the wolf's back.
void RequestWolfMidnaRideShock(void);

#endif
