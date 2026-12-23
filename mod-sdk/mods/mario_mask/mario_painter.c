#include "mario_painter.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "mario_render.h"

#define SUPERSAMPLES 4
#define MARGIN_SHARE 0.08f
#define NO_DEPTH (-1.0e9f)
#define RIM_SHADE 24

typedef struct Canvas {
    int32_t size;
    uint8_t* colors;
    float* depths;
} Canvas;

// How the turned model lands on the canvas.
typedef struct Fit {
    float turn[3][3];
    float middle[2];
    float scale;
    float half;
} Fit;

typedef struct Corner {
    float x;
    float y;
    float depth;
} Corner;

int32_t MarioPainter_FromMesh(const MarioMesh* mesh, MarioPaintTriangle* out, int32_t capacity) {
    const int32_t count = MIN(mesh->count / 3, capacity);

    for (int32_t triangle = 0; triangle < count; triangle++) {
        out[triangle] = (MarioPaintTriangle){ 0 };
        memcpy(out[triangle].positions, mesh->positions[triangle * 3], sizeof(out[triangle].positions));
        memcpy(out[triangle].shades, mesh->colors[triangle * 3], sizeof(out[triangle].shades));
    }
    return count;
}

int32_t MarioPainter_FromGoldMesh(const MarioMesh* mesh, MarioPaintTriangle* out, int32_t capacity) {
    const int32_t count = MarioPainter_FromMesh(mesh, out, capacity);
    const uint8_t* texture = MarioRender_GetGoldTexture();

    for (int32_t index = 0; index < count * 3 && texture != NULL; index++) {
        MarioPaintTriangle* triangle = &out[index / 3];
        const float* normal = mesh->normals[index];

        triangle->texture = texture;
        triangle->width = MARIO_GOLD_TEXTURE_WIDTH;
        triangle->height = MARIO_GOLD_TEXTURE_HEIGHT;
        triangle->uvs[index % 3][0] = (normal[0] + 1.0f) * 0.5f * (MARIO_GOLD_TEXTURE_WIDTH - 1);
        triangle->uvs[index % 3][1] = (normal[1] + 1.0f) * 0.5f * (MARIO_GOLD_TEXTURE_HEIGHT - 1);
        memset(triangle->shades[index % 3], 255, sizeof(triangle->shades[0]));
    }
    return count;
}

static Corner Turn(const Fit* fit, const float* position) {
    float turned[3];

    for (int32_t row = 0; row < 3; row++) {
        turned[row] =
            fit->turn[row][0] * position[0] + fit->turn[row][1] * position[1] + fit->turn[row][2] * position[2];
    }
    return (Corner){ (turned[0] - fit->middle[0]) * fit->scale + fit->half,
                     fit->half - (turned[1] - fit->middle[1]) * fit->scale, turned[2] };
}

static Fit MakeFit(const MarioPaintTriangle* triangles, int32_t count, MarioPaintView view, int32_t size) {
    const float cy = cosf(view.yaw);
    const float sy = sinf(view.yaw);
    const float cp = cosf(view.pitch);
    const float sp = sinf(view.pitch);
    Fit fit = {
        { { cy, 0.0f, sy }, { sp * sy, cp, -sp * cy }, { -cp * sy, sp, cp * cy } }, { 0.0f, 0.0f }, 1.0f, 0.0f
    };
    float low[2] = { INFINITY, INFINITY };
    float high[2] = { -INFINITY, -INFINITY };

    for (int32_t index = 0; index < count * 3; index++) {
        const Corner corner = Turn(&fit, triangles[index / 3].positions[index % 3]);

        low[0] = fminf(low[0], corner.x);
        high[0] = fmaxf(high[0], corner.x);
        low[1] = fminf(low[1], -corner.y);
        high[1] = fmaxf(high[1], -corner.y);
    }
    fit.middle[0] = (low[0] + high[0]) * 0.5f;
    fit.middle[1] = (low[1] + high[1]) * 0.5f;
    fit.half = size * 0.5f;
    fit.scale = size * (1.0f - MARGIN_SHARE * 2.0f) / fmaxf(fmaxf(high[0] - low[0], high[1] - low[1]), 0.001f);
    return fit;
}

static int32_t WrapTexel(float at, uint16_t length) {
    return CLAMP((int32_t)floorf(at), 0, length - 1);
}

static bool WriteColor(const float* color, uint8_t* outColor) {
    for (int32_t channel = 0; channel < 3; channel++) {
        outColor[channel] = (uint8_t)CLAMP(color[channel], 0.0f, 255.0f);
    }
    outColor[3] = 255;
    return true;
}

// False where the texture is cut out.
static bool ReadColor(const MarioPaintTriangle* triangle, const float* weights, uint8_t* outColor) {
    float shade[3] = { 0.0f, 0.0f, 0.0f };
    float uv[2] = { 0.0f, 0.0f };

    for (int32_t corner = 0; corner < 3; corner++) {
        for (int32_t channel = 0; channel < 3; channel++) {
            shade[channel] += triangle->shades[corner][channel] * weights[corner];
        }
        uv[0] += triangle->uvs[corner][0] * weights[corner];
        uv[1] += triangle->uvs[corner][1] * weights[corner];
    }
    if (triangle->texture != NULL) {
        const int32_t x = WrapTexel(uv[0], triangle->width);
        const int32_t y = WrapTexel(uv[1], triangle->height);
        const uint8_t* at = triangle->texture + (y * triangle->width + x) * 2;
        const uint16_t texel = (uint16_t)((at[0] << 8) | at[1]);

        if ((texel & 1) == 0 && !triangle->isDecal) {
            return false;
        }
        if (triangle->isDecal && (texel & 1) != 0) {
            shade[0] = shade[1] = shade[2] = 255.0f;
        }
        if (triangle->isDecal && (texel & 1) == 0) {
            return WriteColor(shade, outColor);
        }
        shade[0] *= ((texel >> 11) & 0x1F) / 31.0f;
        shade[1] *= ((texel >> 6) & 0x1F) / 31.0f;
        shade[2] *= ((texel >> 1) & 0x1F) / 31.0f;
    }
    return WriteColor(shade, outColor);
}

static float Cross(Corner a, Corner b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

static void PaintTriangle(Canvas* canvas, const Fit* fit, const MarioPaintTriangle* triangle) {
    const Corner a = Turn(fit, triangle->positions[0]);
    const Corner b = Turn(fit, triangle->positions[1]);
    const Corner c = Turn(fit, triangle->positions[2]);
    const float area = Cross(a, b, c.x, c.y);
    const int32_t left = MAX((int32_t)fminf(fminf(a.x, b.x), c.x), 0);
    const int32_t right = MIN((int32_t)fmaxf(fmaxf(a.x, b.x), c.x), canvas->size - 1);
    const int32_t top = MAX((int32_t)fminf(fminf(a.y, b.y), c.y), 0);
    const int32_t bottom = MIN((int32_t)fmaxf(fmaxf(a.y, b.y), c.y), canvas->size - 1);

    if (fabsf(area) < 0.0001f) {
        return;
    }
    for (int32_t y = top; y <= bottom; y++) {
        for (int32_t x = left; x <= right; x++) {
            const float weights[3] = { Cross(b, c, x + 0.5f, y + 0.5f) / area, Cross(c, a, x + 0.5f, y + 0.5f) / area,
                                       Cross(a, b, x + 0.5f, y + 0.5f) / area };
            const float depth = a.depth * weights[0] + b.depth * weights[1] + c.depth * weights[2];
            const int32_t at = y * canvas->size + x;

            if (weights[0] < 0.0f || weights[1] < 0.0f || weights[2] < 0.0f || depth <= canvas->depths[at]) {
                continue;
            }
            if (ReadColor(triangle, weights, &canvas->colors[at * 4])) {
                canvas->depths[at] = depth;
            }
        }
    }
}

static void Shrink(const Canvas* canvas, int32_t size, uint8_t* outPixels) {
    for (int32_t pixel = 0; pixel < size * size; pixel++) {
        uint32_t total[3] = { 0, 0, 0 };
        uint32_t covered = 0;

        for (int32_t sample = 0; sample < SUPERSAMPLES * SUPERSAMPLES; sample++) {
            const int32_t x = pixel % size * SUPERSAMPLES + sample % SUPERSAMPLES;
            const int32_t y = pixel / size * SUPERSAMPLES + sample / SUPERSAMPLES;
            const uint8_t* color = &canvas->colors[(y * canvas->size + x) * 4];

            if (color[3] == 0) {
                continue;
            }
            for (int32_t channel = 0; channel < 3; channel++) {
                total[channel] += color[channel];
            }
            covered++;
        }
        for (int32_t channel = 0; channel < 3; channel++) {
            outPixels[pixel * 4 + channel] = (covered > 0) ? (uint8_t)(total[channel] / covered) : 0;
        }
        outPixels[pixel * 4 + 3] = (uint8_t)(covered * 255 / (SUPERSAMPLES * SUPERSAMPLES));
    }
}

static bool TouchesShape(const uint8_t* alphas, int32_t size, int32_t x, int32_t y) {
    return (x > 0 && alphas[y * size + x - 1] > 127) || (x < size - 1 && alphas[y * size + x + 1] > 127) ||
           (y > 0 && alphas[(y - 1) * size + x] > 127) || (y < size - 1 && alphas[(y + 1) * size + x] > 127);
}

static void AddRim(int32_t size, uint8_t* pixels) {
    uint8_t* alphas = malloc(size * size);

    if (alphas == NULL) {
        return;
    }
    for (int32_t pixel = 0; pixel < size * size; pixel++) {
        alphas[pixel] = pixels[pixel * 4 + 3];
    }
    for (int32_t pixel = 0; pixel < size * size; pixel++) {
        if (alphas[pixel] <= 127 && TouchesShape(alphas, size, pixel % size, pixel / size)) {
            memset(&pixels[pixel * 4], RIM_SHADE, 3);
            pixels[pixel * 4 + 3] = 255;
        }
    }
    free(alphas);
}

void MarioPainter_Paint(const MarioPaintTriangle* triangles, int32_t count, MarioPaintView view, int32_t size,
                        uint8_t* outPixels) {
    const int32_t canvasSize = size * SUPERSAMPLES;
    Canvas canvas = { canvasSize, calloc(canvasSize * canvasSize, 4), malloc(canvasSize * canvasSize * sizeof(float)) };

    memset(outPixels, 0, size * size * 4);
    if (count > 0 && canvas.colors != NULL && canvas.depths != NULL) {
        const Fit fit = MakeFit(triangles, count, view, canvasSize);

        for (int32_t pixel = 0; pixel < canvasSize * canvasSize; pixel++) {
            canvas.depths[pixel] = NO_DEPTH;
        }
        for (int32_t index = 0; index < count; index++) {
            PaintTriangle(&canvas, &fit, &triangles[index]);
        }
        Shrink(&canvas, size, outPixels);
        AddRim(size, outPixels);
    }
    free(canvas.colors);
    free(canvas.depths);
}
