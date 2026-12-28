#ifndef __BS_DRONE__
#define __BS_DRONE__


#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/drone.h"
#include "drone/bitten.h"
#include "drone/bubbled.h"
#include "drone/falldie.h"
#include "drone/goto.h"
#include "drone/slide.h"
#include "drone/suckunder.h"
#include "drone/vanish.h"
#include "drone/xform.h"
#include "../ba/playerstate.h"

// func_80800000_bsdrone
extern void _bsdrone_entrypoint_0(PlayerState *self);
extern void _bsdrone_entrypoint_1(PlayerState *self);
extern void _bsdrone_entrypoint_2(PlayerState *self);
extern void _bsdrone_entrypoint_3(PlayerState *self);


#endif // __BS_DRONE__
