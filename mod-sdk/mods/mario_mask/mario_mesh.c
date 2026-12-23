#include "mario_mesh.h"

#include <math.h>

#define STEPS_PER_UNIT 64.0f
#define VERTICES_PER_BATCH 30
#define TUBE_SIDES 12
#define STAR_POINTS 5
#define STAR_INNER_SHARE 0.52f
#define FULL_TURN 6.28318531f
#define AMBIENT_SHARE 0.55f
#define DIFFUSE_SHARE 0.55f
#define GLOWING_AMBIENT_SHARE 0.85f
#define GLOWING_DIFFUSE_SHARE 0.25f
#define FACETED_AMBIENT_SHARE 0.62f
#define FACETED_DIFFUSE_SHARE 0.58f
#define POLISHED_AMBIENT_SHARE 0.72f
#define POLISHED_DIFFUSE_SHARE 0.32f
#define POLISHED_HIGHLIGHT 60.0f
#define GOLDEN_RATIO 1.61803399f
#define DETAIL_MAX 2

static const float kLight[3] = { 0.37f, 0.84f, 0.40f };
// Facing them is what shines, from ahead and from behind.
static const float kHighlights[2][3] = { { 0.35f, 0.72f, 0.60f }, { 0.35f, 0.72f, -0.60f } };

static const float kIcoCorners[12][3] = {
    { -1, GOLDEN_RATIO, 0 }, { 1, GOLDEN_RATIO, 0 }, { -1, -GOLDEN_RATIO, 0 }, { 1, -GOLDEN_RATIO, 0 },
    { 0, -1, GOLDEN_RATIO }, { 0, 1, GOLDEN_RATIO }, { 0, -1, -GOLDEN_RATIO }, { 0, 1, -GOLDEN_RATIO },
    { GOLDEN_RATIO, 0, -1 }, { GOLDEN_RATIO, 0, 1 }, { -GOLDEN_RATIO, 0, -1 }, { -GOLDEN_RATIO, 0, 1 },
};

static const uint8_t kIcoFaces[20][3] = {
    { 0, 11, 5 },  { 0, 5, 1 },  { 0, 1, 7 },  { 0, 7, 10 }, { 0, 10, 11 }, { 1, 5, 9 }, { 5, 11, 4 },
    { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },  { 3, 9, 4 },  { 3, 4, 2 },   { 3, 2, 6 }, { 3, 6, 8 },
    { 3, 8, 9 },   { 4, 9, 5 },  { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 },   { 9, 8, 1 },
};

typedef struct Ball {
    Vec3f center;
    Vec3f radii;
    Color_RGB8 color;
} Ball;

static void Normalize(float* vector) {
    const float length = sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);

    if (length <= 0.0f) {
        return;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        vector[axis] /= length;
    }
}

static float GetHighlight(const float* normal) {
    float strongest = 0.0f;

    for (int32_t index = 0; index < ARRAY_COUNT(kHighlights); index++) {
        const float* toward = kHighlights[index];

        strongest = fmaxf(strongest, normal[0] * toward[0] + normal[1] * toward[1] + normal[2] * toward[2]);
    }
    return powf(fminf(strongest, 1.0f), 14.0f) * POLISHED_HIGHLIGHT;
}

static uint8_t ShadeChannel(const MarioMesh* mesh, uint8_t channel, const float* normal) {
    const float facing = normal[0] * kLight[0] + normal[1] * kLight[1] + normal[2] * kLight[2];
    float ambient = AMBIENT_SHARE;
    float diffuse = DIFFUSE_SHARE;
    float highlight = 0.0f;

    if (mesh->isGlowing) {
        ambient = GLOWING_AMBIENT_SHARE;
        diffuse = GLOWING_DIFFUSE_SHARE;
    } else if (mesh->isPolished) {
        ambient = POLISHED_AMBIENT_SHARE;
        diffuse = POLISHED_DIFFUSE_SHARE;
        highlight = GetHighlight(normal);
    } else if (mesh->isFaceted) {
        ambient = FACETED_AMBIENT_SHARE;
        diffuse = FACETED_DIFFUSE_SHARE;
    }

    return (uint8_t)fminf(channel * (ambient + diffuse * fmaxf(facing, 0.0f)) + highlight, 255.0f);
}

static void AddVertex(MarioMesh* mesh, const float* position, const float* normal, Color_RGB8 color) {
    if (mesh->count >= MARIO_MESH_VERTEX_MAX) {
        return;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        mesh->positions[mesh->count][axis] = position[axis];
        mesh->normals[mesh->count][axis] = normal[axis];
    }
    mesh->colors[mesh->count][0] = ShadeChannel(mesh, color.r, normal);
    mesh->colors[mesh->count][1] = ShadeChannel(mesh, color.g, normal);
    mesh->colors[mesh->count][2] = ShadeChannel(mesh, color.b, normal);
    mesh->materials[mesh->count] = color;
    mesh->count++;
}

static void AddFlatTriangle(MarioMesh* mesh, const float* a, const float* b, const float* c, Color_RGB8 color) {
    const float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    const float v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
    float normal[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };

    Normalize(normal);
    AddVertex(mesh, a, normal, color);
    AddVertex(mesh, b, normal, color);
    AddVertex(mesh, c, normal, color);
}

void MarioMesh_AddTriangle(MarioMesh* mesh, const MarioCorner* corners) {
    for (int32_t index = 0; index < 3; index++) {
        const MarioCorner* corner = &corners[index];
        const float position[3] = { corner->position.x, corner->position.y, corner->position.z };
        const float normal[3] = { corner->normal.x, corner->normal.y, corner->normal.z };

        AddVertex(mesh, position, normal, corner->color);
    }
}

static void AddBallVertex(MarioMesh* mesh, const Ball* ball, const float* direction, const float* normal) {
    const float position[3] = { ball->center.x + direction[0] * ball->radii.x,
                                ball->center.y + direction[1] * ball->radii.y,
                                ball->center.z + direction[2] * ball->radii.z };

    AddVertex(mesh, position, normal, ball->color);
}

static void SplitBallFace(MarioMesh* mesh, const Ball* ball, const float corners[3][3], int32_t detail) {
    float middles[3][3];

    if (detail == 0) {
        float facing[3] = { 0.0f, 0.0f, 0.0f };

        for (int32_t corner = 0; corner < 3; corner++) {
            for (int32_t axis = 0; axis < 3; axis++) {
                facing[axis] += corners[corner][axis];
            }
        }
        Normalize(facing);
        for (int32_t corner = 0; corner < 3; corner++) {
            AddBallVertex(mesh, ball, corners[corner], mesh->isFaceted ? facing : corners[corner]);
        }
        return;
    }
    for (int32_t corner = 0; corner < 3; corner++) {
        for (int32_t axis = 0; axis < 3; axis++) {
            middles[corner][axis] = corners[corner][axis] + corners[(corner + 1) % 3][axis];
        }
        Normalize(middles[corner]);
    }
    for (int32_t corner = 0; corner < 3; corner++) {
        float part[3][3];

        for (int32_t axis = 0; axis < 3; axis++) {
            part[0][axis] = corners[corner][axis];
            part[1][axis] = middles[corner][axis];
            part[2][axis] = middles[(corner + 2) % 3][axis];
        }
        SplitBallFace(mesh, ball, part, detail - 1);
    }
    SplitBallFace(mesh, ball, middles, detail - 1);
}

void MarioMesh_AddBall(MarioMesh* mesh, Vec3f center, Vec3f radii, Color_RGB8 color, int32_t detail) {
    const Ball ball = { center, radii, color };

    for (int32_t face = 0; face < ARRAY_COUNT(kIcoFaces); face++) {
        float corners[3][3];

        for (int32_t corner = 0; corner < 3; corner++) {
            for (int32_t axis = 0; axis < 3; axis++) {
                corners[corner][axis] = kIcoCorners[kIcoFaces[face][corner]][axis];
            }
            Normalize(corners[corner]);
        }
        SplitBallFace(mesh, &ball, corners, CLAMP(detail, 0, DETAIL_MAX));
    }
}

void MarioMesh_AddBox(MarioMesh* mesh, Vec3f low, Vec3f high, Color_RGB8 color) {
    static const uint8_t kFaces[6][4] = { { 0, 4, 6, 2 }, { 1, 3, 7, 5 }, { 0, 1, 5, 4 },
                                          { 2, 6, 7, 3 }, { 0, 2, 3, 1 }, { 4, 5, 7, 6 } };
    float corners[8][3];

    for (int32_t corner = 0; corner < 8; corner++) {
        corners[corner][0] = (corner & 1) ? high.x : low.x;
        corners[corner][1] = (corner & 2) ? high.y : low.y;
        corners[corner][2] = (corner & 4) ? high.z : low.z;
    }
    for (int32_t face = 0; face < ARRAY_COUNT(kFaces); face++) {
        const uint8_t* quad = kFaces[face];

        AddFlatTriangle(mesh, corners[quad[0]], corners[quad[1]], corners[quad[2]], color);
        AddFlatTriangle(mesh, corners[quad[0]], corners[quad[2]], corners[quad[3]], color);
    }
}

// Two directions across `axis`, for the tube's rings.
static void FindAcross(const float* axis, float* across, float* over) {
    const float helper[3] = { (fabsf(axis[1]) > 0.9f) ? 1.0f : 0.0f, (fabsf(axis[1]) > 0.9f) ? 0.0f : 1.0f, 0.0f };

    across[0] = helper[1] * axis[2] - helper[2] * axis[1];
    across[1] = helper[2] * axis[0] - helper[0] * axis[2];
    across[2] = helper[0] * axis[1] - helper[1] * axis[0];
    Normalize(across);
    over[0] = axis[1] * across[2] - axis[2] * across[1];
    over[1] = axis[2] * across[0] - axis[0] * across[2];
    over[2] = axis[0] * across[1] - axis[1] * across[0];
}

void MarioMesh_AddTube(MarioMesh* mesh, Vec3f from, Vec3f to, float fromRadius, float toRadius, Color_RGB8 color) {
    const float ends[2][3] = { { from.x, from.y, from.z }, { to.x, to.y, to.z } };
    const float radii[2] = { fromRadius, toRadius };
    float axis[3] = { to.x - from.x, to.y - from.y, to.z - from.z };
    float across[3];
    float over[3];

    Normalize(axis);
    FindAcross(axis, across, over);
    for (int32_t side = 0; side < TUBE_SIDES; side++) {
        float normals[2][3];
        float rings[2][2][3];

        for (int32_t edge = 0; edge < 2; edge++) {
            const float angle = (side + edge) * FULL_TURN / TUBE_SIDES;

            for (int32_t i = 0; i < 3; i++) {
                normals[edge][i] = cosf(angle) * across[i] + sinf(angle) * over[i];
                rings[0][edge][i] = ends[0][i] + normals[edge][i] * radii[0];
                rings[1][edge][i] = ends[1][i] + normals[edge][i] * radii[1];
            }
        }
        AddVertex(mesh, rings[0][0], normals[0], color);
        AddVertex(mesh, rings[0][1], normals[1], color);
        AddVertex(mesh, rings[1][1], normals[1], color);
        AddVertex(mesh, rings[0][0], normals[0], color);
        AddVertex(mesh, rings[1][1], normals[1], color);
        AddVertex(mesh, rings[1][0], normals[0], color);
        AddFlatTriangle(mesh, ends[0], rings[0][1], rings[0][0], color);
        AddFlatTriangle(mesh, ends[1], rings[1][0], rings[1][1], color);
    }
}

void MarioMesh_AddLathe(MarioMesh* mesh, Vec3f base, Vec3f direction, const MarioLatheRing* rings, int32_t count,
                        Color_RGB8 color) {
    float axis[3] = { direction.x, direction.y, direction.z };
    float across[3];
    float over[3];

    Normalize(axis);
    FindAcross(axis, across, over);
    for (int32_t ring = 0; ring + 1 < count; ring++) {
        const float rise = rings[ring + 1].along - rings[ring].along;
        const float spread = rings[ring + 1].radius - rings[ring].radius;

        for (int32_t side = 0; side < TUBE_SIDES; side++) {
            MarioCorner corners[2][2];

            for (int32_t edge = 0; edge < 2; edge++) {
                const float angle = (side + edge) * FULL_TURN / TUBE_SIDES;
                float out[3];
                float normal[3];

                for (int32_t i = 0; i < 3; i++) {
                    out[i] = cosf(angle) * across[i] + sinf(angle) * over[i];
                    normal[i] = out[i] * rise - axis[i] * spread;
                }
                Normalize(normal);
                for (int32_t end = 0; end < 2; end++) {
                    const MarioLatheRing* at = &rings[ring + end];

                    corners[end][edge] = (MarioCorner){ { base.x + axis[0] * at->along + out[0] * at->radius,
                                                          base.y + axis[1] * at->along + out[1] * at->radius,
                                                          base.z + axis[2] * at->along + out[2] * at->radius },
                                                        { normal[0], normal[1], normal[2] },
                                                        color };
                }
            }
            MarioMesh_AddTriangle(mesh, (MarioCorner[]){ corners[0][0], corners[0][1], corners[1][1] });
            MarioMesh_AddTriangle(mesh, (MarioCorner[]){ corners[0][0], corners[1][1], corners[1][0] });
        }
    }
}

void MarioMesh_AddStar(MarioMesh* mesh, Vec3f center, float radius, float depth, Color_RGB8 color) {
    const float front[3] = { center.x, center.y, center.z + depth };
    const float back[3] = { center.x, center.y, center.z - depth };

    for (int32_t point = 0; point < STAR_POINTS * 2; point++) {
        float rim[2][3];

        for (int32_t edge = 0; edge < 2; edge++) {
            const int32_t corner = point + edge;
            const float reach = (corner % 2 == 0) ? radius : radius * STAR_INNER_SHARE;
            const float angle = corner * FULL_TURN / (STAR_POINTS * 2);

            rim[edge][0] = center.x + sinf(angle) * reach;
            rim[edge][1] = center.y + cosf(angle) * reach;
            rim[edge][2] = center.z;
        }
        AddFlatTriangle(mesh, front, rim[1], rim[0], color);
        AddFlatTriangle(mesh, back, rim[0], rim[1], color);
    }
}

static void WriteVertex(Vtx* out, const float* position, const uint8_t* color) {
    Vtx_t* vertex = &out->v;

    *vertex = (Vtx_t){ 0 };
    for (int32_t axis = 0; axis < 3; axis++) {
        vertex->ob[axis] = (int32_t)(position[axis] * STEPS_PER_UNIT);
        vertex->cn[axis] = color[axis];
    }
    vertex->cn[3] = 255;
}

static void PrepareVertices(MarioMesh* mesh) {
    if (mesh->isReady) {
        return;
    }
    for (int32_t index = 0; index < mesh->count; index++) {
        WriteVertex(&mesh->vertices[index], mesh->positions[index], mesh->colors[index]);
    }
    mesh->isReady = true;
}

static void SetupMaterial(Gfx** gfx, const MarioMesh* mesh, const uint8_t* tint, uint8_t alpha, bool isFogged) {
    const uint32_t fogMode = isFogged ? G_RM_FOG_SHADE_A : G_RM_PASS;

    gDPPipeSync((*gfx)++);
    gDPSetCycleType((*gfx)++, G_CYC_2CYCLE);
    if (alpha < 255) {
        gDPSetRenderMode((*gfx)++, fogMode, G_RM_AA_ZB_XLU_SURF2);
    } else {
        gDPSetRenderMode((*gfx)++, fogMode, G_RM_AA_ZB_OPA_SURF2);
    }
    gSPTexture((*gfx)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode((*gfx)++, G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN);
    gSPSetGeometryMode((*gfx)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH | (mesh->isOneSided ? G_CULL_BACK : 0) |
                                     (isFogged ? G_FOG : 0));
    gDPSetPrimColor((*gfx)++, 0, 0, tint[0], tint[1], tint[2], alpha);
    gDPSetCombineLERP((*gfx)++, SHADE, 0, PRIMITIVE, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0, COMBINED);
}

static void DrawVertices(PlayState* play, const MarioMesh* mesh, const Vtx* vertices, const uint8_t* tint,
                         uint8_t alpha, bool isFogged) {
    OPEN_DISPS(play->state.gfxCtx);

    Gfx* gfx = (alpha < 255) ? POLY_XLU_DISP : POLY_OPA_DISP;

    Matrix_Push();
    Matrix_Scale(1.0f / STEPS_PER_UNIT, 1.0f / STEPS_PER_UNIT, 1.0f / STEPS_PER_UNIT, MTXMODE_APPLY);
    SetupMaterial(&gfx, mesh, tint, alpha, isFogged);
    gSPMatrix(gfx++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    for (int32_t first = 0; first < mesh->count; first += VERTICES_PER_BATCH) {
        const int32_t size = MIN(mesh->count - first, VERTICES_PER_BATCH);

        gSPVertex(gfx++, (uintptr_t)&vertices[first], size, 0);
        for (int32_t corner = 0; corner + 2 < size; corner += 3) {
            gSP1Triangle(gfx++, corner, corner + 1, corner + 2, 0);
        }
    }
    if (alpha < 255) {
        POLY_XLU_DISP = gfx;
    } else {
        POLY_OPA_DISP = gfx;
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

void MarioMesh_Draw(PlayState* play, MarioMesh* mesh, const uint8_t* tint, uint8_t alpha) {
    PrepareVertices(mesh);
    DrawVertices(play, mesh, mesh->vertices, tint, alpha, false);
}

void MarioMesh_DrawShaded(PlayState* play, const MarioMesh* mesh, const Color_RGB8* shades, uint8_t alpha) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };
    Vtx* vertices = MARIO_ALLOC_GFX(play->state.gfxCtx, mesh->count * sizeof(Vtx));

    for (int32_t index = 0; index < mesh->count; index++) {
        const uint8_t color[3] = { shades[index].r, shades[index].g, shades[index].b };

        WriteVertex(&vertices[index], mesh->positions[index], color);
    }
    DrawVertices(play, mesh, vertices, kWhite, alpha, true);
}
