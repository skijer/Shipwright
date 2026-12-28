#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"
#include "../decomp/include/ba/flag.h"

/*
 * The player's ground probe (UNKfunc_800C68A0_ARG0, core2/1E9F060), the collide-and-slide step
 * of the player body (func_800D4584, core2/1EADCF0) and the geometry queries of the ledge grab,
 * all answered from the host collision.
 */
#define DEFAULT_STEP_HEIGHT 30.0f
#define GROUND_SNAP_SHARE_OF_STEP 0.5f
#define LANDING_TOLERANCE 2.0f
#define LEDGE_SEARCH_RISE 100.0f
#define LEDGE_DROP_PROBE_OFFSET 2.0f
#define LEDGE_DROP_TOLERANCE 5.0f
#define MAX_STRETCH_SHARE_OF_RADIUS 0.75f
#define MAX_MOVE_STRETCHES 16

extern f32 D_801258AC;

s32 player_isGrounded(PlayerState* self);
void player_getCoords(PlayerState* self, f32* position);

static float stepHeight = DEFAULT_STEP_HEIGHT;

void bt_set_step_height(float height)
{
    stepHeight = height > 0.0f ? height : 0.0f;
}

static float GetGroundSnapDistance(void)
{
    return stepHeight * GROUND_SNAP_SHARE_OF_STEP;
}

UNKfunc_800C68A0_ARG0* func_800C5A38(void)
{
    UNKfunc_800C68A0_ARG0* probe = calloc(1, sizeof(UNKfunc_800C68A0_ARG0) + 0x40);
    probe->unk70 = D_801258AC;
    probe->unk74 = D_801258AC;
    probe->unk64[1] = 1.0f;
    return probe;
}

static void UpdateProbeFloor(UNKfunc_800C68A0_ARG0* probe, const float position[3], const CollisionHit* floor)
{
    memcpy(probe->unk4C, position, sizeof(probe->unk4C));
    if (floor == NULL) {
        probe->unk70 = D_801258AC;
        probe->unk64[0] = 0.0f;
        probe->unk64[1] = 1.0f;
        probe->unk64[2] = 0.0f;
        probe->unk7C = 0;
        return;
    }
    probe->unk70 = floor->position[1];
    memcpy(probe->unk64, floor->normal, sizeof(probe->unk64));
    memcpy(probe->unk1C, floor->triangle->vertices, sizeof(probe->unk1C));
    /* Hosts light the player themselves: white floor colours leave bsfirstp's floor shading (func_80808148) neutral. */
    memset(probe->unk40, 0xFF, sizeof(probe->unk40));
    probe->unk7C = (s32)floor->triangle->material;
}

static void UpdateProbeWater(UNKfunc_800C68A0_ARG0* probe, const float position[3])
{
    float surfaceHeight;
    float probePoint[3] = { position[0], position[1] - 1000.0f, position[2] };
    if (IsInsideWater(probePoint, &surfaceHeight)) {
        probe->unk74 = surfaceHeight;
        probe->unk8F = 1;
        return;
    }
    probe->unk74 = D_801258AC;
    probe->unk8F = 0;
}

static void RememberContact(ba_unknown_94_s* body, const CollisionHit* contact)
{
    memcpy(body->unk44, contact->normal, sizeof(body->unk44));
    memcpy(body->unk20, contact->triangle->vertices, sizeof(body->unk20));
}

/* The stepped player's host body scale; the body of any other player keeps its size. */
static float GetBodyScale(const ba_unknown_94_s* body)
{
    PlayerState* player = GetActivePlayer();
    return player != NULL && player->unk94 == body ? GetPlayerBodyScale(player) : 1.0f;
}

/*
 * A body that moves further than its radius in a frame can land past a thin wall and be pushed out of its far
 * side, so such a move is walked in stretches shorter than the radius, each pushed out of the walls it reaches.
 */
static bool PushOutOfWallsAlongMove(const float previous[3], float position[3], float radius, float height,
                                    float stepTopHeight, CollisionHit* outWall)
{
    float move[3] = { position[0] - previous[0], position[1] - previous[1], position[2] - previous[2] };
    float flatDistance = sqrtf(move[0] * move[0] + move[2] * move[2]);
    if (radius <= 0.0f || flatDistance <= radius) {
        return PushOutOfWalls(position, radius, height, stepTopHeight, outWall);
    }
    int stretchCount = (int)ceilf(flatDistance / (radius * MAX_STRETCH_SHARE_OF_RADIUS));
    if (stretchCount > MAX_MOVE_STRETCHES) {
        stretchCount = MAX_MOVE_STRETCHES;
    }
    bool isTouching = false;
    float reached[3] = { previous[0], previous[1], previous[2] };
    for (int stretch = 0; stretch < stretchCount; stretch++) {
        for (int axis = 0; axis < 3; axis++) {
            reached[axis] += move[axis] / stretchCount;
        }
        isTouching |= PushOutOfWalls(reached, radius, height, stepTopHeight, outWall);
    }
    memcpy(position, reached, sizeof(reached));
    return isTouching;
}

/* Assumes body->unk4/unk8 hold the body height and radius (set by func_800959C8). */
void func_800D4584(ba_unknown_94_s* body, f32* previous, f32* position, f32* delta)
{
    bool wasGrounded = body->unk56 != 0;
    CollisionHit wall;
    /* Gravity has already pulled position below the floor this frame; steps count from where the feet stood. */
    float stepTopHeight = wasGrounded ? fmaxf(previous[1], position[1]) + stepHeight : -INFINITY;
    float bodyScale = GetBodyScale(body);
    float bodyHeight = body->unk4 * bodyScale;
    float bodyRadius = body->unk8 * bodyScale;
    body->unk55 = PushOutOfWallsAlongMove(previous, position, bodyRadius, bodyHeight, stepTopHeight, &wall) ? 1 : 0;

    CollisionHit ceiling;
    if (delta[1] > 0.0f && FindCeilingAbove(position, bodyHeight, &ceiling)) {
        position[1] = ceiling.position[1] - bodyHeight;
    }

    /* The game's ground probe (func_800C6060) casts from unk78 above the feet, so a body left just inside a floor's top, as a ledge climb's root motion does, stands on it. */
    float landingRise = delta[1] <= 0.0f ? fmaxf(LANDING_TOLERANCE, body->unk0->unk78) : LANDING_TOLERANCE;
    float rise = (previous[1] > position[1] ? previous[1] - position[1] : 0.0f) + (wasGrounded ? stepHeight : landingRise);
    CollisionHit floor;
    bool hasFloor = FindFloorBelow(position, rise, &floor);
    bool isGrounded = false;
    if (hasFloor && position[1] <= floor.position[1]) {
        isGrounded = true;
    } else if (hasFloor && wasGrounded && delta[1] <= 0.0f && position[1] - floor.position[1] <= GetGroundSnapDistance()) {
        isGrounded = true;
    }
    if (isGrounded) {
        position[1] = floor.position[1];
        RememberContact(body, &floor);
    }
    if (body->unk55) {
        RememberContact(body, &wall);
    }
    body->unk54 = isGrounded ? 1 : 0;
    body->unk56 = isGrounded ? 1 : 0;
    body->unk50 = NULL;

    CollisionHit floorBelow;
    UpdateProbeFloor(body->unk0, position, FindFloorBelow(position, 1.0f, &floorBelow) ? &floorBelow : NULL);
    UpdateProbeWater(body->unk0, position);
}

/* Segment cast: on a hit, `end` becomes the hit point and `normal` the surface normal. */
s32 func_800C6A7C(f32* start, f32* end, f32* normal, s32 flags)
{
    CollisionHit hit;
    if (!CastCollisionRay(start, end, &hit)) {
        return 0;
    }
    memcpy(end, hit.position, sizeof(hit.position));
    memcpy(normal, hit.normal, sizeof(hit.normal));
    return 1;
}

/* Sphere overlap: `normal` receives the normal of the first overlapping surface. */
s32 func_800C6C94(f32* center, f32 radius, f32* normal, s32 flags)
{
    CollisionHit hit;
    if (!FindSphereContact(center, radius, &hit)) {
        return 0;
    }
    memcpy(normal, hit.normal, sizeof(hit.normal));
    return 1;
}

typedef struct LedgeSearch {
    float origin[3];
    float direction[3];
    float minHeight;
    float maxHeight;
    float nearestDistance;
    bool hasHit;
    float normal[3];
    float hit[3];
} LedgeSearch;

/* An edge is a ledge when the ground just beyond it is clearly lower than the edge. */
static bool IsDropOffEdge(const float point[3], const float outward[3])
{
    float beyond[3] = {
        point[0] + outward[0] * LEDGE_DROP_PROBE_OFFSET,
        point[1],
        point[2] + outward[2] * LEDGE_DROP_PROBE_OFFSET,
    };
    CollisionHit floor;
    if (!FindFloorBelow(beyond, 0.0f, &floor)) {
        return true;
    }
    return floor.position[1] < point[1] - LEDGE_DROP_TOLERANCE;
}

/* Port of func_800967C8: intersects the horizontal search ray with one floor edge. */
static void TestLedgeEdge(const float start[3], const float end[3], void* context)
{
    LedgeSearch* search = context;
    float edge[3] = { end[0] - start[0], end[1] - start[1], end[2] - start[2] };
    float flatLength = sqrtf(edge[0] * edge[0] + edge[2] * edge[2]);
    if (flatLength < 1e-4f) {
        return;
    }
    float outward[3] = { -edge[2] / flatLength, 0.0f, edge[0] / flatLength };
    float approach = search->direction[0] * outward[0] + search->direction[2] * outward[2];
    if (approach >= 0.0f) {
        return;
    }
    float edgePlane = outward[0] * start[0] + outward[2] * start[2];
    float originPlane = outward[0] * search->origin[0] + outward[2] * search->origin[2];
    if (originPlane < edgePlane) {
        return;
    }
    float t = (edgePlane - originPlane) / approach;
    float hit[3];
    for (int axis = 0; axis < 3; axis++) {
        hit[axis] = search->origin[axis] + search->direction[axis] * t;
    }
    float along = ((hit[0] - start[0]) * edge[0] + (hit[2] - start[2]) * edge[2]) / (flatLength * flatLength);
    if (along < 0.0f || along > 1.0f) {
        return;
    }
    hit[1] = start[1] + edge[1] * along;
    if (hit[1] < search->minHeight || hit[1] > search->maxHeight || !IsDropOffEdge(hit, outward)) {
        return;
    }
    float distance = fabsf(t) * sqrtf(search->direction[0] * search->direction[0] + search->direction[2] * search->direction[2]);
    if (search->hasHit && distance >= search->nearestDistance) {
        return;
    }
    search->hasHit = true;
    search->nearestDistance = distance;
    memcpy(search->normal, outward, sizeof(search->normal));
    memcpy(search->hit, hit, sizeof(search->hit));
}

/*
 * Port of func_80096ACC (core2/1E6F080): the nearest ledge edge crossed by the segment
 * from -> to. Writes the crossing point at the edge's height and the edge's outward normal.
 */
s32 func_80096ACC(f32* from, f32* to, f32* outPoint, f32* outNormal)
{
    LedgeSearch search = { 0 };
    for (int axis = 0; axis < 3; axis++) {
        search.origin[axis] = from[axis];
        search.direction[axis] = to[axis] - from[axis];
    }
    search.minHeight = fminf(from[1], to[1]);
    search.maxHeight = fmaxf(from[1], to[1]) + LEDGE_SEARCH_RISE;
    ForEachGrabbableFloorEdge(TestLedgeEdge, &search);
    if (!search.hasHit) {
        return 0;
    }
    memcpy(outPoint, search.hit, sizeof(search.hit));
    memcpy(outNormal, search.normal, sizeof(search.normal));
    return 1;
}

/* The game's pad objects set these flags while stood on; the body update clears them every frame. */
void ApplyStandingSurfaceFlags(PlayerState* player)
{
    BtBanjo* banjo = FindBanjo(player);
    const bool isTouchingSpringPad = banjo != NULL && banjo->isTouchingSpringPad;
    if (banjo != NULL) {
        banjo->isTouchingSpringPad = false;
    }
    if (!player_isGrounded(player)) {
        return;
    }
    if (isTouchingSpringPad) {
        baflag_set(player, BA_FLAG_2_ON_SPRING_PAD);
    }
    float position[3];
    player_getCoords(player, position);
    CollisionHit floor;
    const float snapDistance = GetGroundSnapDistance();
    if (!FindFloorBelow(position, snapDistance, &floor) || position[1] - floor.position[1] > snapDistance) {
        return;
    }
    if (floor.triangle->surfaceFlags & BT_SURFACE_SHOCK_SPRING_PAD) {
        baflag_set(player, BA_FLAG_2_ON_SPRING_PAD);
    }
    if (floor.triangle->surfaceFlags & BT_SURFACE_FLIGHT_PAD) {
        baflag_set(player, BA_FLAG_1_ON_FLIGHT_PAD);
    }
}

void bt_banjo_touch_shock_spring_pad(BtBanjo* banjo)
{
    if (banjo != NULL) {
        banjo->isTouchingSpringPad = true;
    }
}
