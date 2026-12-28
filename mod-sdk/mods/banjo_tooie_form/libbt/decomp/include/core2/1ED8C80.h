#ifndef __CORE2_1ED8C80_H__
#define __CORE2_1ED8C80_H__

#include "../common.h"
#include "../ch/bounce.h"
#include "../core1/1E2B200.h"
#include "../core1/1E32FE0.h"
#include "1E97EF0.h"
#include "1EB45C0.h"
#include "1EB57A0.h"
#include "1EBCFC0.h"
#include "1EC4CC0.h"
#include "1EC8070.h"
#include "1EC9740.h"
#include "1ECE0B0.h"
#include "1EDA900.h"
#include "1EDB4D0.h"
#include "1EDC7B0.h"
#include "1EDDA60.h"
#include "1EDDC40.h"
#include "1EDED00.h"
#include "1EDFED0.h"
#include "1EE0310.h"
#include "1EE06E0.h"
#include "1EE5DF0.h"
#include "1EE73D0.h"
#include "anctrl.h"
#include "../overlays.h"
#include "../su/baddieaudioloop.h"
#include "../su/baddiefade.h"
#include "../su/baddiezone.h"

void func_800FF4A4(Actor*);
void func_800FF62C(void);
void func_800FFA88(Unk80132ED0*);
void actor_mark_delete(Actor*);
void func_800FFC14();
u32* func_80100074(Actor*, u32, u32);
void* actor_getAdditionalMem(Actor*, u32);
s32 func_801000D8(Actor*, s32, s32);
void func_80100120(Actor*);

//Get ActorData for given actor
ActorData* actor_getActorData(Actor*);
int func_8010038C(Actor*, f32[3]);

#endif
