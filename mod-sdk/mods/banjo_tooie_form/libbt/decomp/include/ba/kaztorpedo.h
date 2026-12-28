#ifndef __BA_KAZTORPEDO_H__
#define __BA_KAZTORPEDO_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

typedef struct ba_kaztorpedo_s {
    /* 0x00 */ f32 unk0;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ u8 airDrainType;
    /* 0x10 */ f32 airTimer;
    /* 0x14 */ f32 spinAngle;
    /* 0x18 */ f32 spinSpeed;
    /* 0x1C */ u8 sfxHandle;
} BaKazTorpedo;

s32 bakaztorpedo_entrypoint_0(void);
f32 bakaztorpedo_entrypoint_1(PlayerState *self);
void bakaztorpedo_entrypoint_2(PlayerState *self);
void bakaztorpedo_entrypoint_3(PlayerState *self);
void bakaztorpedo_entrypoint_4(PlayerState *self);
void bakaztorpedo_entrypoint_5(PlayerState *self, f32 arg1, f32 arg2);
void bakaztorpedo_entrypoint_6(PlayerState *self, s8 air_drain_type);
void bakaztorpedo_entrypoint_7(PlayerState *self, f32 spin_speed);
void bakaztorpedo_entrypoint_8(PlayerState *self);

extern f32 _bakaztorpedo_entrypoint_1(PlayerState *self);
extern void _bakaztorpedo_entrypoint_2(PlayerState *self);
void _bakaztorpedo_entrypoint_3(PlayerState*);
extern void _bakaztorpedo_entrypoint_4(PlayerState *self);
extern void _bakaztorpedo_entrypoint_5(PlayerState *self, f32, f32);
extern void _bakaztorpedo_entrypoint_6(PlayerState *self, s32);
extern void _bakaztorpedo_entrypoint_7(PlayerState *self, f32);
extern void _bakaztorpedo_entrypoint_8(PlayerState *self);

#endif // __BA_KAZTORPEDO_H__
