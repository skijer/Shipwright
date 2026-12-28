#ifndef __BA_SUB__
#define __BA_SUB__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "playerstate.h"
#include "../actorevents.h"

#define BA_SUB_TORPEDO_MAX 10

typedef struct ba_sub_s {
    f32 unk0;
    f32 unk4;
    f32 unk8;
    u8 unkC;
    u8 padD[0x3];
    f32 unk10;
    f32 unk14;
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 unk24;
    s32 unk28;
    Unk80132ED0* unk2C[BA_SUB_TORPEDO_MAX];
    f32 unk54;
    f32 unk58;
    u8 unk5C;
    u8 unk5D;
    u8 unk5E;
    u8 unk5F;
    f32 unk60;
    f32 unk64;
    f32 unk68;
} BaSub;

void _basub_entrypoint_1(PlayerState*);
void _basub_entrypoint_10(PlayerState*);
void _basub_entrypoint_11(PlayerState*, f32);
void _basub_entrypoint_12(PlayerState*, f32);
void _basub_entrypoint_13(PlayerState*, f32);
void _basub_entrypoint_14(PlayerState*);
void _basub_entrypoint_15(PlayerState*, s32);
f32 _basub_entrypoint_2(PlayerState*);
void _basub_entrypoint_3(PlayerState*, f32, f32);
void _basub_entrypoint_4(s32);
void _basub_entrypoint_5(PlayerState*);
void _basub_entrypoint_6(Unk80132ED0*, s32, s32);
void _basub_entrypoint_7(s32, s32);
void _basub_entrypoint_8(PlayerState*, f32);
void _basub_entrypoint_9(PlayerState*);
void _bawobble_entrypoint_2(PlayerState*);
void _bawobble_entrypoint_3(PlayerState*);
void _chping_entrypoint_0(s32);
Unk80132ED0* _chtorpedo_entrypoint_0(f32*, f32*, f32*, void* callback, s32, f32);

s32 basub_entrypoint_0(void);
void func_80800008_basub(PlayerState* self, s32 next_state);
void func_808000CC_basub(PlayerState* self);
void func_80800110_basub(PlayerState* self);
void func_80800254_basub(PlayerState* self, Unk80132ED0* torpedo);
void func_80800358_basub(PlayerState* self, Unk80132ED0* torpedo);
void func_80800458_basub(PlayerState* self, ActorEventId event);
void func_808004C8_basub(PlayerState* self);
void basub_entrypoint_1(PlayerState* self);
f32 basub_entrypoint_2(PlayerState* self);
void basub_entrypoint_3(PlayerState* self, f32 value, f32 duration);
void basub_entrypoint_4(s32 player_id);
void basub_entrypoint_5(PlayerState* self);
void basub_entrypoint_6(Unk80132ED0* torpedo, s32 event, s32 player_id);
void basub_entrypoint_7(s32 player_id, s32 arg1);
void basub_entrypoint_8(PlayerState* self, f32 arg1);
void func_80800834_basub(PlayerState* self);
void basub_entrypoint_9(PlayerState* self);
void basub_entrypoint_10(PlayerState* self);
void basub_entrypoint_11(PlayerState* self, f32 arg1);
void basub_entrypoint_12(PlayerState* self, f32 arg1);
void basub_entrypoint_13(PlayerState* self, f32 arg1);
void basub_entrypoint_14(PlayerState* self);
void basub_entrypoint_15(PlayerState* self, s32 is_upgraded);

#endif // __BA_SUB__
