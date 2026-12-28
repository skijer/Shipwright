#ifndef __BS_SUB__
#define __BS_SUB__


#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"
#include "../ba/anim.h"
#include "../ba/bounce.h"
#include "../ba/data.h"
#include "../ba/fpctrl.h"
#include "../ba/key.h"
#include "../ba/move/thrust.h"
#include "../ba/physics.h"
#include "../ba/roll.h"
#include "../ba/spin.h"
#include "../ba/stick.h"
#include "../ba/sudie.h"
#include "../ba/timer.h"
#include "../ba/yaw.h"
#include "../ba/sub.h"
#include "mum/move.h"
#include "rest.h"
#include "state.h"
#include "../core2/1E66990.h"
#include "../core2/1E6A190.h"
#include "../core2/1E6A730.h"
#include "../core2/1E6B900.h"
#include "../core2/1E6F080.h"
#include "../core2/1E72EA0.h"
#include "../core2/1E75620.h"
#include "../core2/1E75710.h"
#include "../core2/1E75920.h"
#include "../core2/1E76CC0.h"
#include "../core2/1E77A20.h"
#include "../core2/1E78BF0.h"
#include "../core2/1E7BFA0.h"
#include "../core2/1E8DFA0.h"
#include "../core2/1E8F430.h"
#include "../core2/1E93440.h"
#include "../core2/1EB2840.h"
#include "../core2/1EB5980.h"
#include "../core2/1EC3810.h"
#include "../core2/1ECA640.h"
#include "../core2/1ECB0F0.h"
#include "../core2/1ECB9F0.h"
#include "../core2/1ED4E30.h"
#include "../core2/1EDA900.h"
#include "../core2/anctrl.h"
#include "../fx/airbub.h"
#include "../player.h"

typedef struct bs_sub_sprite_entry_s {
    s32 sprite_type;
    s32 unk4;
} BsSubSpriteEntry;

void func_80800254_bssub(PlayerState* self);
void func_80800C60_bssub(PlayerState* self);


#endif // __BS_SUB__
