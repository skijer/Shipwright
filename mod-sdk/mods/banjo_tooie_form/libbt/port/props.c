#include "generated/entrypoints.h"

#include <stdlib.h>

#include "port.h"

/*
 * The player's touch collider (Unk80132ED0) lives in the game's prop system, which libbt does
 * not run. A zeroed block keeps the player code's pointer reads valid; no props ever touch it.
 */
#define COLLIDER_BYTES 0x100

/* Spawns collidable, as func_800EBED4 does (bit 9 of word 0x28). */
Unk80132ED0* func_800EBFD4(f32* position, s32 kind, s32 flags)
{
    Unk80132ED0* collider = calloc(1, COLLIDER_BYTES);
    if (collider != NULL) {
        collider->unk28_9 = 1;
    }
    return collider;
}

void func_800EBFF4(Unk80132ED0* collider)
{
    free(collider);
}
