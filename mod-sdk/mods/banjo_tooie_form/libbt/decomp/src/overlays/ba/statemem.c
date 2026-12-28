#include "../../../../port/generated/entrypoints.h"
#undef _bastatemem_entrypoint_0
#define bastatemem_entrypoint_0 bastatemem_entrypoint_0_shared
#undef _bastatemem_entrypoint_1
#define bastatemem_entrypoint_1 bastatemem_entrypoint_1_shared
#undef _bastatemem_entrypoint_2
#define bastatemem_entrypoint_2 bastatemem_entrypoint_2_shared
#undef _bastatemem_entrypoint_3
#define bastatemem_entrypoint_3 bastatemem_entrypoint_3_shared

#include "../../../include/common.h"
#include "../../../include/ba/statemem.h"
#include "../../../include/bs.h"
#include "../../../include/core1/heap.h"

static void **bastatemem_get(PlayerState *self) {
    return &self->stateMemory;
}

void bastatemem_entrypoint_0(PlayerState *self, s32 size) {
    *bastatemem_get(self) = heap_alloc(size);
}

void bastatemem_entrypoint_1(PlayerState *self) {
    heap_free(*bastatemem_get(self));
    *bastatemem_get(self) = NULL;
}

void bastatemem_entrypoint_2(PlayerState *self) {}

void bastatemem_entrypoint_3(PlayerState *self) {
    *bastatemem_get(self) = NULL;
}
