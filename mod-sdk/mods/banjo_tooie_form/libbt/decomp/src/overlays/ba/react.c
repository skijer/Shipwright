#include "../../../../port/generated/entrypoints.h"
#undef _bareact_entrypoint_0
#define bareact_entrypoint_0 bareact_entrypoint_0_shared
#undef _bareact_entrypoint_1
#define bareact_entrypoint_1 bareact_entrypoint_1_shared
#undef _bareact_entrypoint_2
#define bareact_entrypoint_2 bareact_entrypoint_2_shared
#undef _bareact_entrypoint_3
#define bareact_entrypoint_3 bareact_entrypoint_3_shared
#undef _bareact_entrypoint_4
#define bareact_entrypoint_4 bareact_entrypoint_4_shared
#undef _bareact_entrypoint_5
#define bareact_entrypoint_5 bareact_entrypoint_5_shared

#include "../../../include/common.h"
#include "../../../include/ba/react.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"

extern BaReactEntry D_808000B0_bareact[];

static BaReact *bareact_get(PlayerState *self) {
    return self->react;
}

s32 bareact_entrypoint_0(void) {
    return sizeof(BaReact);
}

void bareact_entrypoint_1(PlayerState *self, s32 reaction_id) {
    BaReactEntry *entry;

    for (entry = D_808000B0_bareact; entry->id != 0; entry++) {
        if (entry->id == reaction_id) {
            bareact_get(self)->current = entry;
            return;
        }
    }
}

u8 bareact_entrypoint_2(PlayerState *self) {
    return bareact_get(self)->current->unk1;
}

f32 bareact_entrypoint_3(PlayerState *self) {
    return bareact_get(self)->current->unk4;
}

f32 bareact_entrypoint_4(PlayerState *self) {
    return bareact_get(self)->current->horizontalSpeed;
}

f32 bareact_entrypoint_5(PlayerState *self) {
    return bareact_get(self)->current->unk8;
}
