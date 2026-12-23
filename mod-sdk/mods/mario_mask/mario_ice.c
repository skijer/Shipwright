#include "mario_ice.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_mesh.h"
#include "mario_render.h"
#include "mario_sounds.h"
#include "mario_surfaces.h"

#define TILE_MAX 24
#define TILE_RADIUS 31.0f
#define TILE_LIFE 300
#define TILE_FADE 30
#define TILE_POP 4
#define TILE_THICKNESS 5.0f
#define TILE_LIFT 1.5f
// Neighbours overlap, so each lies a hair apart or their faces would flicker.
#define TILE_LAYERS 4
#define TILE_LAYER_STEP 0.2f
// A ball this close to a tile's middle renews it instead of laying another.
#define RENEW_REACH 16.0f
#define TILE_SIDES 12
#define FULL_TURN 6.28318531f
#define CHIP_COUNT 6
#define CHIP_SCALE 0.16f
#define CHIP_LIFE 16
#define CHIP_SPEED 3.0f

typedef struct Tile {
    bool isActive;
    int16_t age;
    uint32_t surfaceId;
    Vec3f position;
} Tile;

static Tile sTiles[TILE_MAX];
static int32_t sNext;

static void Remove(Tile* tile) {
    if (tile->isActive) {
        sm64_surface_object_delete(tile->surfaceId);
    }
    tile->isActive = false;
}

static Tile* FindTile(const Vec3f* position, float reach) {
    for (int32_t index = 0; index < TILE_MAX; index++) {
        Tile* tile = &sTiles[index];

        if (tile->isActive && hypotf(position->x - tile->position.x, position->z - tile->position.z) < reach) {
            return tile;
        }
    }
    return NULL;
}

static Tile* AddTile(PlayState* play, Vec3f position) {
    Tile* tile = &sTiles[sNext];

    Remove(tile);
    position.y += TILE_LIFT + (sNext % TILE_LAYERS) * TILE_LAYER_STEP;
    *tile = (Tile){ true, 0, MarioSurfaces_CreateDisc(position, TILE_RADIUS, MARIO_FLOOR_ICE), position };
    sNext = (sNext + 1) % TILE_MAX;
    MarioIce_Scatter(play, position);
    MARIO_PLAY_SM64(MARIO_SOUND_ICE_TILE);
    return tile;
}

bool MarioIce_LayOnWater(PlayState* play, const Vec3f* previous, const Vec3f* current, float* top) {
    const float surface = MarioSurfaces_GetWaterLevel(play, current->x, current->z);

    if (surface <= MARIO_NO_WATER || previous->y < surface || current->y >= surface) {
        return false;
    }

    const Vec3f contact = { current->x, surface, current->z };
    Tile* tile = FindTile(&contact, RENEW_REACH);

    if (tile == NULL || fabsf(tile->position.y - surface) > TILE_THICKNESS) {
        tile = AddTile(play, contact);
    }
    tile->age = MIN(tile->age, TILE_POP);
    *top = tile->position.y;
    return true;
}

bool MarioIce_Lands(const Vec3f* previous, const Vec3f* current, float* top) {
    const Tile* tile = FindTile(current, TILE_RADIUS);

    if (tile == NULL || previous->y < tile->position.y || current->y >= tile->position.y) {
        return false;
    }
    *top = tile->position.y;
    return true;
}

void MarioIce_Scatter(PlayState* play, Vec3f position) {
    Vec3f fall = { 0.0f, -0.7f, 0.0f };

    for (int32_t index = 0; index < CHIP_COUNT; index++) {
        const int16_t angle = (int16_t)(index * (0x10000 / CHIP_COUNT));
        Vec3f velocity = { Math_SinS(angle) * CHIP_SPEED, 3.0f + Rand_ZeroOne() * 3.0f, Math_CosS(angle) * CHIP_SPEED };

        EffectSsIcePiece_Spawn(play, &position, CHIP_SCALE * (0.6f + Rand_ZeroOne()), &velocity, &fall, CHIP_LIFE);
    }
}

void MarioIce_Update(void) {
    for (int32_t index = 0; index < TILE_MAX; index++) {
        if (sTiles[index].isActive && ++sTiles[index].age >= TILE_LIFE) {
            Remove(&sTiles[index]);
        }
    }
}

static MarioCorner GetCorner(int32_t side, float reach, float height, Color_RGB8 color) {
    const float angle = side * FULL_TURN / TILE_SIDES;

    return (MarioCorner){ { sinf(angle) * reach, height, cosf(angle) * reach }, { 0.0f, 1.0f, 0.0f }, color };
}

static void AddFace(MarioMesh* mesh, MarioCorner a, MarioCorner b, MarioCorner c) {
    MarioMesh_AddTriangle(mesh, (const MarioCorner[]){ a, b, c });
}

// A snowflake of alternating long and short points under a frosted rim.
static void AddTileSide(MarioMesh* mesh, int32_t side) {
    static const Color_RGB8 kFrost = { 232, 248, 255 };
    static const Color_RGB8 kPale = { 178, 224, 250 };
    static const Color_RGB8 kBlue = { 112, 186, 240 };
    static const Color_RGB8 kDeep = { 70, 140, 215 };
    const bool isEven = side % 2 == 0;
    const MarioCorner center = GetCorner(0, 0.0f, 0.0f, kFrost);
    const MarioCorner inner = GetCorner(side, TILE_RADIUS * (isEven ? 0.78f : 0.42f), 0.0f, isEven ? kPale : kBlue);
    const MarioCorner innerNext =
        GetCorner(side + 1, TILE_RADIUS * (isEven ? 0.42f : 0.78f), 0.0f, isEven ? kBlue : kPale);
    const MarioCorner rim = GetCorner(side, TILE_RADIUS * (isEven ? 1.0f : 0.92f), 0.0f, kFrost);
    const MarioCorner rimNext = GetCorner(side + 1, TILE_RADIUS * (isEven ? 0.92f : 1.0f), 0.0f, kFrost);
    const MarioCorner foot = GetCorner(side, TILE_RADIUS * 0.8f, -TILE_THICKNESS, kDeep);
    const MarioCorner footNext = GetCorner(side + 1, TILE_RADIUS * 0.8f, -TILE_THICKNESS, kDeep);

    AddFace(mesh, center, inner, innerNext);
    AddFace(mesh, inner, rim, rimNext);
    AddFace(mesh, inner, rimNext, innerNext);
    AddFace(mesh, rim, foot, footNext);
    AddFace(mesh, rim, footNext, rimNext);
}

static MarioMesh* GetTileMesh(void) {
    static MarioMesh sMesh = { .isGlowing = true, .isOneSided = true };

    if (sMesh.count == 0) {
        for (int32_t side = 0; side < TILE_SIDES; side++) {
            AddTileSide(&sMesh, side);
        }
    }
    return &sMesh;
}

static void DrawTile(PlayState* play, const Tile* tile) {
    const float grown = fminf((tile->age + 1.0f) / TILE_POP, 1.0f);
    const float left = fminf((float)(TILE_LIFE - tile->age) / TILE_FADE, 1.0f);
    const float size = grown * left;
    uint8_t tint[3];

    MarioRender_GetPropTint(play, tile->position, tint);
    Matrix_Push();
    Matrix_Translate(tile->position.x, tile->position.y, tile->position.z, MTXMODE_NEW);
    Matrix_Scale(size, 1.0f, size, MTXMODE_APPLY);
    // Solid: some waters are drawn later and would cover anything blended.
    MarioMesh_Draw(play, GetTileMesh(), tint, 255);
    Matrix_Pop();
}

void MarioIce_Draw(PlayState* play) {
    for (int32_t index = 0; index < TILE_MAX; index++) {
        if (sTiles[index].isActive) {
            DrawTile(play, &sTiles[index]);
        }
    }
}

void MarioIce_Reset(void) {
    for (int32_t index = 0; index < TILE_MAX; index++) {
        Remove(&sTiles[index]);
    }
}
