#include "../port/generated/entrypoints.h"

#include <math.h>

#include "bk_form_hooks.h"

#define BS_CROC_BITE 0x6E
#define DEGREES_TO_RADIANS (3.14159265f / 180.0f)
/* Model 0x374's jaws through ASSET_122_ANIM_BSCROC_BITE at model scale 1: ahead of the feet, above them, their reach. */
#define JAWS_AHEAD 55.0f
#define JAWS_HEIGHT 45.0f
#define JAWS_RADIUS 35.0f

/* bscroc_bite_init raises the croc's bite hitbox (HITBOX_9_CROC_BITE) for all three snaps, until bscroc_bite_end. */
static uint32_t AppendBiteSphere(const BtBanjo* banjo, const LibBkState* state, BtHitSphere* outSpheres,
                                 uint32_t capacity)
{
    if (capacity == 0 || state->action != BS_CROC_BITE) {
        return 0;
    }
    float scale = GetPlayerBodyScale(banjo->player) * state->modelScale;
    float yawRadians = state->yaw * DEGREES_TO_RADIANS;
    BtHitSphere* jaws = &outSpheres[0];
    jaws->hitType = BT_HIT_CROC_BITE;
    jaws->position[0] = state->position[0] + sinf(yawRadians) * JAWS_AHEAD * scale;
    jaws->position[1] = state->position[1] + JAWS_HEIGHT * scale;
    jaws->position[2] = state->position[2] + cosf(yawRadians) * JAWS_AHEAD * scale;
    jaws->radius = JAWS_RADIUS * scale;
    return 1;
}

const BkFormHooks bkCrocodileHooks = { .appendHitSpheres = AppendBiteSphere };
