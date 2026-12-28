#include "generated/entrypoints.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "include/port_stubs.h"
#include "../decomp/include/memory.h"
#include "../decomp/include/core1/1E2B200.h"

void func_800DA048(void);
void func_800DA0B4(void);
void func_800DA0D8(void);
void func_800DA104(void);
void func_800D8F84(void);
void func_800A5AB0(void);
void transformation_setAllMaxHealth(void);

static BtHostCallbacks hostCallbacks;
static bool isEngineInitialized;
static PlayerState* activePlayer;
static float activeCameraYaw;

void bt_set_host_callbacks(const BtHostCallbacks* callbacks)
{
    if (callbacks == NULL) {
        memset(&hostCallbacks, 0, sizeof(hostCallbacks));
        return;
    }
    hostCallbacks = *callbacks;
}

const BtHostCallbacks* GetHostCallbacks(void)
{
    return &hostCallbacks;
}

void LogMessage(BtLogLevel level, const char* format, ...)
{
    if (hostCallbacks.log == NULL) {
        return;
    }
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);
    hostCallbacks.log(hostCallbacks.userData, level, message);
}

void libbt_report_stub(const char* name, int* isReported)
{
    static int traceMode = -1;
    if (traceMode < 0) {
        traceMode = getenv("LIBBT_TRACE_STUBS") != NULL;
    }
    if (*isReported && !traceMode) {
        return;
    }
    *isReported = 1;
    LogMessage(BT_LOG_DEBUG, "stub reached: %s", name);
}

/* Game-global state the player reads: save flags (abilities live there), the frame clock, the per-map player settings and health. */
void InitializeEngine(void)
{
    if (isEngineInitialized) {
        return;
    }
    isEngineInitialized = true;
    func_800DA048();
    func_800DA0B4();
    func_800DA0D8();
    func_800DA104();
    func_800D8F84();
    func_800A5AB0();
    transformation_setAllMaxHealth();
}

void SetActivePlayer(PlayerState* player, float cameraYaw)
{
    activePlayer = player;
    activeCameraYaw = cameraYaw;
}

PlayerState* GetActivePlayer(void)
{
    return activePlayer;
}

float GetCameraYaw(void)
{
    return activeCameraYaw;
}

/* Sizes are doubled: callers compute them from N64 struct sizes that grow natively. */
static size_t CalculateHeapBlockSize(s32 size)
{
    return (size_t)(size > 0 ? size : 1) * 2;
}

void* heap_alloc(s32 size)
{
    return calloc(1, CalculateHeapBlockSize(size));
}

void* heap_alloc_sided(s32 size, s32 allocSide)
{
    return heap_alloc(size);
}

void heap_free(void* memory)
{
    free(memory);
}

void* heap_realloc(void* memory, s32 size)
{
    return realloc(memory, CalculateHeapBlockSize(size));
}

/* The N64 heap compacts by moving blocks; the C heap never moves them. */
void* defrag(void* memory)
{
    return memory;
}

/* Map bounds used for the void-out check; the host world has none, so they are effectively infinite. */
#define MAP_BOUND 1000000

void func_800BED18(s32* minimum, s32* maximum)
{
    for (int axis = 0; axis < 3; axis++) {
        minimum[axis] = -MAP_BOUND;
        maximum[axis] = MAP_BOUND;
    }
}

/*
 * Camera-relative stick heading (core2/1EA3AA0). The ROM reads the yaw at offset 0x1C of the
 * active camera; libbt takes it from BtInput.cameraYaw instead.
 */
f32 func_800CAF00(f32* camera, f32 stickAngle)
{
    return ml_normalizeAngle_f(GetCameraYaw() + stickAngle + 90.0f);
}
