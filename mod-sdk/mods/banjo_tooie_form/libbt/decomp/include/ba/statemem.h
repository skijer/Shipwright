#ifndef __BA_STATEMEM_H__
#define __BA_STATEMEM_H__

#include "../../../port/include/ultra64.h"

#include "playerstate.h"

void bastatemem_entrypoint_0(PlayerState *self, s32 size);
void bastatemem_entrypoint_1(PlayerState *self);
void bastatemem_entrypoint_2(PlayerState *self);
void bastatemem_entrypoint_3(PlayerState *self);

extern void _bastatemem_entrypoint_0(PlayerState *self, s32);
extern void _bastatemem_entrypoint_1(PlayerState *self);
void _bastatemem_entrypoint_2(PlayerState*);
void _bastatemem_entrypoint_3(PlayerState*);

#endif // __BA_STATEMEM_H__
