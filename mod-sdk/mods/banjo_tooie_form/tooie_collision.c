#include "tooie_collision.h"

#include <math.h>

#include "tooie_crawl.h"
#include "tooie_gimmicks.h"
#include "tooie_intangible.h"
#include "tooie_status.h"

// z_bgcheck.c's SS_NULL.
#define UNLINKED_POLY 0xFFFFFFFFu
#define GATHER_RADIUS 700.0f
// An egg crosses at most this much of the world in a frame, even shot from first person.
#define EGG_GATHER_RADIUS 120.0f
#define EGG_GATHER_CAPACITY 32
#define GATHER_BOX_CAPACITY (EGG_GATHER_CAPACITY + 2)
#define TRIANGLE_CAPACITY 8192
#define PRISM_MAX 64
#define PRISM_SIDES 8
#define BG_ACTOR_IS_IN_USE 1
#define TOOIE_MATERIAL_GROUND 0x100
#define TOOIE_MATERIAL_SNOW 0x600
#define TOOIE_MATERIAL_SAND 0x700
#define TOOIE_MATERIAL_GRASS 0x900
#define TOOIE_MATERIAL_ICE 0xD00

typedef struct GatherBox {
    Vec3f min;
    Vec3f max;
} GatherBox;

static const float kPrismDirections[PRISM_SIDES][2] = {
    { 1.000000f, 0.000000f },  { 0.707107f, 0.707107f },   { 0.000000f, 1.000000f },  { -0.707107f, 0.707107f },
    { -1.000000f, 0.000000f }, { -0.707107f, -0.707107f }, { 0.000000f, -1.000000f }, { 0.707107f, -0.707107f },
};

// OoT floor sound types as Banjo-Tooie floor materials, which pick libbt's footstep and landing sounds: a best match.
static const uint16_t kTooieMaterials[] = {
    0x100, // ground
    0x700, // sand
    0x100, // stone
    0x100, // dirt
    0xF00, // shallow water
    0xF00, // water
    0xF00, // deep water
    0x100, // lava
    0x900, // grass
    0x200, // glass
    0x300, // wood
    0x100, // packed earth
    0xD00, // ice
    0x200, // metal
};

static BtTriangle sTriangles[TRIANGLE_CAPACITY];
static Cylinder16 sPrisms[PRISM_MAX];
static int32_t sPrismCount;
static int32_t sTriangleCount;

typedef struct GatherArea {
    GatherBox boxes[GATHER_BOX_CAPACITY];
    int32_t count;
    GatherBox bounds;
} GatherArea;

static GatherBox MakeGatherBox(Vec3f center, float radius) {
    const GatherBox box = {
        { center.x - radius, center.y - radius, center.z - radius },
        { center.x + radius, center.y + radius, center.z + radius },
    };

    return box;
}

static void AddGatherBox(GatherArea* area, Vec3f center, float radius) {
    if (area->count == GATHER_BOX_CAPACITY) {
        return;
    }

    const GatherBox box = MakeGatherBox(center, radius);

    area->boxes[area->count++] = box;
    if (area->count == 1) {
        area->bounds = box;
        return;
    }
    area->bounds.min.x = fminf(area->bounds.min.x, box.min.x);
    area->bounds.min.y = fminf(area->bounds.min.y, box.min.y);
    area->bounds.min.z = fminf(area->bounds.min.z, box.min.z);
    area->bounds.max.x = fmaxf(area->bounds.max.x, box.max.x);
    area->bounds.max.y = fmaxf(area->bounds.max.y, box.max.y);
    area->bounds.max.z = fmaxf(area->bounds.max.z, box.max.z);
}

// Eggs and a hatched Clockwork Kazooie leave Link's surroundings; libbt moves them against the same collision.
static void GatherAroundLibbtObjects(GatherArea* area) {
    BtEgg eggs[EGG_GATHER_CAPACITY];
    const uint32_t eggCount = bt_get_eggs(eggs, EGG_GATHER_CAPACITY);
    const BtBanjo* banjo = bt_get_controlled_banjo();

    for (uint32_t index = 0; index < eggCount; index++) {
        AddGatherBox(area, Tooie_ToGameUnits(eggs[index].position), EGG_GATHER_RADIUS);
    }
    const BtBanjo* partner = (banjo != NULL) ? bt_banjo_get_partner(banjo) : NULL;

    if (partner == NULL) {
        return;
    }

    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    AddGatherBox(area, Tooie_ToGameUnits(state.position), GATHER_RADIUS);
    bt_banjo_get_state(partner, &state);
    AddGatherBox(area, Tooie_ToGameUnits(state.position), GATHER_RADIUS);
}

static bool IsTriangleInBox(const Vec3f corners[3], const GatherBox* box) {
    const float minX = fminf(corners[0].x, fminf(corners[1].x, corners[2].x));
    const float maxX = fmaxf(corners[0].x, fmaxf(corners[1].x, corners[2].x));
    const float minY = fminf(corners[0].y, fminf(corners[1].y, corners[2].y));
    const float maxY = fmaxf(corners[0].y, fmaxf(corners[1].y, corners[2].y));
    const float minZ = fminf(corners[0].z, fminf(corners[1].z, corners[2].z));
    const float maxZ = fmaxf(corners[0].z, fmaxf(corners[1].z, corners[2].z));

    return maxX >= box->min.x && minX <= box->max.x && maxY >= box->min.y && minY <= box->max.y && maxZ >= box->min.z &&
           minZ <= box->max.z;
}

static bool IsGroundMaterial(uint16_t material) {
    return material == TOOIE_MATERIAL_GROUND || material == TOOIE_MATERIAL_SAND || material == TOOIE_MATERIAL_GRASS ||
           material == TOOIE_MATERIAL_ICE;
}

// Snowy scenes lay Banjo-Tooie's snow over their ground, which the snowball grows rolling on.
static uint16_t FindTooieMaterial(PlayState* play, CollisionPoly* poly, int32_t bgId) {
    const uint32_t floorSoundType = func_80041F10(&play->colCtx, poly, bgId);
    const uint16_t material =
        (floorSoundType < ARRAY_COUNT(kTooieMaterials)) ? kTooieMaterials[floorSoundType] : kTooieMaterials[0];

    if (IsGroundMaterial(material) && TooieGimmicks_IsSnowyScene(play)) {
        return TOOIE_MATERIAL_SNOW;
    }
    return material;
}

static void WriteTriangle(BtTriangle* triangle, const Vec3f corners[3], uint32_t surfaceFlags) {
    for (int32_t corner = 0; corner < 3; corner++) {
        triangle->vertices[corner][0] = corners[corner].x * TOOIE_BT_UNITS_PER_GAME_UNIT;
        triangle->vertices[corner][1] = corners[corner].y * TOOIE_BT_UNITS_PER_GAME_UNIT;
        triangle->vertices[corner][2] = corners[corner].z * TOOIE_BT_UNITS_PER_GAME_UNIT;
    }
    triangle->surfaceFlags = surfaceFlags;
    triangle->material = 0;
}

static Vec3f ToVec3f(const Vec3i* vertex) {
    const Vec3f position = { (float)vertex->x, (float)vertex->y, (float)vertex->z };

    return position;
}

// libbt takes the normal from the winding, so the corners turn whichever way agrees with the game's own normal.
static void ReadPolyCorners(const CollisionPoly* poly, const Vec3i* vertices, Vec3f corners[3]) {
    const Vec3f first = ToVec3f(&vertices[COLPOLY_VTX_INDEX(poly->flags_vIA)]);
    const Vec3f second = ToVec3f(&vertices[COLPOLY_VTX_INDEX(poly->flags_vIB)]);
    const Vec3f third = ToVec3f(&vertices[poly->vIC]);
    const Vec3f edgeA = { second.x - first.x, second.y - first.y, second.z - first.z };
    const Vec3f edgeB = { third.x - first.x, third.y - first.y, third.z - first.z };
    const float windingDotNormal = (edgeA.y * edgeB.z - edgeA.z * edgeB.y) * poly->normal.x +
                                   (edgeA.z * edgeB.x - edgeA.x * edgeB.z) * poly->normal.y +
                                   (edgeA.x * edgeB.y - edgeA.y * edgeB.x) * poly->normal.z;
    const bool isReversed = windingDotNormal < 0.0f;

    corners[0] = first;
    corners[1] = isReversed ? third : second;
    corners[2] = isReversed ? second : third;
}

static bool IsTriangleInArea(const Vec3f corners[3], const GatherArea* area) {
    if (!IsTriangleInBox(corners, &area->bounds)) {
        return false;
    }
    for (int32_t index = 0; index < area->count; index++) {
        if (IsTriangleInBox(corners, &area->boxes[index])) {
            return true;
        }
    }
    return false;
}

static int32_t AppendPoly(PlayState* play, CollisionPoly* poly, int32_t bgId, const Vec3i* vertices,
                          const GatherArea* area, BtTriangle* out) {
    Vec3f corners[3];

    ReadPolyCorners(poly, vertices, corners);
    if (!IsTriangleInArea(corners, area) || SurfaceType_IsIgnoredByEntities(&play->colCtx, poly, bgId) ||
        TooieCrawl_IsHoleOpen(play, poly, bgId)) {
        return 0;
    }
    WriteTriangle(out, corners, 0);
    out->material = FindTooieMaterial(play, poly, bgId);
    return 1;
}

static int32_t AppendScenePolys(PlayState* play, const GatherArea* area, BtTriangle* out, int32_t capacity) {
    CollisionHeader* header = play->colCtx.colHeader;
    int32_t count = 0;

    for (uint32_t index = 0; index < header->numPolygons && count < capacity; index++) {
        count += AppendPoly(play, &header->polyList[index], BGCHECK_SCENE, header->vtxList, area, &out[count]);
    }
    return count;
}

// The game links a platform's polygons only once it has built them: one just spawned or switched off has none, and
// its index points at whatever memory follows.
static bool HasBuiltPolys(const BgActor* bgActor) {
    const DynaLookup* lookup = &bgActor->dynaLookup;

    return lookup->floor.head != UNLINKED_POLY || lookup->wall.head != UNLINKED_POLY ||
           lookup->ceiling.head != UNLINKED_POLY;
}

// Dynapoly vertices are already in world space: the game applies each platform's transform when it moves.
static int32_t AppendDynaPolys(PlayState* play, const GatherArea* area, BtTriangle* out, int32_t capacity) {
    DynaCollisionContext* dyna = &play->colCtx.dyna;
    int32_t count = 0;

    if (dyna->polyList == NULL || dyna->vtxList == NULL) {
        return 0;
    }
    for (int32_t bgId = 0; bgId < dyna->bgActorMax && count < capacity; bgId++) {
        BgActor* bgActor = &dyna->bgActors[bgId];

        if (!(dyna->bgActorFlags[bgId] & BG_ACTOR_IS_IN_USE) || bgActor->colHeader == NULL || !HasBuiltPolys(bgActor) ||
            TooieIntangible_IsPassable(bgActor->actor)) {
            continue;
        }

        const int32_t start = bgActor->dynaLookup.polyStartIndex;
        const int32_t end = MIN(start + (int32_t)bgActor->colHeader->numPolygons, (int32_t)dyna->polyListMax);

        for (int32_t index = start; index < end && count < capacity; index++) {
            count += AppendPoly(play, &dyna->polyList[index], bgId, dyna->vtxList, area, &out[count]);
        }
    }
    return count;
}

// The water boxes the game swims in here (WaterBox_GetSurfaceImpl): its own room's or every room's, swimmable.
static bool IsSwimmableHere(PlayState* play, const WaterBox* water) {
    return !water->notSwimmable && (water->room == play->roomCtx.curRoom.num || water->room == -1);
}

bool TooieCollision_IsIcyWaterScene(PlayState* play) {
    return play->sceneNum == SCENE_ZORAS_FOUNTAIN && LINK_IS_ADULT;
}

// A water box has no bottom: however deep Banjo dives below its surface, he is still in it.
static int32_t AppendWaterBoxes(PlayState* play, const GatherBox* box, BtTriangle* out, int32_t capacity) {
    CollisionHeader* header = play->colCtx.colHeader;
    const bool isIcy = TooieCollision_IsIcyWaterScene(play) && !TooieStatus_IsIcyWaterSpent();
    const uint32_t waterFlags = isIcy ? BT_SURFACE_WATER | BT_SURFACE_ICY_WATER : BT_SURFACE_WATER;
    int32_t count = 0;

    for (uint32_t index = 0; index < header->numWaterBoxes && count + 2 <= capacity; index++) {
        const WaterBox* water = &header->waterBoxes[index];
        const float surface = (float)water->ySurface;
        const float minX = fmaxf((float)water->xMin, box->min.x);
        const float maxX = fminf((float)(water->xMin + water->xLength), box->max.x);
        const float minZ = fmaxf((float)water->zMin, box->min.z);
        const float maxZ = fminf((float)(water->zMin + water->zLength), box->max.z);

        if (minX >= maxX || minZ >= maxZ || surface < box->min.y || !IsSwimmableHere(play, water)) {
            continue;
        }

        const Vec3f nearLeft = { minX, surface, minZ };
        const Vec3f nearRight = { maxX, surface, minZ };
        const Vec3f farRight = { maxX, surface, maxZ };
        const Vec3f farLeft = { minX, surface, maxZ };
        const Vec3f first[3] = { nearLeft, farLeft, farRight };
        const Vec3f second[3] = { nearLeft, farRight, nearRight };

        WriteTriangle(&out[count++], first, waterFlags);
        WriteTriangle(&out[count++], second, waterFlags);
    }
    return count;
}

// The walls face outwards, so libbt treats each one as solid from outside the prop.
static int32_t AppendPrism(const Cylinder16* cylinder, BtTriangle* out) {
    const float bottom = cylinder->pos.y + cylinder->yShift;
    const float top = bottom + cylinder->height;

    for (int32_t side = 0; side < PRISM_SIDES; side++) {
        const float* from = kPrismDirections[side];
        const float* to = kPrismDirections[(side + 1) % PRISM_SIDES];
        const float fromX = cylinder->pos.x + from[0] * cylinder->radius;
        const float fromZ = cylinder->pos.z + from[1] * cylinder->radius;
        const float toX = cylinder->pos.x + to[0] * cylinder->radius;
        const float toZ = cylinder->pos.z + to[1] * cylinder->radius;
        const Vec3f lower[3] = { { toX, bottom, toZ }, { fromX, bottom, fromZ }, { fromX, top, fromZ } };
        const Vec3f upper[3] = { { toX, bottom, toZ }, { fromX, top, fromZ }, { toX, top, toZ } };

        WriteTriangle(&out[side * 2], lower, BT_SURFACE_NO_LEDGE_GRAB);
        WriteTriangle(&out[side * 2 + 1], upper, BT_SURFACE_NO_LEDGE_GRAB);
    }
    return PRISM_SIDES * 2;
}

// The prisms have no lid: Banjo landing on a prop from above ends up inside its walls, which face outwards and would
// hold him there, so a prop he stands in is left out until he has walked out of it.
static bool IsInsidePrism(const Cylinder16* cylinder, Vec3f position) {
    const float dx = position.x - cylinder->pos.x;
    const float dz = position.z - cylinder->pos.z;

    return dx * dx + dz * dz < (float)cylinder->radius * cylinder->radius;
}

static int32_t AppendPrisms(Vec3f banjo, BtTriangle* out, int32_t capacity) {
    int32_t count = 0;

    for (int32_t index = 0; index < sPrismCount && count + PRISM_SIDES * 2 <= capacity; index++) {
        if (!IsInsidePrism(&sPrisms[index], banjo)) {
            count += AppendPrism(&sPrisms[index], &out[count]);
        }
    }
    return count;
}

// Water and props go first: when a crowded spot fills the buffer, the far scene polygons are the ones left out.
void TooieCollision_Update(PlayState* play, Vec3f center) {
    GatherArea area = { 0 };
    int32_t count = 0;

    if (play->colCtx.colHeader == NULL) {
        bt_set_static_collision(NULL, 0);
        return;
    }
    AddGatherBox(&area, center, GATHER_RADIUS);
    GatherAroundLibbtObjects(&area);
    count += AppendWaterBoxes(play, &area.boxes[0], &sTriangles[count], TRIANGLE_CAPACITY - count);
    count += AppendPrisms(center, &sTriangles[count], TRIANGLE_CAPACITY - count);
    count += AppendDynaPolys(play, &area, &sTriangles[count], TRIANGLE_CAPACITY - count);
    count += AppendScenePolys(play, &area, &sTriangles[count], TRIANGLE_CAPACITY - count);
    sTriangleCount = count;
    bt_set_static_collision(sTriangles, (uint32_t)count);
}

uint32_t TooieCollision_CountTriangles(void) {
    return (uint32_t)sTriangleCount;
}

// Enemies and bosses are left out so Banjo can still run into them to attack.
static bool IsBlockingProp(const Collider* collider) {
    const Actor* actor = collider->actor;

    if (actor == NULL || actor->category == ACTORCAT_PLAYER || actor->category == ACTORCAT_ENEMY ||
        actor->category == ACTORCAT_BOSS) {
        return false;
    }
    if (!(collider->ocFlags1 & OC1_ON) || !(collider->ocFlags1 & OC1_TYPE_PLAYER)) {
        return false;
    }
    return collider->shape == COLSHAPE_CYLINDER && ((const ColliderCylinder*)collider)->dim.radius > 0;
}

void TooieCollision_CaptureActorColliders(PlayState* play) {
    CollisionCheckContext* checks = &play->colChkCtx;

    TooieCollision_ClearActorColliders();
    for (int32_t index = 0; index < checks->colOCCount && sPrismCount < PRISM_MAX; index++) {
        const Collider* collider = checks->colOC[index];

        if (collider != NULL && IsBlockingProp(collider)) {
            sPrisms[sPrismCount++] = ((const ColliderCylinder*)collider)->dim;
        }
    }
}

void TooieCollision_ClearActorColliders(void) {
    sPrismCount = 0;
}
