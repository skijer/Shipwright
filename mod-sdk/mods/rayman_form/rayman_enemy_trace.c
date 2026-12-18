#include "rayman_enemy_trace.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define TRACE_SUFFIX ".enemy_trace"

static FILE* OpenTrace(void) {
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
}

void RaymanEnemyTrace_Log(PlayState* play, const char* format, ...) {
    FILE* trace = OpenTrace();
    va_list args;

    if (trace == NULL) {
        return;
    }
    fprintf(trace, "F %u ", play->gameplayFrames);
    va_start(args, format);
    vfprintf(trace, format, args);
    va_end(args);
    fputc('\n', trace);
    fflush(trace);
}
