#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "port.h"
#include "../decomp/include/core2/1EA1270.h"

#if defined(_MSC_VER)

#endif

/*
 * Claw Clamber Boots trails without the game's map data: host paths stand in for the footprint splines
 * (core2/1EA1270, looked up by glsplinefind) and a start and an end marker per path for the footprint
 * props 0x16B (gccubesearch, gspropctrl). Touching a start marker sends the player message 0x58, as the
 * footprint prop's collider does; bashoessuck and the trot and Kazooie states take it from there.
 */
#define MAX_CLAMBER_PATHS 16
#define WALK_OFF_MARKER_PROP 0x16B
#define FOOTPRINT_TOUCH_MESSAGE 0x58
#define MARKER_SEARCH_RADIUS 150.0f
#define MARKER_TOUCH_RADIUS 40.0f
#define CLOSEST_POINT_SAMPLES_PER_SEGMENT 16
#define LANDING_HEADINGS 8
#define LANDING_DISTANCES 3
#define LANDING_FIRST_DISTANCE 30.0f
#define LANDING_DISTANCE_STEP 20.0f
#define LANDING_HEIGHT_RANGE 40.0f
#define LANDING_LIFT 2.0f
/* BS_STATE_* of decomp/include/bs/state.h. */
#define STATE_CLAMBER_IDLE 0x17B
#define STATE_CLAMBER 0x17C
#define STATE_KAZOOIE_CLAMBER_IDLE 0x187
#define STATE_KAZOOIE_CLAMBER 0x188

typedef struct ClamberMarker {
    Prop prop;
    f32 position[3];
} ClamberMarker;

typedef struct ClamberPath {
    bool isUsed;
    u32 pointCount;
    f32 points[BT_CLAMBER_PATH_MAX_POINTS][3];
    f32 distances[BT_CLAMBER_PATH_MAX_POINTS];
    ClamberMarker markers[2];
} ClamberPath;

s32 player_wearingClawClambers(PlayerState* self);
void player_getCoords(PlayerState* self, f32* position);
void func_8009AD44(PlayerState* self, f32* position);
s32 func_8009E7C8(PlayerState* self, s32 message);
s32 _bamovespline_entrypoint_4(PlayerState* self);
s32 bs_getCurrentState(PlayerState* self);
f32 time_getDelta(void);

static ClamberPath paths[MAX_CLAMBER_PATHS];

static f32 MeasureDistance(const f32 a[3], const f32 b[3])
{
    f32 x = a[0] - b[0];
    f32 y = a[1] - b[1];
    f32 z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

static void PlaceMarker(ClamberMarker* marker, const f32 position[3])
{
    memset(marker, 0, sizeof(*marker));
    marker->prop.PropID = WALK_OFF_MARKER_PROP;
    memcpy(marker->position, position, sizeof(marker->position));
    for (s32 axis = 0; axis < 3; axis++) {
        marker->prop.position[axis] = (s16)lroundf(position[axis]);
    }
}

static bool IsEndingUpward(const ClamberPath* path)
{
    const f32* last = path->points[path->pointCount - 1];
    const f32* before = path->points[path->pointCount - 2];
    f32 rise = last[1] - before[1];
    f32 run = sqrtf((last[0] - before[0]) * (last[0] - before[0]) + (last[2] - before[2]) * (last[2] - before[2]));
    return rise > run;
}

/* The floor next to the top of the climb, about as high as the trail's end: the ledge the trail leads onto. */
static bool FindLedgeLanding(const f32 top[3], f32 outLanding[3])
{
    for (s32 step = 0; step < LANDING_DISTANCES; step++) {
        f32 distance = LANDING_FIRST_DISTANCE + LANDING_DISTANCE_STEP * (f32)step;
        for (s32 heading = 0; heading < LANDING_HEADINGS; heading++) {
            f32 angle = (f32)heading * (6.2831853f / LANDING_HEADINGS);
            const f32 probe[3] = { top[0] + sinf(angle) * distance, top[1], top[2] + cosf(angle) * distance };
            CollisionHit hit;
            if (FindFloorBelow(probe, LANDING_HEIGHT_RANGE, &hit) && hit.position[1] > top[1] - LANDING_HEIGHT_RANGE) {
                memcpy(outLanding, hit.position, sizeof(f32) * 3);
                outLanding[1] += LANDING_LIFT;
                return true;
            }
        }
    }
    return false;
}

/*
 * A trail that ends climbing would leave the player hanging off the top edge, where the boots walk off and
 * fall; Tooie's trails run on over the edge, so one last point goes onto the ledge when there is one.
 */
static void AddLedgeLanding(ClamberPath* path)
{
    f32 landing[3];
    if (path->pointCount == BT_CLAMBER_PATH_MAX_POINTS || !IsEndingUpward(path)
        || !FindLedgeLanding(path->points[path->pointCount - 1], landing)) {
        return;
    }
    memcpy(path->points[path->pointCount], landing, sizeof(landing));
    path->pointCount++;
}

int32_t bt_add_clamber_path(const float (*points)[3], uint32_t pointCount)
{
    if (points == NULL || pointCount < 2 || pointCount > BT_CLAMBER_PATH_MAX_POINTS) {
        LogMessage(BT_LOG_WARNING, "bt_add_clamber_path: %u points (2..%d)", pointCount, BT_CLAMBER_PATH_MAX_POINTS);
        return -1;
    }
    for (int32_t pathId = 0; pathId < MAX_CLAMBER_PATHS; pathId++) {
        ClamberPath* path = &paths[pathId];
        if (path->isUsed) {
            continue;
        }
        path->isUsed = true;
        path->pointCount = pointCount;
        memcpy(path->points, points, sizeof(f32) * 3 * pointCount);
        AddLedgeLanding(path);
        path->distances[0] = 0.0f;
        for (u32 index = 1; index < path->pointCount; index++) {
            path->distances[index] = path->distances[index - 1] + MeasureDistance(path->points[index - 1], path->points[index]);
        }
        PlaceMarker(&path->markers[0], path->points[0]);
        PlaceMarker(&path->markers[1], path->points[path->pointCount - 1]);
        return pathId;
    }
    LogMessage(BT_LOG_WARNING, "bt_add_clamber_path: all %d paths are in use", MAX_CLAMBER_PATHS);
    return -1;
}

void bt_remove_clamber_path(int32_t pathId)
{
    if (pathId >= 0 && pathId < MAX_CLAMBER_PATHS) {
        paths[pathId].isUsed = false;
    }
}

void bt_clear_clamber_paths(void)
{
    memset(paths, 0, sizeof(paths));
}

static ClamberPath* FindPath(s32 pathId)
{
    return (pathId >= 0 && pathId < MAX_CLAMBER_PATHS && paths[pathId].isUsed) ? &paths[pathId] : NULL;
}

static f32 GetLength(const ClamberPath* path)
{
    return path->distances[path->pointCount - 1];
}

/* Progress runs 0..1 along the path's length; the segment holding it and the share of it reached. */
static u32 FindSegment(const ClamberPath* path, f32 progress, f32* outShare)
{
    f32 distance = fminf(fmaxf(progress, 0.0f), 1.0f) * GetLength(path);
    for (u32 index = 1; index < path->pointCount; index++) {
        f32 segmentLength = path->distances[index] - path->distances[index - 1];
        if (distance <= path->distances[index] || index == path->pointCount - 1) {
            *outShare = segmentLength > 0.0f ? (distance - path->distances[index - 1]) / segmentLength : 0.0f;
            *outShare = fminf(fmaxf(*outShare, 0.0f), 1.0f);
            return index - 1;
        }
    }
    *outShare = 0.0f;
    return 0;
}

/* func_800D7520: the spline a glsplinefind id names; the host path itself stands in for the game's spline. */
void* func_800D7520(s32 splineId)
{
    return FindPath(splineId);
}

void func_800C7A68(Unk800C7A68* spline, f32 progress, f32* point)
{
    const ClamberPath* path = (const ClamberPath*)spline;
    f32 share = 0.0f;
    if (path == NULL) {
        return;
    }
    u32 segment = FindSegment(path, progress, &share);
    for (s32 axis = 0; axis < 3; axis++) {
        point[axis] = path->points[segment][axis] + (path->points[segment + 1][axis] - path->points[segment][axis]) * share;
    }
}

/* Moves progress by speed (game units per second, negative goes back) for this frame, stopping at the ends. */
f32 func_800C7FD4(Unk800C7A68* spline, f32 progress, f32 speed)
{
    const ClamberPath* path = (const ClamberPath*)spline;
    if (path == NULL || GetLength(path) <= 0.0f) {
        return progress;
    }
    return fminf(fmaxf(progress + speed * time_getDelta() / GetLength(path), 0.0f), 1.0f);
}

/* The direction of travel along the path; the callers ignore the game's second output, its angles. */
void func_800C810C(Unk800C7A68* spline, f32 progress, f32 direction[3], f32 angles[3])
{
    const ClamberPath* path = (const ClamberPath*)spline;
    f32 share = 0.0f;
    if (path == NULL) {
        return;
    }
    u32 segment = FindSegment(path, progress, &share);
    f32 length = MeasureDistance(path->points[segment + 1], path->points[segment]);
    for (s32 axis = 0; axis < 3; axis++) {
        direction[axis] = length > 0.0f ? (path->points[segment + 1][axis] - path->points[segment][axis]) / length : 0.0f;
        angles[axis] = 0.0f;
    }
}

f32 func_800C82CC(Unk800C7A68* spline, f32 position[3])
{
    const ClamberPath* path = (const ClamberPath*)spline;
    if (path == NULL) {
        return 0.0f;
    }
    u32 sampleCount = (path->pointCount - 1) * CLOSEST_POINT_SAMPLES_PER_SEGMENT;
    f32 closestProgress = 0.0f;
    f32 closestDistance = INFINITY;
    for (u32 sample = 0; sample <= sampleCount; sample++) {
        f32 progress = (f32)sample / (f32)sampleCount;
        f32 point[3];
        func_800C7A68(spline, progress, point);
        f32 distance = MeasureDistance(point, position);
        if (distance < closestDistance) {
            closestDistance = distance;
            closestProgress = progress;
        }
    }
    return closestProgress;
}

static ClamberMarker* FindNearestMarker(const s32* propIds, const f32 position[3])
{
    ClamberMarker* nearest = NULL;
    f32 nearestDistance = MARKER_SEARCH_RADIUS;
    for (s32 pathId = 0; pathId < MAX_CLAMBER_PATHS; pathId++) {
        for (s32 end = 0; end < 2 && paths[pathId].isUsed; end++) {
            ClamberMarker* marker = &paths[pathId].markers[end];
            bool isWanted = false;
            for (const s32* id = propIds; *id > 0; id++) {
                isWanted = isWanted || *id == marker->prop.PropID;
            }
            f32 distance = MeasureDistance(marker->position, position);
            if (isWanted && distance < nearestDistance) {
                nearest = marker;
                nearestDistance = distance;
            }
        }
    }
    return nearest;
}

Prop* _gccubesearch_entrypoint_5(s32* propIds, f32 position[3])
{
    ClamberMarker* marker = FindNearestMarker(propIds, position);
    return marker != NULL ? &marker->prop : NULL;
}

Prop* _gccubesearch_entrypoint_1(s32 propId, f32 position[3])
{
    const s32 propIds[2] = { propId, 0 };
    return _gccubesearch_entrypoint_5((s32*)propIds, position);
}

/* Prop is the marker's first member, so a marker's prop pointer is the marker. */
void _gspropctrl_entrypoint_11(Prop* prop, f32 position[3])
{
    const ClamberMarker* marker = (const ClamberMarker*)prop;
    memcpy(position, marker->position, sizeof(marker->position));
}

/* glsplinefind: the path that starts at the marker. */
s32 _glsplinefind_entrypoint_3(f32* position)
{
    s32 nearestId = -1;
    f32 nearestDistance = MARKER_SEARCH_RADIUS;
    for (s32 pathId = 0; pathId < MAX_CLAMBER_PATHS; pathId++) {
        if (!paths[pathId].isUsed) {
            continue;
        }
        f32 distance = MeasureDistance(paths[pathId].points[0], position);
        if (distance < nearestDistance) {
            nearestId = pathId;
            nearestDistance = distance;
        }
    }
    return nearestId;
}

static bool IsInClamberState(PlayerState* player)
{
    switch (bs_getCurrentState(player)) {
        case STATE_CLAMBER_IDLE:
        case STATE_CLAMBER:
        case STATE_KAZOOIE_CLAMBER_IDLE:
        case STATE_KAZOOIE_CLAMBER:
            return true;
        default:
            return false;
    }
}

/* The spline mover keeps following its path until the shoes come off, so the player's state tells it apart. */
bool IsClambering(PlayerState* player)
{
    return player_wearingClawClambers(player) && _bamovespline_entrypoint_4(player) && IsInClamberState(player);
}

bool bt_banjo_is_clambering(const BtBanjo* banjo)
{
    return IsClambering(banjo->player);
}

/* The footprint prop's touch: once per step while the booted player stands on a path's first point. */
void TouchClamberPaths(PlayerState* player)
{
    f32 position[3];
    if (!player_wearingClawClambers(player) || IsClambering(player)) {
        return;
    }
    player_getCoords(player, position);
    for (s32 pathId = 0; pathId < MAX_CLAMBER_PATHS; pathId++) {
        if (!paths[pathId].isUsed || MeasureDistance(paths[pathId].points[0], position) > MARKER_TOUCH_RADIUS) {
            continue;
        }
        func_8009AD44(player, paths[pathId].points[0]);
        func_8009E7C8(player, FOOTPRINT_TOUCH_MESSAGE);
        return;
    }
}
