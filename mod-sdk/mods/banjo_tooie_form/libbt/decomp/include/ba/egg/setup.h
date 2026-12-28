#ifndef __BA_EGG_SETUP__
#define __BA_EGG_SETUP__


#include "../../common.h"
#include "../playerstate.h"

typedef struct ba_eggsetup_s {
    /* 0x00 */ f32 origin[3];
    /* 0x0C */ f32 position[3];
    /* 0x18 */ f32 velocity[3];
    /* 0x24 */ u8 eggType;
} BaEggSetup;

// Egg setup state pointer lives in the untyped PlayerState slot at 0x70.
#define BAEGGSETUP_STATE(self) ((BaEggSetup*)(self)->unk70)

s32 baeggsetup_entrypoint_0();
void _baeggsetup_entrypoint_1(s32 playerId);
void _baeggsetup_entrypoint_4(s32 playerId);
void _baeggsetup_entrypoint_6(PlayerState*, s32, f32*, f32*, f32*);
void _baeggsetup_entrypoint_8(PlayerState*, s32);
void _baeggsetup_entrypoint_10(PlayerState*);

#endif // __BA_EGG_SETUP__
