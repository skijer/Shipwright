#ifndef __BS_BABYKAZ_H__
#define __BS_BABYKAZ_H__

#include "../../../port/include/ultra64.h"
#include "../common.h"
#include "../ba/playerstate.h"
#include "state.h"

extern u8 D_8012762C;
s32 _bsbabykaz_entrypoint_14(f32*);
s32 _bababykaz_entrypoint_3(PlayerState*);
s32 _bababykaz_entrypoint_4(PlayerState*);
s32 _bababykaz_entrypoint_5(PlayerState*);
void _bababykaz_entrypoint_6(PlayerState*);
void _bababykaz_entrypoint_7(PlayerState*, s32);
void _bababykaz_entrypoint_9(PlayerState*);
void _bababykaz_entrypoint_11(PlayerState*);
void _cheggclockwork_entrypoint_3(f32*, f32, s32, Unk80132ED0*);
void func_80095A74(PlayerState*, s32);
s32 func_800F7180(s32);
void func_800F9ADC(void);
void func_800F9AFC(void);
void func_800F9B54(PlayerState*);
void func_800F9BA4(void);

void bsbabykaz_entrypoint_0(PlayerState* self);
void func_80800050_bsbabykaz(PlayerState* self);
void func_8080005C_bsbabykaz(PlayerState* self);
s32 func_808000F8_bsbabykaz(PlayerState* self);
void func_80800134_bsbabykaz(PlayerState* self);
BanjoStateId func_808001A8_bsbabykaz(PlayerState* self, BanjoStateId next_state);
void func_80800214_bsbabykaz(PlayerState* self);
void bsbabykaz_entrypoint_1(PlayerState* self);
void func_808003D0_bsbabykaz(PlayerState* self);
void func_808003F0_bsbabykaz(PlayerState* self);
void func_80800438_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_2(s32 arg0))(PlayerState *);
void bsbabykaz_entrypoint_3(PlayerState* self);
void bsbabykaz_entrypoint_4(PlayerState* self);
void bsbabykaz_entrypoint_5(PlayerState* self);
void func_8080072C_bsbabykaz(PlayerState* self);
void func_80800754_bsbabykaz(PlayerState* self);
void func_8080077C_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_6(s32 arg0))(PlayerState *);
void func_808007EC_bsbabykaz(PlayerState* self);
void func_8080080C_bsbabykaz(PlayerState* self);
void func_80800864_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_7(s32 arg0))(PlayerState *);
void func_808009C4_bsbabykaz(PlayerState* self);
void func_808009EC_bsbabykaz(PlayerState* self);
void func_80800B54_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_8(s32 arg0))(PlayerState *);
void func_80800D18_bsbabykaz(PlayerState* self);
void func_80800D40_bsbabykaz(PlayerState* self);
void func_80800D68_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_9(s32 arg0))(PlayerState *);
void func_80800DD4_bsbabykaz(PlayerState* self);
void func_80800E0C_bsbabykaz(PlayerState* self);
void func_80800EC8_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_10(s32 arg0))(PlayerState *);
void func_80801014_bsbabykaz(PlayerState* self);
void func_80801044_bsbabykaz(PlayerState* self);
void func_808010AC_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_11(s32 arg0))(PlayerState *);
void func_80801134_bsbabykaz(PlayerState* self, s32 arg1);
void func_808011EC_bsbabykaz(PlayerState* self);
void func_808012C4_bsbabykaz(PlayerState* self);
void func_808012EC_bsbabykaz(PlayerState* self);
void func_80801384_bsbabykaz(PlayerState* self);
void (*bsbabykaz_entrypoint_12(s32 arg0))(PlayerState *);
void bsbabykaz_entrypoint_13(PlayerState* self);
s32 bsbabykaz_entrypoint_14(f32* position);

#endif // __BS_BABYKAZ_H__
