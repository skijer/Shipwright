#ifndef MARIO_PAINTER_H
#define MARIO_PAINTER_H

#include <stdint.h>

#include "mario_mesh.h"

typedef struct MarioPaintTriangle {
    float positions[3][3];
    // Texels.
    float uvs[3][2];
    uint8_t shades[3][3];
    // Big-endian RGBA16, or NULL.
    const uint8_t* texture;
    // Laid over the shade where opaque, instead of cut out where not.
    bool isDecal;
    uint16_t width;
    uint16_t height;
} MarioPaintTriangle;

typedef struct MarioPaintView {
    float yaw;
    float pitch;
} MarioPaintView;

int32_t MarioPainter_FromMesh(const MarioMesh* mesh, MarioPaintTriangle* out, int32_t capacity);
// The same wearing the gilded metal, mapped as seen from the front; the plain mesh while there is none.
int32_t MarioPainter_FromGoldMesh(const MarioMesh* mesh, MarioPaintTriangle* out, int32_t capacity);
// Fits the triangles into a `size` square RGBA32 picture with a dark rim, seen from `view`.
void MarioPainter_Paint(const MarioPaintTriangle* triangles, int32_t count, MarioPaintView view, int32_t size,
                        uint8_t* outPixels);

#endif
