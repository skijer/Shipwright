#ifndef __BS_DRONE_XFORM__
#define __BS_DRONE_XFORM__

#include "../../../../port/include/ultra64.h"
#include "../../common.h"
#include "../../ba/playerstate.h"
#include "../../ba/assets.h"

typedef struct bs_drone_xform_s {
    struct unk_struct_800BA198 *unk0;
    struct unk_struct_800BA198 *unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    f32 unk14;
    f32 unk18;
    u8 unk1C;
    u8 pad1D[0x3];
    f32 unk20;
    f32 unk24;
    f32 unk28;
    f32 unk2C;
    s8 unk30;
    s8 unk31;
    u8 unk32;
} BsDroneXform;

void _bsdronexform_entrypoint_0(s32, s32);
void _badronemem_entrypoint_0(PlayerState*, s32);
void _badronemem_entrypoint_1(PlayerState*);
u8 func_800A33F8(PlayerState*);
void func_800C59F0(s32, s32, s32);
void func_800DFF64(s32, s32, f32*);
f32 func_800F1074(f32, f32);

void func_80800000_bsdronexform(PlayerState* self, struct unk_struct_800BA198 *sprite, AssetId asset_id);
void func_80800050_bsdronexform(PlayerState* self, struct unk_struct_800BA198 *sprite, f32 sin_angle, f32 cos_angle);
void func_808000E4_bsdronexform(PlayerState* self);
void func_808002CC_bsdronexform(PlayerState* self);
void func_80800304_bsdronexform(PlayerState* self);
void func_808003BC_bsdronexform(PlayerState* self, f32 speed);
void func_808003CC_bsdronexform(PlayerState* self, f32 radius);
void func_808003DC_bsdronexform(PlayerState* self, f32 scale);
void func_808003EC_bsdronexform(PlayerState* self, f32* position);
void func_8080051C_bsdronexform(PlayerState* self);
void bsdronexform_entrypoint_0(s32 model, s32 player_id);
void func_8080069C_bsdronexform(PlayerState* self);
void func_808006BC_bsdronexform(PlayerState* self);
void func_80800704_bsdronexform(PlayerState* self, f32 amplitude);
void func_80800714_bsdronexform(PlayerState* self, f32 base_scale);
void func_80800724_bsdronexform(PlayerState* self);
void func_80800758_bsdronexform(PlayerState* self, s32 phase);
void bsdronexform_entrypoint_1(PlayerState* self);
void bsdronexform_entrypoint_2(PlayerState* self);
f32 func_80800B5C_bsdronexform(PlayerState* self, s32 timer_id, f32 duration, f32 start_value, f32 end_value);
void bsdronexform_entrypoint_3(PlayerState* self);

#endif // __BS_DRONE_XFORM__
