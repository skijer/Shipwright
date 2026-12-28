#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "port.h"

/*
 * Host-backed replacement of the game's collision queries. The world is the static triangle
 * list given to bt_set_static_collision; surfaces are classified by their normal like the
 * game's own floors, walls and ceilings.
 */
#define FLOOR_MIN_NORMAL_Y 0.5f
#define CEILING_MAX_NORMAL_Y -0.5f
#define NO_SURFACE_HEIGHT -19000.0f

typedef struct WorldTriangle {
    BtTriangle source;
    float normal[3];
    float minBounds[3];
    float maxBounds[3];
} WorldTriangle;

static WorldTriangle* worldTriangles;
static uint32_t worldTriangleCount;

static void SubtractVectors(const float a[3], const float b[3], float out[3])
{
    out[0] = a[0] - b[0];
    out[1] = a[1] - b[1];
    out[2] = a[2] - b[2];
}

static void CrossVectors(const float a[3], const float b[3], float out[3])
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float DotVectors(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void PrepareTriangle(WorldTriangle* triangle)
{
    const float (*vertices)[3] = (const float (*)[3])triangle->source.vertices;
    float edgeA[3];
    float edgeB[3];
    SubtractVectors(vertices[1], vertices[0], edgeA);
    SubtractVectors(vertices[2], vertices[0], edgeB);
    CrossVectors(edgeA, edgeB, triangle->normal);
    float length = sqrtf(DotVectors(triangle->normal, triangle->normal));
    for (int axis = 0; axis < 3; axis++) {
        triangle->normal[axis] = length > 0.0f ? triangle->normal[axis] / length : 0.0f;
        triangle->minBounds[axis] = fminf(vertices[0][axis], fminf(vertices[1][axis], vertices[2][axis]));
        triangle->maxBounds[axis] = fmaxf(vertices[0][axis], fmaxf(vertices[1][axis], vertices[2][axis]));
    }
}

void bt_set_static_collision(const BtTriangle* triangles, uint32_t triangleCount)
{
    free(worldTriangles);
    worldTriangles = NULL;
    worldTriangleCount = 0;
    if (triangleCount == 0) {
        return;
    }
    worldTriangles = calloc(triangleCount, sizeof(WorldTriangle));
    for (uint32_t index = 0; index < triangleCount; index++) {
        worldTriangles[index].source = triangles[index];
        PrepareTriangle(&worldTriangles[index]);
    }
    worldTriangleCount = triangleCount;
}

uint32_t GetStaticTriangleCount(void)
{
    return worldTriangleCount;
}

const BtTriangle* GetStaticTriangle(uint32_t index)
{
    return &worldTriangles[index].source;
}

/* Water triangles only mark the surface; the player passes through them. */
static bool IsSolid(const WorldTriangle* triangle)
{
    return !(triangle->source.surfaceFlags & BT_SURFACE_WATER);
}

static bool IsFloor(const WorldTriangle* triangle)
{
    return IsSolid(triangle) && triangle->normal[1] >= FLOOR_MIN_NORMAL_Y;
}

static bool IsCeiling(const WorldTriangle* triangle)
{
    return IsSolid(triangle) && triangle->normal[1] <= CEILING_MAX_NORMAL_Y;
}

static bool IsWall(const WorldTriangle* triangle)
{
    return IsSolid(triangle) && !IsFloor(triangle) && !IsCeiling(triangle);
}

static bool IsInsideTriangleXZ(const WorldTriangle* triangle, float x, float z)
{
    const float (*v)[3] = (const float (*)[3])triangle->source.vertices;
    float sign0 = (v[1][0] - v[0][0]) * (z - v[0][2]) - (v[1][2] - v[0][2]) * (x - v[0][0]);
    float sign1 = (v[2][0] - v[1][0]) * (z - v[1][2]) - (v[2][2] - v[1][2]) * (x - v[1][0]);
    float sign2 = (v[0][0] - v[2][0]) * (z - v[2][2]) - (v[0][2] - v[2][2]) * (x - v[2][0]);
    bool hasNegative = sign0 < 0.0f || sign1 < 0.0f || sign2 < 0.0f;
    bool hasPositive = sign0 > 0.0f || sign1 > 0.0f || sign2 > 0.0f;
    return !(hasNegative && hasPositive);
}

static float CalculatePlaneHeight(const WorldTriangle* triangle, float x, float z)
{
    const float* origin = triangle->source.vertices[0];
    const float* n = triangle->normal;
    return origin[1] - (n[0] * (x - origin[0]) + n[2] * (z - origin[2])) / n[1];
}

static void FillHit(const WorldTriangle* triangle, float x, float y, float z, CollisionHit* outHit)
{
    if (outHit == NULL) {
        return;
    }
    outHit->position[0] = x;
    outHit->position[1] = y;
    outHit->position[2] = z;
    memcpy(outHit->normal, triangle->normal, sizeof(outHit->normal));
    outHit->triangle = &triangle->source;
}

bool FindFloorBelow(const float position[3], float maxRise, CollisionHit* outHit)
{
    const WorldTriangle* best = NULL;
    float bestHeight = NO_SURFACE_HEIGHT;
    float limit = position[1] + maxRise;
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        if (!IsFloor(triangle) || !IsInsideTriangleXZ(triangle, position[0], position[2])) {
            continue;
        }
        float height = CalculatePlaneHeight(triangle, position[0], position[2]);
        if (height <= limit && height > bestHeight) {
            bestHeight = height;
            best = triangle;
        }
    }
    if (best == NULL) {
        return false;
    }
    FillHit(best, position[0], bestHeight, position[2], outHit);
    return true;
}

bool FindCeilingAbove(const float position[3], float maxRise, CollisionHit* outHit)
{
    const WorldTriangle* best = NULL;
    float bestHeight = position[1] + maxRise;
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        if (!IsCeiling(triangle) || !IsInsideTriangleXZ(triangle, position[0], position[2])) {
            continue;
        }
        float height = CalculatePlaneHeight(triangle, position[0], position[2]);
        if (height >= position[1] && height < bestHeight) {
            bestHeight = height;
            best = triangle;
        }
    }
    if (best == NULL) {
        return false;
    }
    FillHit(best, position[0], bestHeight, position[2], outHit);
    return true;
}

static const WorldTriangle* FindWaterSurfaceAbove(const float position[3], float* outSurfaceHeight)
{
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        if (!(triangle->source.surfaceFlags & BT_SURFACE_WATER) || !IsInsideTriangleXZ(triangle, position[0], position[2])) {
            continue;
        }
        float height = CalculatePlaneHeight(triangle, position[0], position[2]);
        if (position[1] <= height) {
            *outSurfaceHeight = height;
            return triangle;
        }
    }
    return NULL;
}

bool IsInsideWater(const float position[3], float* outSurfaceHeight)
{
    return FindWaterSurfaceAbove(position, outSurfaceHeight) != NULL;
}

bool IsInsideIcyWater(const float position[3])
{
    float surfaceHeight;
    const WorldTriangle* surface = FindWaterSurfaceAbove(position, &surfaceHeight);
    return surface != NULL && (surface->source.surfaceFlags & BT_SURFACE_ICY_WATER);
}

/* Möller–Trumbore against every triangle; reports the nearest hit along the segment. */
bool CastCollisionRay(const float from[3], const float to[3], CollisionHit* outHit)
{
    float direction[3];
    SubtractVectors(to, from, direction);
    float nearest = 1.0f;
    const WorldTriangle* best = NULL;
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        if (!IsSolid(triangle)) {
            continue;
        }
        const float (*v)[3] = (const float (*)[3])triangle->source.vertices;
        float edgeA[3];
        float edgeB[3];
        float p[3];
        SubtractVectors(v[1], v[0], edgeA);
        SubtractVectors(v[2], v[0], edgeB);
        CrossVectors(direction, edgeB, p);
        float determinant = DotVectors(edgeA, p);
        if (fabsf(determinant) < 1e-6f) {
            continue;
        }
        float inverse = 1.0f / determinant;
        float t[3];
        SubtractVectors(from, v[0], t);
        float u = DotVectors(t, p) * inverse;
        if (u < 0.0f || u > 1.0f) {
            continue;
        }
        float q[3];
        CrossVectors(t, edgeA, q);
        float w = DotVectors(direction, q) * inverse;
        if (w < 0.0f || u + w > 1.0f) {
            continue;
        }
        float distance = DotVectors(edgeB, q) * inverse;
        if (distance >= 0.0f && distance <= nearest) {
            nearest = distance;
            best = triangle;
        }
    }
    if (best == NULL) {
        return false;
    }
    FillHit(best, from[0] + direction[0] * nearest, from[1] + direction[1] * nearest, from[2] + direction[2] * nearest, outHit);
    return true;
}

static void FindClosestPointOnTriangle(const float point[3], const float (*v)[3], float out[3])
{
    float ab[3];
    float ac[3];
    float ap[3];
    SubtractVectors(v[1], v[0], ab);
    SubtractVectors(v[2], v[0], ac);
    SubtractVectors(point, v[0], ap);
    float d1 = DotVectors(ab, ap);
    float d2 = DotVectors(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        memcpy(out, v[0], sizeof(float) * 3);
        return;
    }
    float bp[3];
    SubtractVectors(point, v[1], bp);
    float d3 = DotVectors(ab, bp);
    float d4 = DotVectors(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        memcpy(out, v[1], sizeof(float) * 3);
        return;
    }
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float t = d1 / (d1 - d3);
        for (int axis = 0; axis < 3; axis++) {
            out[axis] = v[0][axis] + ab[axis] * t;
        }
        return;
    }
    float cp[3];
    SubtractVectors(point, v[2], cp);
    float d5 = DotVectors(ab, cp);
    float d6 = DotVectors(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        memcpy(out, v[2], sizeof(float) * 3);
        return;
    }
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float t = d2 / (d2 - d6);
        for (int axis = 0; axis < 3; axis++) {
            out[axis] = v[0][axis] + ac[axis] * t;
        }
        return;
    }
    float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        float t = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        for (int axis = 0; axis < 3; axis++) {
            out[axis] = v[1][axis] + (v[2][axis] - v[1][axis]) * t;
        }
        return;
    }
    float denominator = 1.0f / (va + vb + vc);
    float s = vb * denominator;
    float t = vc * denominator;
    for (int axis = 0; axis < 3; axis++) {
        out[axis] = v[0][axis] + ab[axis] * s + ac[axis] * t;
    }
}

bool FindSphereContact(const float center[3], float radius, CollisionHit* outHit)
{
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        float closest[3];
        float offset[3];
        FindClosestPointOnTriangle(center, (const float (*)[3])triangle->source.vertices, closest);
        SubtractVectors(center, closest, offset);
        if (DotVectors(offset, offset) < radius * radius) {
            FillHit(triangle, closest[0], closest[1], closest[2], outHit);
            return true;
        }
    }
    return false;
}

/*
 * Pushes a vertical capsule (sampled as spheres) horizontally out of every wall it overlaps. Walls topping
 * out at or below stepTopHeight are steps: the floor pass lifts the player onto them instead.
 */
bool PushOutOfWalls(float position[3], float radius, float height, float stepTopHeight, CollisionHit* outWall)
{
    bool isTouching = false;
    float sampleHeights[2] = { radius, fmaxf(radius, height - radius) };
    for (int sample = 0; sample < 2; sample++) {
        for (uint32_t index = 0; index < worldTriangleCount; index++) {
            const WorldTriangle* triangle = &worldTriangles[index];
            if (!IsWall(triangle) || triangle->maxBounds[1] <= stepTopHeight) {
                continue;
            }
            float center[3] = { position[0], position[1] + sampleHeights[sample], position[2] };
            float closest[3];
            FindClosestPointOnTriangle(center, (const float (*)[3])triangle->source.vertices, closest);
            float offsetX = center[0] - closest[0];
            float offsetZ = center[2] - closest[2];
            float distance = sqrtf(offsetX * offsetX + offsetZ * offsetZ);
            float verticalGap = fabsf(center[1] - closest[1]);
            if (distance >= radius || verticalGap >= radius) {
                continue;
            }
            if (distance < 1e-4f) {
                offsetX = triangle->normal[0];
                offsetZ = triangle->normal[2];
                distance = sqrtf(offsetX * offsetX + offsetZ * offsetZ);
                if (distance < 1e-4f) {
                    continue;
                }
                position[0] += offsetX / distance * radius;
                position[2] += offsetZ / distance * radius;
            } else {
                float push = radius - distance;
                position[0] += offsetX / distance * push;
                position[2] += offsetZ / distance * push;
            }
            isTouching = true;
            FillHit(triangle, closest[0], closest[1], closest[2], outWall);
        }
    }
    return isTouching;
}

/* Visits the edges of floor triangles not flagged BT_SURFACE_NO_LEDGE_GRAB, in winding order. */
void ForEachGrabbableFloorEdge(void (*visit)(const float start[3], const float end[3], void* context), void* context)
{
    for (uint32_t index = 0; index < worldTriangleCount; index++) {
        const WorldTriangle* triangle = &worldTriangles[index];
        if (!IsFloor(triangle) || (triangle->source.surfaceFlags & BT_SURFACE_NO_LEDGE_GRAB)) {
            continue;
        }
        for (int edge = 0; edge < 3; edge++) {
            visit(triangle->source.vertices[edge], triangle->source.vertices[(edge + 1) % 3], context);
        }
    }
}
