#ifndef __BA_PRELOAD_H__
#define __BA_PRELOAD_H__

#include "../common.h"
#include "playerstate.h"
#include "../transformations.h"

typedef struct {
    /* 0x00 */ s16 model;
    /* 0x02 */ s16 extraModel;
} BaPreloadModels;

void func_80800000_bapreload(PlayerState *self, s32 transformation, s16 *model_id, s16 *extra_model_id);
void bapreload_entrypoint_0(PlayerState *self, s32 transformation, s16 *model_id, s16 *extra_model_id);
s16 bapreload_entrypoint_1(s32 transformation, s32 *is_dragon);

void _bapreload_entrypoint_0(PlayerState*, enum transform_e, s16*, s16*);

#endif
