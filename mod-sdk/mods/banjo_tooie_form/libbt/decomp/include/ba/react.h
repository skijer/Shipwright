#ifndef __BA_REACT_H__
#define __BA_REACT_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

typedef struct ba_react_entry_s {
    /* 0x00 */ u8 id;
    /* 0x01 */ u8 unk1;
    /* 0x04 */ f32 unk4;
    /* 0x08 */ f32 unk8;
    /* 0x0C */ f32 horizontalSpeed;
} BaReactEntry;

typedef struct ba_react_s {
    /* 0x00 */ BaReactEntry *current;
} BaReact;

s32 bareact_entrypoint_0(void);
void bareact_entrypoint_1(PlayerState *self, s32 reaction_id);
u8 bareact_entrypoint_2(PlayerState *self);
f32 bareact_entrypoint_3(PlayerState *self);
f32 bareact_entrypoint_4(PlayerState *self);
f32 bareact_entrypoint_5(PlayerState *self);

void _bareact_entrypoint_1(PlayerState *self, s32);
s32 _bareact_entrypoint_2(PlayerState*);
f32 _bareact_entrypoint_3(PlayerState *self);
f32 _bareact_entrypoint_4(PlayerState *self);
f32 _bareact_entrypoint_5(PlayerState *self);

#endif // __BA_REACT_H__
