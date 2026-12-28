#include "../../shim/libbk_build.h"
// BK's common particles: only the two eggs leave the player code, queued for the host to fly.
#include "../../shim/ultra64.h"
#include "../../include/functions.h"
#include "../../include/variables.h"
#include "../../include/core2/commonParticle.h"
#include "libbk.h"

#define EGG_QUEUE_MAX 8

static LibBkEgg sEggs[EGG_QUEUE_MAX];
static int32_t sEggCount;

int commonParticle_new(enum common_particle_e particle_id, int arg1) {
    if (sEggCount == EGG_QUEUE_MAX) {
        return 0;
    }
    if (particle_id == COMMON_PARTICLE_1_EGG_HEAD) {
        sEggs[sEggCount++] = LIBBK_EGG_FORWARD;
    } else if (particle_id == COMMON_PARTICLE_4_EGG_ASS) {
        sEggs[sEggCount++] = LIBBK_EGG_BACKWARD;
    }
    return 0;
}

int32_t LibBk_TakeEggs(LibBkEgg* eggs, int32_t capacity) {
    const int32_t count = (sEggCount < capacity) ? sEggCount : capacity;

    for (int32_t index = 0; index < count; index++) {
        eggs[index] = sEggs[index];
    }
    sEggCount = 0;
    return count;
}
