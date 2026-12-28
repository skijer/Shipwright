#ifndef __BA_SHOES_H__
#define __BA_SHOES_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

typedef enum ShoeTypes {

	SHOETYPE_NO_SHOES = 0x2,
	SHOETYPE_TURBO_TRAINER = 0x3,
	SHOETYPE_CLAW_CLAMBER = 0x4,
	SHOETYPE_SPRINGY_STEP = 0x5
} ShoeType;

typedef void (*BaShoesTypeChangeCallback)(PlayerState *self, s32 previous_type, s32 next_type);
typedef void (*BaShoesUpdateCallback)(PlayerState *self, s32 type);

typedef struct ba_shoes_full_s {
    /* 0x00 */ f32 duration;
    /* 0x04 */ u8 type;
    /* 0x05 */ s8 unk5;
    /* 0x08 */ BaShoesTypeChangeCallback onTypeChange;
    /* 0x0C */ BaShoesUpdateCallback onUpdate;
    /* 0x10 */ s8 unk10;
    /* 0x14 */ f32 unk14;
} BaShoes;

s32 bashoes_entrypoint_0(void);
u8 bashoes_entrypoint_1(PlayerState *self);
u8 bashoes_entrypoint_2(PlayerState *self);
void func_80800020_bashoes(PlayerState *self);
void func_808000D4_bashoes(PlayerState *self, s32 next_type);
void func_80800128_bashoes(PlayerState *self, s32 touching_flag, s32 arg2, s32 previous_type);
void func_80800180_bashoes(PlayerState *self, s32 touching_flag);
void bashoes_entrypoint_3(PlayerState *self);
void bashoes_entrypoint_4(PlayerState *self);
void bashoes_entrypoint_5(PlayerState *self, s8 arg1);
void bashoes_entrypoint_6(PlayerState *self, s32 next_type);
void bashoes_entrypoint_7(PlayerState *self, BaShoesTypeChangeCallback callback);
void bashoes_entrypoint_8(PlayerState *self, BaShoesUpdateCallback callback);
s32 bashoes_entrypoint_9(PlayerState *self);
void bashoes_entrypoint_10(PlayerState *self, f32 arg1);
void bashoes_entrypoint_11(PlayerState *self, s8 arg1);
void bashoes_entrypoint_12(PlayerState *self, f32 duration);
void bashoes_entrypoint_13(PlayerState *self);
void bashoes_entrypoint_14(PlayerState *self);
void bashoes_entrypoint_15(PlayerState *self);
void bashoes_entrypoint_16(PlayerState *self);
void bashoes_entrypoint_17(PlayerState *self);
void bashoes_entrypoint_18(PlayerState *self);
void bashoes_entrypoint_19(PlayerState *self);
void bashoes_entrypoint_20(PlayerState *self);

//Get Type of shoe being worn
ShoeType _bashoes_entrypoint_1(PlayerState *self);
s32 _bashoes_entrypoint_2(PlayerState *self);
void _bashoes_entrypoint_3(PlayerState*);
void _bashoes_entrypoint_4(PlayerState*);
void _bashoes_entrypoint_5(PlayerState *self, s32);
void _bashoes_entrypoint_6(PlayerState *self, s32);
void _bashoes_entrypoint_7(PlayerState *, BaShoesTypeChangeCallback);
void _bashoes_entrypoint_8(PlayerState *, BaShoesUpdateCallback);
void _bashoes_entrypoint_13(PlayerState*);
void _bashoes_entrypoint_14(PlayerState *self);
void _bashoes_entrypoint_15();
void _bashoes_entrypoint_16(PlayerState *self);
void _bashoes_entrypoint_17(PlayerState *self);
void _bashoes_entrypoint_18(PlayerState *self);
void _bashoes_entrypoint_19(PlayerState *self);
void _bashoes_entrypoint_20(PlayerState *self);

#endif // __BA_SHOES_H__
