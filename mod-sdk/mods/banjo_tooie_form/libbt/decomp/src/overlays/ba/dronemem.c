#include "../../../../port/generated/entrypoints.h"
#undef _badronemem_entrypoint_0
#define badronemem_entrypoint_0 badronemem_entrypoint_0_shared
#undef _badronemem_entrypoint_1
#define badronemem_entrypoint_1 badronemem_entrypoint_1_shared
#undef _badronemem_entrypoint_2
#define badronemem_entrypoint_2 badronemem_entrypoint_2_shared
#undef _badronemem_entrypoint_3
#define badronemem_entrypoint_3 badronemem_entrypoint_3_shared

#include "../../../include/ba/dronemem.h"
#include "../../../include/bs.h"
#include "../../../include/core1/heap.h"

static void **badronemem_get(PlayerState *self) {
    return &self->unk18C.droneMemory;
}

void badronemem_entrypoint_0(PlayerState *self, s32 size) {
    *badronemem_get(self) = heap_alloc(size);
}

void badronemem_entrypoint_1(PlayerState *self) {
    heap_free(*badronemem_get(self));
    *badronemem_get(self) = NULL;
}

void badronemem_entrypoint_2(PlayerState *self) {}

void badronemem_entrypoint_3(PlayerState *self) {
    *badronemem_get(self) = NULL;
}
