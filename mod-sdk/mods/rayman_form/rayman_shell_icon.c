// A small software renderer for item icons: it walks the display lists rayman_model.c builds from the ROM (vertices,
// triangles and texture loads only) and fills a depth-tested, supersampled RGBA32 square.
#include "rayman_shell_icon.h"

#include <math.h>

#define SUPERSAMPLE 2
#define CANVAS (RAYMAN_ICON_SIZE * SUPERSAMPLE)
#define MARGIN 2.0f
#define MAX_VERTEX_SLOTS 64
#define VIEW_TURN_DEGREES 35.0f
#define VIEW_TILT_DEGREES 20.0f
#define AMBIENT 0.55f
#define OUTLINE_SHADE 24
#define UNLIT_GREY 190

typedef struct TextureState {
    const uint8_t* image;
    const uint8_t* texels;
    const uint8_t* palette;
    uint8_t format;
    uint8_t size;
    uint16_t width;
    uint16_t height;
    // G_TX_MIRROR / G_TX_CLAMP bits of the render tile, per axis.
    uint8_t wrapS;
    uint8_t wrapT;
    bool isOn;
    uint32_t geometryMode;
} TextureState;

typedef struct Corner {
    float x;
    float y;
    float depth;
    float s;
    float t;
    uint8_t color[4];
} Corner;

typedef struct Painter {
    bool isMeasuring;
    float minX;
    float maxX;
    float minY;
    float maxY;
    float scale;
    float offsetX;
    float offsetY;
    uint32_t triangleCount;
    float depth[CANVAS * CANVAS];
    uint8_t pixels[CANVAS * CANVAS * 4];
} Painter;

static void UnpackRgba5551(uint16_t texel, uint8_t* rgba) {
    rgba[0] = (uint8_t)(((texel >> 11) & 0x1F) * 255 / 31);
    rgba[1] = (uint8_t)(((texel >> 6) & 0x1F) * 255 / 31);
    rgba[2] = (uint8_t)(((texel >> 1) & 0x1F) * 255 / 31);
    rgba[3] = (texel & 1) ? 255 : 0;
}

static int32_t WrapCoordinate(float coordinate, int32_t size, uint8_t wrap) {
    const int32_t texel = (int32_t)floorf(coordinate);

    if (wrap & G_TX_CLAMP) {
        return CLAMP(texel, 0, size - 1);
    }
    if (!(wrap & G_TX_MIRROR)) {
        return (texel % size + size) % size;
    }

    const int32_t mirrored = (texel % (2 * size) + 2 * size) % (2 * size);

    return (mirrored < size) ? mirrored : 2 * size - 1 - mirrored;
}

static void SampleTexel(const TextureState* texture, float s, float t, uint8_t* rgba) {
    const int32_t column = WrapCoordinate(s, texture->width, texture->wrapS);
    const int32_t row = WrapCoordinate(t, texture->height, texture->wrapT);
    const uint32_t index = (uint32_t)(row * texture->width + column);
    const uint8_t* texels = texture->texels;

    if (texture->size == G_IM_SIZ_32b) {
        memcpy(rgba, texels + index * 4, 4);
        return;
    }
    if (texture->size == G_IM_SIZ_16b) {
        UnpackRgba5551(Rayman_ReadU16(texels + index * 2), rgba);
        return;
    }

    const bool isFourBit = texture->size == G_IM_SIZ_4b;
    const uint32_t value = isFourBit ? ((texels[index / 2] >> ((index & 1) ? 0 : 4)) & 0xF) : texels[index];

    if (texture->format == G_IM_FMT_CI && texture->palette != NULL) {
        UnpackRgba5551(Rayman_ReadU16(texture->palette + value * 2), rgba);
        return;
    }
    memset(rgba, isFourBit ? value * 17 : value, 3);
    rgba[3] = 255;
}

// Rayman 2 is Z-up and the shell faces -Y, toward this camera, which turns it a little and looks down on it.
static void Project(const RaymanMatrix* world, float partScale, const Vtx* vertex, Corner* corner) {
    const float turn = VIEW_TURN_DEGREES * (RAYMAN_PI / 180.0f);
    const float tilt = VIEW_TILT_DEGREES * (RAYMAN_PI / 180.0f);
    float point[3];

    for (int32_t row = 0; row < 3; row++) {
        point[row] = world->m[row][3];
        for (int32_t axis = 0; axis < 3; axis++) {
            point[row] += world->m[row][axis] * vertex->v.ob[axis] * partScale;
        }
    }

    const float turnedX = point[0] * cosf(turn) - point[1] * sinf(turn);
    const float turnedY = point[0] * sinf(turn) + point[1] * cosf(turn);

    corner->x = turnedX;
    corner->y = point[2] * cosf(tilt) + turnedY * sinf(tilt);
    corner->depth = turnedY * cosf(tilt) - point[2] * sinf(tilt);
    corner->s = vertex->v.tc[0] / 32.0f;
    corner->t = vertex->v.tc[1] / 32.0f;
    memcpy(corner->color, vertex->v.cn, 4);
}

void RaymanShellIcon_FaceViewer(RaymanMatrix* world) {
    const float turn = VIEW_TURN_DEGREES * (RAYMAN_PI / 180.0f);
    const float tilt = VIEW_TILT_DEGREES * (RAYMAN_PI / 180.0f);
    const float axes[3][3] = {
        { -sinf(turn) * cosf(tilt), -cosf(turn) * cosf(tilt), sinf(tilt) },
        { cosf(turn), -sinf(turn), 0.0f },
        { sinf(turn) * sinf(tilt), cosf(turn) * sinf(tilt), cosf(tilt) },
    };

    for (int32_t column = 0; column < 3; column++) {
        const float length = sqrtf(SQ(world->m[0][column]) + SQ(world->m[1][column]) + SQ(world->m[2][column]));

        for (int32_t row = 0; row < 3; row++) {
            world->m[row][column] = axes[column][row] * length;
        }
    }
}

static float GetBrightness(const Corner* corners) {
    const float ax = corners[1].x - corners[0].x;
    const float ay = corners[1].y - corners[0].y;
    const float az = corners[1].depth - corners[0].depth;
    const float bx = corners[2].x - corners[0].x;
    const float by = corners[2].y - corners[0].y;
    const float bz = corners[2].depth - corners[0].depth;
    const float normal[3] = { ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx };
    const float length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    const float light[3] = { -0.4f, 0.6f, -0.7f };

    if (length <= 0.0f) {
        return AMBIENT;
    }

    const float facing = (normal[0] * light[0] + normal[1] * light[1] + normal[2] * light[2]) / length;

    return AMBIENT + (1.0f - AMBIENT) * fabsf(facing);
}

static void ShadePixel(const TextureState* texture, const Corner* corners, const float* weights, float brightness,
                       uint8_t* rgba) {
    const bool isLit = (texture->geometryMode & G_LIGHTING) != 0;
    float shade[3];

    for (int32_t channel = 0; channel < 3; channel++) {
        const float vertexColor = corners[0].color[channel] * weights[0] + corners[1].color[channel] * weights[1] +
                                  corners[2].color[channel] * weights[2];

        shade[channel] = (isLit ? 255.0f : vertexColor) * brightness / 255.0f;
    }
    if (texture->isOn && texture->texels != NULL && texture->width > 0 && texture->height > 0) {
        const float s = corners[0].s * weights[0] + corners[1].s * weights[1] + corners[2].s * weights[2];
        const float t = corners[0].t * weights[0] + corners[1].t * weights[1] + corners[2].t * weights[2];

        SampleTexel(texture, s, t, rgba);
    } else {
        memset(rgba, UNLIT_GREY, 3);
        rgba[3] = 255;
    }
    for (int32_t channel = 0; channel < 3; channel++) {
        rgba[channel] = (uint8_t)fminf(rgba[channel] * shade[channel], 255.0f);
    }
}

static void FillTriangle(Painter* painter, const TextureState* texture, const Corner* projected) {
    Corner corners[3];

    for (int32_t index = 0; index < 3; index++) {
        corners[index] = projected[index];
        corners[index].x = painter->offsetX + projected[index].x * painter->scale;
        corners[index].y = painter->offsetY - projected[index].y * painter->scale;
    }

    const float area =
        (corners[1].x - corners[0].x) * (corners[2].y - corners[0].y) -
        (corners[2].x - corners[0].x) * (corners[1].y - corners[0].y);
    const float brightness = GetBrightness(projected);
    const int32_t left = MAX((int32_t)floorf(fminf(corners[0].x, fminf(corners[1].x, corners[2].x))), 0);
    const int32_t right = MIN((int32_t)ceilf(fmaxf(corners[0].x, fmaxf(corners[1].x, corners[2].x))), CANVAS - 1);
    const int32_t top = MAX((int32_t)floorf(fminf(corners[0].y, fminf(corners[1].y, corners[2].y))), 0);
    const int32_t bottom = MIN((int32_t)ceilf(fmaxf(corners[0].y, fmaxf(corners[1].y, corners[2].y))), CANVAS - 1);

    if (fabsf(area) < 1e-6f) {
        return;
    }
    for (int32_t y = top; y <= bottom; y++) {
        for (int32_t x = left; x <= right; x++) {
            const float px = x + 0.5f;
            const float py = y + 0.5f;
            float weights[3];

            weights[0] = ((corners[1].x - px) * (corners[2].y - py) - (corners[2].x - px) * (corners[1].y - py)) / area;
            weights[1] = ((corners[2].x - px) * (corners[0].y - py) - (corners[0].x - px) * (corners[2].y - py)) / area;
            weights[2] = 1.0f - weights[0] - weights[1];
            if (weights[0] < 0.0f || weights[1] < 0.0f || weights[2] < 0.0f) {
                continue;
            }

            const float depth =
                corners[0].depth * weights[0] + corners[1].depth * weights[1] + corners[2].depth * weights[2];
            const uint32_t at = (uint32_t)(y * CANVAS + x);
            uint8_t rgba[4];

            if (depth >= painter->depth[at]) {
                continue;
            }
            ShadePixel(texture, corners, weights, brightness, rgba);
            if (rgba[3] < 128) {
                continue;
            }
            painter->depth[at] = depth;
            memcpy(&painter->pixels[at * 4], rgba, 3);
            painter->pixels[at * 4 + 3] = 255;
        }
    }
}

static void VisitTriangle(Painter* painter, const TextureState* texture, const Corner* corners) {
    painter->triangleCount++;
    if (!painter->isMeasuring) {
        FillTriangle(painter, texture, corners);
        return;
    }
    for (int32_t index = 0; index < 3; index++) {
        painter->minX = fminf(painter->minX, corners[index].x);
        painter->maxX = fmaxf(painter->maxX, corners[index].x);
        painter->minY = fminf(painter->minY, corners[index].y);
        painter->maxY = fmaxf(painter->maxY, corners[index].y);
    }
}

static void VisitTriangleSlots(Painter* painter, const TextureState* texture, const Corner* slots, uint32_t w0) {
    const Corner corners[3] = { slots[((w0 >> 16) & 0xFF) / 2 % MAX_VERTEX_SLOTS],
                                slots[((w0 >> 8) & 0xFF) / 2 % MAX_VERTEX_SLOTS],
                                slots[(w0 & 0xFF) / 2 % MAX_VERTEX_SLOTS] };

    VisitTriangle(painter, texture, corners);
}

static void LoadVertices(const Gfx* command, const RaymanMatrix* world, float partScale, Corner* slots) {
    const uint32_t count = (uint32_t)(command->words.w0 >> 12) & 0xFF;
    const uint32_t end = (uint32_t)(command->words.w0 >> 1) & 0x7F;
    const Vtx* vertices = (const Vtx*)command->words.w1;

    for (uint32_t index = 0; index < count && end >= count && end - count + index < MAX_VERTEX_SLOTS; index++) {
        Project(world, partScale, &vertices[index], &slots[end - count + index]);
    }
}

static void SetRenderTile(TextureState* texture, const Gfx* command, uint8_t opcode) {
    const uint32_t w0 = (uint32_t)command->words.w0;
    const uint32_t w1 = (uint32_t)command->words.w1;

    if (((w1 >> 24) & 7) != G_TX_RENDERTILE) {
        return;
    }
    if (opcode == G_SETTILE) {
        texture->format = (w0 >> 21) & 7;
        texture->size = (w0 >> 19) & 3;
        texture->wrapT = (w1 >> 18) & 3;
        texture->wrapS = (w1 >> 8) & 3;
        return;
    }
    texture->width = (uint16_t)((((w1 >> 12) & 0xFFF) >> G_TEXTURE_IMAGE_FRAC) + 1);
    texture->height = (uint16_t)(((w1 & 0xFFF) >> G_TEXTURE_IMAGE_FRAC) + 1);
}

static void WalkDisplayList(Painter* painter, const Gfx* command, const RaymanMatrix* world, float partScale) {
    TextureState texture = { 0 };
    Corner slots[MAX_VERTEX_SLOTS] = { 0 };

    for (;; command++) {
        const uint8_t opcode = (uint8_t)(command->words.w0 >> 24);

        switch (opcode) {
            case G_ENDDL:
                return;
            case G_VTX:
                LoadVertices(command, world, partScale, slots);
                break;
            case G_TRI1:
                VisitTriangleSlots(painter, &texture, slots, (uint32_t)command->words.w0);
                break;
            case G_TRI2:
                VisitTriangleSlots(painter, &texture, slots, (uint32_t)command->words.w0);
                VisitTriangleSlots(painter, &texture, slots, (uint32_t)command->words.w1);
                break;
            case G_GEOMETRYMODE:
                texture.geometryMode =
                    (texture.geometryMode & ((uint32_t)command->words.w0 & 0xFFFFFF)) | (uint32_t)command->words.w1;
                break;
            case G_TEXTURE:
                texture.isOn = ((command->words.w0 >> 1) & 0x7F) != 0;
                break;
            case G_SETTIMG:
                texture.image = (const uint8_t*)command->words.w1;
                break;
            case G_LOADTLUT:
                texture.palette = texture.image;
                break;
            case G_LOADBLOCK:
                texture.texels = texture.image;
                break;
            case G_SETTILE:
            case G_SETTILESIZE:
                SetRenderTile(&texture, command, opcode);
                break;
            default:
                break;
        }
    }
}

static void WalkFigure(Painter* painter, const RaymanFigure* figure, const RaymanPose* pose) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        float partScale = 1.0f;
        const Gfx* displayList = RaymanModel_GetPartDisplayList(figure, pose->objectIndex[channel], &partScale);

        if (displayList != NULL) {
            WalkDisplayList(painter, displayList, &pose->world[channel], partScale);
        }
    }
}

static void FitToCanvas(Painter* painter) {
    const float width = painter->maxX - painter->minX;
    const float height = painter->maxY - painter->minY;
    const float room = CANVAS - 2.0f * MARGIN * SUPERSAMPLE;

    painter->scale = room / fmaxf(fmaxf(width, height), 1e-4f);
    painter->offsetX = CANVAS * 0.5f - (painter->minX + width * 0.5f) * painter->scale;
    painter->offsetY = CANVAS * 0.5f + (painter->minY + height * 0.5f) * painter->scale;
}

static void Downsample(const Painter* painter, uint8_t* icon) {
    for (int32_t y = 0; y < RAYMAN_ICON_SIZE; y++) {
        for (int32_t x = 0; x < RAYMAN_ICON_SIZE; x++) {
            uint32_t sums[4] = { 0 };

            for (int32_t sample = 0; sample < SUPERSAMPLE * SUPERSAMPLE; sample++) {
                const int32_t sx = x * SUPERSAMPLE + sample % SUPERSAMPLE;
                const int32_t sy = y * SUPERSAMPLE + sample / SUPERSAMPLE;
                const uint8_t* source = &painter->pixels[(sy * CANVAS + sx) * 4];

                for (int32_t channel = 0; channel < 3; channel++) {
                    sums[channel] += source[channel] * source[3] / 255;
                }
                sums[3] += source[3];
            }

            uint8_t* target = &icon[(y * RAYMAN_ICON_SIZE + x) * 4];

            for (int32_t channel = 0; channel < 3; channel++) {
                target[channel] = (sums[3] > 0) ? (uint8_t)MIN(sums[channel] * 255 / sums[3], 255) : 0;
            }
            target[3] = (uint8_t)(sums[3] / (SUPERSAMPLE * SUPERSAMPLE));
        }
    }
}

// A dark rim around the figure keeps it readable on the textbox, like the game's own item icons.
static void AddOutline(uint8_t* icon) {
    uint8_t alpha[RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE];

    for (int32_t index = 0; index < RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE; index++) {
        alpha[index] = icon[index * 4 + 3];
    }
    for (int32_t y = 0; y < RAYMAN_ICON_SIZE; y++) {
        for (int32_t x = 0; x < RAYMAN_ICON_SIZE; x++) {
            uint8_t* pixel = &icon[(y * RAYMAN_ICON_SIZE + x) * 4];
            const bool hasNeighbour = (x > 0 && alpha[y * RAYMAN_ICON_SIZE + x - 1] > 127) ||
                                      (x < RAYMAN_ICON_SIZE - 1 && alpha[y * RAYMAN_ICON_SIZE + x + 1] > 127) ||
                                      (y > 0 && alpha[(y - 1) * RAYMAN_ICON_SIZE + x] > 127) ||
                                      (y < RAYMAN_ICON_SIZE - 1 && alpha[(y + 1) * RAYMAN_ICON_SIZE + x] > 127);

            if (pixel[3] > 0 || !hasNeighbour) {
                continue;
            }
            memset(pixel, OUTLINE_SHADE, 3);
            pixel[3] = 255;
        }
    }
}

bool RaymanShellIcon_PaintFigure(const RaymanFigure* figure, const RaymanPose* pose, uint8_t* icon) {
    static Painter sPainter;
    Painter* painter = &sPainter;

    memset(painter, 0, sizeof(*painter));
    painter->isMeasuring = true;
    painter->minX = INFINITY;
    painter->minY = INFINITY;
    painter->maxX = -INFINITY;
    painter->maxY = -INFINITY;
    WalkFigure(painter, figure, pose);
    if (painter->triangleCount == 0) {
        return false;
    }
    FitToCanvas(painter);
    painter->isMeasuring = false;
    for (uint32_t index = 0; index < CANVAS * CANVAS; index++) {
        painter->depth[index] = INFINITY;
    }
    WalkFigure(painter, figure, pose);
    Downsample(painter, icon);
    AddOutline(icon);
    return true;
}
