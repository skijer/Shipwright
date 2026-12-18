#include "rayman_limb_trace.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rayman_link_skeleton.h"
#include "rayman_parts.h"

#define TRACE_SUFFIX ".limb_trace"
#define RESOURCE_PREFIX "__OTR__"

static const int32_t kTracedLimbs[] = { PLAYER_LIMB_R_HAND, PLAYER_LIMB_L_HAND, PLAYER_LIMB_R_FOOT, PLAYER_LIMB_L_FOOT };

// Signed mods may not open files: trace output exists only in tester builds configured with RAYMAN_TRACE_FILES.
static FILE* OpenTrace(void) {
#ifdef RAYMAN_TRACE_FILES
    static FILE* sTrace;
    static bool sIsTried;
    const char* testerLog = getenv("RAYMAN_TESTER_LOG");
    char path[512];

    if (sIsTried) {
        return sTrace;
    }
    sIsTried = true;
    if (testerLog == NULL) {
        return NULL;
    }
    snprintf(path, sizeof(path), "%s%s", testerLog, TRACE_SUFFIX);
    sTrace = fopen(path, "w");
    return sTrace;
#else
    return NULL;
#endif
}

bool RaymanLimbTrace_IsOn(void) {
    return OpenTrace() != NULL;
}

// SoH keeps an animation as its resource path; anything else is printed as a pointer.
static void WriteAnimation(FILE* trace, const char* label, const SkelAnime* skelAnime) {
    const char* name = (const char*)skelAnime->animation;

    if (name != NULL && strncmp(name, RESOURCE_PREFIX, strlen(RESOURCE_PREFIX)) == 0) {
        fprintf(trace, " %s %s %.2f", label, strrchr(name, '/') + 1, skelAnime->curFrame);
    } else {
        fprintf(trace, " %s %p %.2f", label, skelAnime->animation, skelAnime->curFrame);
    }
}

static void WriteMatrix(FILE* trace, const RaymanMatrix* matrix) {
    for (int32_t row = 0; row < 3; row++) {
        for (int32_t column = 0; column < 4; column++) {
            fprintf(trace, " %.5f", matrix->m[row][column]);
        }
    }
}

void RaymanLimbTrace_LogPose(PlayState* play, Player* player, const RaymanPose* pose, int16_t yaw) {
    static RaymanLinkLimbs sLimbs;
    FILE* trace = OpenTrace();

    if (trace == NULL || !RaymanLinkSkeleton_GetCurrent(play, player, &sLimbs)) {
        return;
    }
    fprintf(trace, "F %u", play->gameplayFrames);
    WriteAnimation(trace, "anim", &player->skelAnime);
    WriteAnimation(trace, "upper", &player->upperSkelAnime);
    fprintf(trace, " adult %d pos %.3f %.3f %.3f linkYaw %d shownYaw %d st1 %08X st2 %08X hands %d %d\n",
            LINK_IS_ADULT, player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z,
            player->actor.shape.rot.y, yaw, player->stateFlags1, player->stateFlags2, player->leftHandType,
            player->rightHandType);
    for (int32_t index = 0; index < ARRAY_COUNT(kTracedLimbs); index++) {
        fprintf(trace, "L %d", kTracedLimbs[index]);
        WriteMatrix(trace, &sLimbs.limb[kTracedLimbs[index]]);
        fputc('\n', trace);
    }
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];

        if (RaymanParts_GetGroup(object) < RAYMAN_PART_RIGHT_HAND || !RaymanParts_IsAnchor(object)) {
            continue;
        }
        fprintf(trace, "P %d %d", RaymanParts_GetGroup(object), object);
        WriteMatrix(trace, &pose->world[channel]);
        fputc('\n', trace);
    }
    fflush(trace);
}

void RaymanLimbTrace_LogDrawnLimb(PlayState* play, int32_t limb, Vec3f origin) {
    FILE* trace = OpenTrace();
    MtxF matrix;

    if (trace == NULL) {
        return;
    }
    Matrix_Get(&matrix);
    fprintf(trace, "R %u %d %.4f %.4f %.4f", play->gameplayFrames, limb, origin.x, origin.y, origin.z);
    for (int32_t column = 0; column < 3; column++) {
        for (int32_t row = 0; row < 3; row++) {
            fprintf(trace, " %.6f", matrix.mf[column][row]);
        }
    }
    fputc('\n', trace);
    fflush(trace);
}
