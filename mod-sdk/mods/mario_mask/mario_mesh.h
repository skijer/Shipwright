#ifndef MARIO_MESH_H
#define MARIO_MESH_H

#include <stdbool.h>
#include <stdint.h>

#include "mario_host.h"

#define MARIO_MESH_VERTEX_MAX 5000

// Models made here, not read from any game: coloured triangles in game units, with and without their shade baked in.
typedef struct MarioMesh {
    float positions[MARIO_MESH_VERTEX_MAX][3];
    float normals[MARIO_MESH_VERTEX_MAX][3];
    uint8_t colors[MARIO_MESH_VERTEX_MAX][3];
    Color_RGB8 materials[MARIO_MESH_VERTEX_MAX];
    Vtx vertices[MARIO_MESH_VERTEX_MAX];
    int32_t count;
    // Set before adding anything: barely shaded, for what gives its own light.
    bool isGlowing;
    // Bright paint and metal with a baked highlight.
    bool isPolished;
    // Balls added show their faces instead of a smooth shade.
    bool isFaceted;
    // Only its near side is drawn, so blended it never shows through itself. Its triangles must face outwards.
    bool isOneSided;
    bool isReady;
} MarioMesh;

// A ring of a turned shape: how far along its axis and how wide.
typedef struct MarioLatheRing {
    float along;
    float radius;
} MarioLatheRing;

typedef struct MarioCorner {
    Vec3f position;
    Vec3f normal;
    Color_RGB8 color;
} MarioCorner;

void MarioMesh_AddTriangle(MarioMesh* mesh, const MarioCorner* corners);

// `detail` 0 to 2 splits an icosahedron that many times.
void MarioMesh_AddBall(MarioMesh* mesh, Vec3f center, Vec3f radii, Color_RGB8 color, int32_t detail);
void MarioMesh_AddBox(MarioMesh* mesh, Vec3f low, Vec3f high, Color_RGB8 color);
// A closed round tube from one end to the other, each with its radius.
void MarioMesh_AddTube(MarioMesh* mesh, Vec3f from, Vec3f to, float fromRadius, float toRadius, Color_RGB8 color);
// A shape turned around the axis from `base` towards `direction`, open at both ends.
void MarioMesh_AddLathe(MarioMesh* mesh, Vec3f base, Vec3f direction, const MarioLatheRing* rings, int32_t count,
                        Color_RGB8 color);
// A plump five-pointed star facing +z.
void MarioMesh_AddStar(MarioMesh* mesh, Vec3f center, float radius, float depth, Color_RGB8 color);
// At the current matrix; below 255 `alpha` blends it.
void MarioMesh_Draw(PlayState* play, MarioMesh* mesh, const uint8_t* tint, uint8_t alpha);
// The same with the caller's shade, one colour per vertex, in the room's fog.
void MarioMesh_DrawShaded(PlayState* play, const MarioMesh* mesh, const Color_RGB8* shades, uint8_t alpha);

#endif
