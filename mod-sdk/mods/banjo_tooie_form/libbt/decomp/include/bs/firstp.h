#ifndef __BS_FIRSTP_H__
#define __BS_FIRSTP_H__

#include "../common.h"
#include "../ba/anim.h"
#include "../ba/flag.h"
#include "../ba/fpctrl.h"
#include "../ba/input.h"
#include "../ba/key.h"
#include "../ba/physics.h"
#include "../ba/preload.h"
#include "../ba/statemem.h"
#include "../ba/deathmatch.h"
#include "../ba/stick.h"
#include "../ba/sudie.h"
#include "../ba/timer.h"
#include "../ba/yaw.h"
#include "drone.h"
#include "firstp.h"
#include "rest.h"
#include "state.h"
#include "../ch/baddiesetup.h"
#include "../core1/1E2B200.h"
#include "../core2/1E66990.h"
#include "../core2/1E67DA0.h"
#include "../core2/1E6B900.h"
#include "../core2/1E6F080.h"
#include "../core2/1E72EA0.h"
#include "../core2/1E75620.h"
#include "../core2/1E75710.h"
#include "../core2/1E75920.h"
#include "../core2/1E76360.h"
#include "../core2/1E76500.h"
#include "../core2/1E76CC0.h"
#include "../core2/1E77A20.h"
#include "../core2/1E78170.h"
#include "../core2/1E78BF0.h"
#include "../core2/1E79FD0.h"
#include "../core2/1E7AB30.h"
#include "../core2/1E7BFA0.h"
#include "../core2/1E7D460.h"
#include "../core2/1E80A70.h"
#include "../core2/1E97EF0.h"
#include "../core2/1EA0690.h"
#include "../core2/1EA3AA0.h"
#include "../core2/1EAD060.h"
#include "../core2/1EAF950.h"
#include "../core2/1EB2840.h"
#include "../core2/1EB45C0.h"
#include "../core2/1EB5E70.h"
#include "../core2/1EBA250.h"
#include "../core2/1EC3810.h"
#include "../core2/1EC8070.h"
#include "../core2/1ECA640.h"
#include "../core2/1ECB0F0.h"
#include "../core2/1ECB9F0.h"
#include "../core2/1ECD170.h"
#include "../core2/1ECE0B0.h"
#include "../core2/1ED4E30.h"
#include "../core2/1EDA900.h"
#include "../core2/1EE7080.h"
#include "../core2/1EE9AB0.h"
#include "../core2/anctrl.h"
#include "../gc/statusDll.h"
#include "../gl/cutDll.h"
#include "../memory.h"
#include "../nc/ba/1p.h"
#include "../player.h"

typedef struct bs_firstp_smoother_s {
    /* 0x00 */ f32 value;
    /* 0x04 */ f32 output;
    /* 0x08 */ f32 range;
    /* 0x0C */ s32 direction;
    /* 0x10 */ f32 previous;
    /* 0x14 */ f32 low;
    /* 0x18 */ f32 high;
} BsFirstPSmoother;

typedef struct {
    /* 0x00 */ u8 pad0[0x8];
    /* 0x08 */ s32 flags;
} BsFirstPCollisionTri;

typedef struct bs_firstp_look_s {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ s32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ s32 unkC;
    /* 0x10 */ s32 unk10;
    /* 0x14 */ s32 unk14;
    /* 0x18 */ s32 unk18;
    /* 0x1C */ f32 unk1C;
    /* 0x20 */ f32 unk20[3];
    /* 0x2C */ f32 unk2C[3];
    /* 0x38 */ f32 unk38[3];
    /* 0x44 */ f32 unk44;
    /* 0x48 */ f32 unk48;
    /* 0x4C */ f32 unk4C;
    /* 0x50 */ s32 unk50;
} BsFirstPLook;

typedef struct bs_firstp_state_s {
    /* 0x000 */ s32 unk0;
    /* 0x004 */ s32 unk4;
    /* 0x008 */ s32 unk8;
    /* 0x00C */ s32 unkC;
    /* 0x010 */ s32 unk10;
    /* 0x014 */ u8 pad14[0x4];
    /* 0x018 */ f32 unk18;
    /* 0x01C */ f32 unk1C;
    /* 0x020 */ f32 unk20;
    /* 0x024 */ f32 unk24;
    /* 0x028 */ s32 unk28;
    /* 0x02C */ f32 unk2C[3];
    /* 0x038 */ f32 unk38[3];
    /* 0x044 */ f32 unk44[3];
    /* 0x050 */ f32 unk50;
    /* 0x054 */ f32 unk54;
    /* 0x058 */ f32 unk58;
    /* 0x05C */ f32 unk5C;
    /* 0x060 */ f32 unk60;
    /* 0x064 */ s32 unk64;
    /* 0x068 */ s32 unk68;
    /* 0x06C */ s16 unk6C[3];
    /* 0x072 */ u8 unk72;
    /* 0x073 */ u8 pad73[0x19];
    /* 0x08C */ s32 unk8C;
    /* 0x090 */ f32 unk90;
    /* 0x094 */ u8 pad94[0x4];
    /* 0x098 */ f32 unk98;
    /* 0x09C */ f32 unk9C;
    /* 0x0A0 */ s32 unkA0;
    /* 0x0A4 */ s32 unkA4;
    /* 0x0A8 */ s32 unkA8;
    /* 0x0AC */ s32 unkAC;
    /* 0x0B0 */ u32 unkB0;
    /* 0x0B4 */ f32 unkB4;
    /* 0x0B8 */ f32 unkB8[2];
    /* 0x0C0 */ f32 unkC0[2];
    /* 0x0C8 */ f32 unkC8;
    /* 0x0CC */ f32 unkCC;
    /* 0x0D0 */ u8 padD0[0x4];
    /* 0x0D4 */ s16 unkD4;
    /* 0x0D6 */ s16 unkD6;
    /* 0x0D8 */ f32 unkD8;
    /* 0x0DC */ f32 unkDC;
    /* 0x0E0 */ s16 unkE0;
    /* 0x0E2 */ s16 unkE2;
    /* 0x0E4 */ s16 unkE4;
    /* 0x0E6 */ s16 unkE6;
    /* 0x0E8 */ s16 unkE8;
    /* 0x0EA */ s16 unkEA;
    /* 0x0EC */ s32 unkEC;
    /* 0x0F0 */ s32 unkF0;
    /* 0x0F4 */ s32 unkF4;
    /* 0x0F8 */ f32 unkF8[3];
    /* 0x104 */ s32 unk104;
    /* 0x108 */ s32 unk108;
    /* 0x10C */ f32 unk10C;
    /* 0x110 */ f32 unk110;
    /* 0x114 */ Unk80132ED0* unk114;
    /* 0x118 */ s32 unk118;
    /* 0x11C */ f32 unk11C[2];
    /* 0x124 */ f32 unk124[2];
    /* 0x12C */ BsFirstPSmoother unk12C[4];
    /* 0x19C */ s32 unk19C;
    /* 0x1A0 */ f32 unk1A0[3];
    /* 0x1AC */ f32 unk1AC[3];
    /* 0x1B8 */ f32 unk1B8[5];
    /* 0x1CC */ f32 unk1CC[4];
    /* 0x1DC */ f32 unk1DC;
    /* 0x1E0 */ f32 unk1E0;
    /* 0x1E4 */ f32 unk1E4;
    /* 0x1E8 */ f32 unk1E8[8];
    /* 0x208 */ f32 unk208;
    /* 0x20C */ f32 unk20C;
    /* 0x210 */ f32 unk210;
    /* 0x214 */ f32 unk214;
    /* 0x218 */ u8 unk218;
    /* 0x219 */ u8 unk219;
    /* 0x21C */ f32 unk21C;
    /* 0x220 */ f32 unk220;
    /* 0x224 */ f32 unk224;
    /* 0x228 */ f32 unk228;
    /* 0x22C */ u8 pad22C[0x4];
    /* 0x230 */ f32 unk230[6];
    /* 0x248 */ s16 unk248;
    /* 0x24C */ f32 unk24C;
    /* 0x250 */ f32 unk250;
    /* 0x254 */ BsFirstPLook unk254;
} BsFirstPState;

// The first-person state shares PlayerState 0x188 with other states; playerstate.h only types a prefix of it.
#define BSFIRSTP_STATE(self) ((BsFirstPState*)(self)->firstp)

typedef struct {
    /* 0x00 */ s16 asset;
    /* 0x02 */ s16 flags;
    /* 0x04 */ f32 duration;
} BsFirstPAnim;

typedef struct {
    /* 0x00 */ s16 asset;
    /* 0x04 */ f32 duration;
    /* 0x08 */ f32 maxDuration;
} BsFirstPWalkAnim;

typedef struct {
    /* 0x00 */ s16 id;
    /* 0x02 */ s16 volume;
    /* 0x04 */ f32 pitch;
} BsFirstPSfx;

typedef struct {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
} BsFirstPShot;

typedef struct {
    /* 0x00 */ f32 unk0;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
    /* 0x10 */ f32 unk10;
    /* 0x14 */ f32 unk14;
    /* 0x18 */ f32 unk18;
    /* 0x1C */ f32 unk1C;
    /* 0x20 */ f32 unk20;
    /* 0x24 */ f32 unk24;
    /* 0x28 */ s32 unk28;
    /* 0x2C */ s32 unk2C;
    /* 0x30 */ f32 unk30;
    /* 0x34 */ f32 unk34;
    /* 0x38 */ f32 unk38;
    /* 0x3C */ f32 unk3C;
    /* 0x40 */ f32 unk40;
    /* 0x44 */ f32 unk44;
    /* 0x48 */ f32 unk48;
} BsFirstPFormConfig;

typedef struct {
    /* 0x00 */ f32 unk0;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 unkC;
    /* 0x10 */ f32 unk10;
    /* 0x14 */ f32 unk14;
    /* 0x18 */ f32 unk18;
    /* 0x1C */ f32 unk1C;
    /* 0x20 */ f32 unk20;
    /* 0x24 */ f32 unk24;
    /* 0x28 */ f32 unk28;
    /* 0x2C */ f32 unk2C;
    /* 0x30 */ f32 unk30;
    /* 0x34 */ f32 unk34;
    /* 0x38 */ f32 unk38;
    /* 0x3C */ f32 unk3C;
    /* 0x40 */ f32 unk40;
    /* 0x44 */ f32 unk44;
    /* 0x48 */ f32 unk48;
    /* 0x4C */ f32 unk4C;
    /* 0x50 */ f32 unk50;
    /* 0x54 */ f32 unk54[8];
    /* 0x74 */ f32 unk74[6];
} BsFirstPPhysics;

void func_80807D48_bsfirstp(PlayerState*);
void func_8080800C_bsfirstp(PlayerState*);

void _bsfirstp_entrypoint_6();
void _bsfirstp_entrypoint_14(PlayerState*);
void _bsfirstp_entrypoint_27(PlayerState*);
void _bsfirstp_entrypoint_28(PlayerState*, PlayerState*);
void _bsfirstp_entrypoint_37(PlayerState*);

#endif
