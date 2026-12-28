#ifndef __BS_MUM_STILL_H__
#define __BS_MUM_STILL_H__

#include "../../ba/anim.h"
#include "../../ba/drone.h"
#include "../../ba/input.h"
#include "../../ba/key.h"
#include "../../ba/physics.h"
#include "../../ba/playerstate.h"
#include "../../ba/stick.h"
#include "../mum.h"
#include "../state.h"
#include "../../core2/1E66990.h"
#include "../../core2/1E6A190.h"
#include "../../core2/1E6E870.h"
#include "../../core2/1E76CC0.h"
#include "../../core2/1E78BF0.h"
#include "../../common.h"
#include "../../player.h"
#include "../../../../port/include/ultra64.h"


extern u8 D_80800400_bsmumstill[];
extern void (*D_80800404_bsmumstill[])(PlayerState *);
extern void (*D_80800414_bsmumstill[])(PlayerState *);

#endif // __BS_MUM_STILL_H__
