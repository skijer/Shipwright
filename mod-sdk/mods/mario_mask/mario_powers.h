#ifndef MARIO_POWERS_H
#define MARIO_POWERS_H

#include <stdbool.h>

#include "mario_host.h"

#define MARIO_WING_CAP_KEY "mario_mask.wing_cap"
#define MARIO_METAL_CAP_KEY "mario_mask.metal_cap"
#define MARIO_VANISH_CAP_KEY "mario_mask.vanish_cap"
#define MARIO_FIRE_FLOWER_KEY "mario_mask.fire_flower"
#define MARIO_ICE_FLOWER_KEY "mario_mask.ice_flower"
#define MARIO_GOLD_FLOWER_KEY "mario_mask.gold_flower"
#define MARIO_CLOUD_FLOWER_KEY "mario_mask.cloud_flower"
#define MARIO_SHELL_KEY "mario_mask.shell"
#define MARIO_SQUIRT_KEY "mario_mask.squirt_nozzle"
#define MARIO_HOVER_KEY "mario_mask.hover_nozzle"
#define MARIO_ROCKET_KEY "mario_mask.rocket_nozzle"
#define MARIO_TURBO_KEY "mario_mask.turbo_nozzle"
#define MARIO_PUNCH_KEY "mario_mask.punch"
#define MARIO_CROUCH_KEY "mario_mask.crouch"

// The twelve powers his modes keep on the D-pad and the punch and crouch abilities, each an item of its own.
void MarioPowers_Register(const SOHModApi* api);
// Whatever the seed does not shuffle comes with the mask, except what is linked to Link's items.
void MarioPowers_GrantWithMask(void);
bool MarioPowers_CanPunch(void);
bool MarioPowers_CanCrouch(void);

#endif
