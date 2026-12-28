#include "tooie_walls.h"

#include <math.h>

#define PROBE_REACH 30.0f
#define CLIMB_STEP 15.0f
// The Deku Tree's basement vines run 940 units up to the hole in the floor above.
#define MAX_CLIMB_HEIGHT 1200.0f
#define TOP_EDGE_RISE 4.0f
#define LEDGE_SEARCH_RISE 30.0f
#define LEDGE_MAX_DROP 40.0f
#define LEDGE_LIFT 1.0f
// Up to where OoT's own collision stops calling a slope a wall.
#define STEEP_MAX_NORMAL_Y 0.5f
#define STANDING_HEADROOM 50.0f
#define FLOOR_PROPERTY_VOID 5
#define FLOOR_PROPERTY_VOID_ON_TOUCH 12
#define NO_SCENE_EXIT 0
#define CLAMBER_FREE_WALL_FLAGS (WALL_FLAG_CRAWLSPACE | WALL_FLAG_GRABBABLE)

#define EDGE_CLEARANCE 5.0f

// outside is level with over, just off the wall's face: Banjo goes from there over the edge and down onto ledge.
typedef bool (*LedgeCheck)(PlayState* play, Vec3f outside, Vec3f over, Vec3f ledge, CollisionPoly* floor,
                           s32 floorBgId);

// Deepest first, so a thin rim (the well's, 28 units) leads past itself onto the ground behind it, far enough
// from the rim's outer face that Banjo's body lands clear of it.
static const float kLedgeInsets[] = { 60.0f, 40.0f, 25.0f, 15.0f };

Vec3f TooieWalls_Offset(Vec3f origin, Vec3f direction, float distance) {
    const Vec3f moved = { origin.x + direction.x * distance, origin.y + direction.y * distance,
                          origin.z + direction.z * distance };

    return moved;
}

static bool FindWall(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, CollisionPoly** outPoly, s32* outBgId) {
    *outPoly = NULL;
    *outBgId = BGCHECK_SCENE;
    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, outHit, outPoly, true, false, false, true, outBgId) &&
           *outPoly != NULL;
}

static bool ReadHorizontalNormal(const CollisionPoly* poly, Vec3f* outNormal) {
    *outNormal = (Vec3f){ COLPOLY_GET_NORMAL(poly->normal.x), 0.0f, COLPOLY_GET_NORMAL(poly->normal.z) };

    const float length = sqrtf(outNormal->x * outNormal->x + outNormal->z * outNormal->z);

    if (length <= 0.0f) {
        return false;
    }
    outNormal->x /= length;
    outNormal->z /= length;
    return true;
}

bool TooieWalls_FindClimbable(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, Vec3f* outNormal) {
    CollisionPoly* poly;
    s32 bgId;

    return FindWall(play, from, to, outHit, &poly, &bgId) &&
           (SurfaceType_GetWallFlags(&play->colCtx, poly, bgId) & TOOIE_CLIMBABLE_WALL_FLAGS) &&
           ReadHorizontalNormal(poly, outNormal);
}

bool TooieWalls_FindClamberable(PlayState* play, Vec3f from, Vec3f to, Vec3f* outHit, Vec3f* outNormal) {
    CollisionPoly* poly;
    s32 bgId;

    return FindWall(play, from, to, outHit, &poly, &bgId) &&
           fabsf(COLPOLY_GET_NORMAL(poly->normal.y)) < STEEP_MAX_NORMAL_Y &&
           !(SurfaceType_GetWallFlags(&play->colCtx, poly, bgId) & CLAMBER_FREE_WALL_FLAGS) &&
           ReadHorizontalNormal(poly, outNormal);
}

// The last point, a step at a time from `hit` along `step` (up or down), where the wall is still climbable.
static Vec3f FindClimbableEnd(PlayState* play, Vec3f hit, Vec3f normal, float step) {
    Vec3f end = hit;

    for (float travelled = CLIMB_STEP; travelled <= MAX_CLIMB_HEIGHT; travelled += CLIMB_STEP) {
        const Vec3f level = { hit.x, hit.y + travelled * step, hit.z };
        Vec3f levelHit;
        Vec3f levelNormal;

        if (!TooieWalls_FindClimbable(play, TooieWalls_Offset(level, normal, PROBE_REACH),
                                      TooieWalls_Offset(level, normal, -PROBE_REACH), &levelHit, &levelNormal)) {
            break;
        }
        end = levelHit;
    }
    return end;
}

Vec3f TooieWalls_FindTopEdge(PlayState* play, Vec3f hit, Vec3f normal) {
    Vec3f top = FindClimbableEnd(play, hit, normal, 1.0f);

    top.y += TOP_EDGE_RISE;
    return top;
}

Vec3f TooieWalls_FindBottomEdge(PlayState* play, Vec3f hit, Vec3f normal) {
    return FindClimbableEnd(play, hit, normal, -1.0f);
}

static bool AcceptAnyLedge(PlayState* play, Vec3f outside, Vec3f over, Vec3f ledge, CollisionPoly* floor,
                           s32 floorBgId) {
    return true;
}

static bool IsLineClear(PlayState* play, Vec3f from, Vec3f to) {
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f hit;

    return !BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId);
}

static bool IsSafeLedge(PlayState* play, Vec3f outside, Vec3f over, Vec3f ledge, CollisionPoly* floor, s32 floorBgId) {
    const uint32_t property = func_80041EA4(&play->colCtx, floor, floorBgId);
    const Vec3f head = { ledge.x, ledge.y + STANDING_HEADROOM, ledge.z };

    return property != FLOOR_PROPERTY_VOID && property != FLOOR_PROPERTY_VOID_ON_TOUCH &&
           SurfaceType_GetSceneExitIndex(&play->colCtx, floor, floorBgId) == NO_SCENE_EXIT &&
           IsLineClear(play, outside, over) && IsLineClear(play, over, head);
}

static bool FindCheckedLedgeTop(PlayState* play, Vec3f topEdge, Vec3f normal, LedgeCheck isAccepted, Vec3f* outOver,
                                Vec3f* outLedge) {
    for (int32_t index = 0; index < ARRAY_COUNT(kLedgeInsets); index++) {
        CollisionPoly* poly = NULL;
        s32 bgId = BGCHECK_SCENE;
        Vec3f probe = TooieWalls_Offset(topEdge, normal, -kLedgeInsets[index]);

        probe.y += LEDGE_SEARCH_RISE;

        const float floor = BgCheck_EntityRaycastFloor3(&play->colCtx, &poly, &bgId, &probe);

        if (poly == NULL || floor < topEdge.y - LEDGE_MAX_DROP || floor > probe.y) {
            continue;
        }

        const Vec3f ledge = { probe.x, floor + LEDGE_LIFT, probe.z };
        const Vec3f over = { probe.x, fmaxf(topEdge.y + CLIMB_STEP, ledge.y), probe.z };

        Vec3f outside = TooieWalls_Offset(topEdge, normal, EDGE_CLEARANCE);

        outside.y = over.y;
        if (isAccepted(play, outside, over, ledge, poly, bgId)) {
            *outLedge = ledge;
            *outOver = over;
            return true;
        }
    }
    return false;
}

bool TooieWalls_FindLedgeTop(PlayState* play, Vec3f topEdge, Vec3f normal, Vec3f* outOver, Vec3f* outLedge) {
    return FindCheckedLedgeTop(play, topEdge, normal, AcceptAnyLedge, outOver, outLedge);
}

bool TooieWalls_FindSafeLedgeTop(PlayState* play, Vec3f topEdge, Vec3f normal, Vec3f* outOver, Vec3f* outLedge) {
    return FindCheckedLedgeTop(play, topEdge, normal, IsSafeLedge, outOver, outLedge);
}
