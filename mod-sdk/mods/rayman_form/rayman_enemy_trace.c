#include "rayman_enemy_trace.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#define TRACE_SUFFIX ".enemy_trace"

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
