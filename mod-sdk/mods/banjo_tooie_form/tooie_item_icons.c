#include "tooie_item_icons.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libultraship/bridge/resourcebridge.h>

#include "bk_token_icon.h"
#include "tooie_fx.h"
#include "tooie_unlock_catalog.h"

#define ICON_SIZE TOOIE_ITEM_ICON_SIZE
#define ICON_BYTES (ICON_SIZE * ICON_SIZE * 4)
#define PATH_SIZE 96
#define RESOURCE_PREFIX "textures/banjo_tooie_form/gTooieIcon"
#define OTR_PREFIX "__OTR__"
// Banjo-Tooie's doubloon stands in for the Mumbo Token without the Banjo-Kazooie ROM.
#define SPRITE_DOUBLOON 0xB6C
// A model is painted this large and then shrunk; the margin is in these texels.
#define CANVAS_SIZE (ICON_SIZE * 4)
#define MODEL_MARGIN 6.0f
#define CUTOUT_ALPHA 0x80

typedef struct ItemIcon {
    int32_t spriteId;
    char path[PATH_SIZE];
} ItemIcon;

// One blank texture ships per sprite here, named by its id (assets/textures/banjo_tooie_form).
static ItemIcon sIcons[] = {
    { 0xB89 }, { 0xB8B },           { 0xB54 },
    { 0xBD9 }, { 0xC04 },           { 0xC02 },
    { 0xC01 }, { 0xBFF },           { 0xC05 },
    { 0xC00 }, { 0xC03 },           { 0xC09 },
    { 0xB4A }, { 0xBE7 },           { 0xB81 },
    { 0xB83 }, { 0xB84 },           { 0xB82 },
    { 0xB85 }, { 0xB4D },           { TOOIE_BK_MUMBO_TOKEN_SPRITE },
    { 0x9DA }, { TOOIE_NO_SPRITE }, { TOOIE_JIGGY_SPRITE },
    { 0xB4B }, { 0xB50 },           { 0x9C3 },
};

static void WritePath(ItemIcon* icon) {
    if (icon->path[0] != '\0') {
        return;
    }
    if (icon->spriteId == TOOIE_NO_SPRITE) {
        snprintf(icon->path, PATH_SIZE, OTR_PREFIX RESOURCE_PREFIX "GlowboTex");
        return;
    }
    if (icon->spriteId == TOOIE_BK_MUMBO_TOKEN_SPRITE) {
        snprintf(icon->path, PATH_SIZE, OTR_PREFIX RESOURCE_PREFIX "MumboTokenTex");
        return;
    }
    snprintf(icon->path, PATH_SIZE, OTR_PREFIX RESOURCE_PREFIX "%03XTex", icon->spriteId);
}

const char* TooieItemIcons_GetPath(int32_t spriteId) {
    for (size_t index = 0; index < ARRAY_COUNT(sIcons); index++) {
        if (sIcons[index].spriteId == spriteId) {
            WritePath(&sIcons[index]);
            return sIcons[index].path;
        }
    }
    return NULL;
}

// Box-filters a picture into the icon, keeping its aspect and centring it.
static void ShrinkPicture(BtTexture sprite, uint8_t* icon) {
    const float scale = (float)MAX(sprite.width, sprite.height) / ICON_SIZE;
    const float offsetX = (ICON_SIZE - sprite.width / scale) * 0.5f;
    const float offsetY = (ICON_SIZE - sprite.height / scale) * 0.5f;

    memset(icon, 0, ICON_BYTES);
    for (int32_t y = 0; y < ICON_SIZE; y++) {
        for (int32_t x = 0; x < ICON_SIZE; x++) {
            const int32_t left = (int32_t)floorf((x - offsetX) * scale);
            const int32_t top = (int32_t)floorf((y - offsetY) * scale);
            const int32_t right = MAX(left + 1, (int32_t)floorf((x + 1 - offsetX) * scale));
            const int32_t bottom = MAX(top + 1, (int32_t)floorf((y + 1 - offsetY) * scale));
            float sum[4] = { 0 };
            int32_t samples = 0;

            for (int32_t sy = MAX(top, 0); sy < MIN(bottom, (int32_t)sprite.height); sy++) {
                for (int32_t sx = MAX(left, 0); sx < MIN(right, (int32_t)sprite.width); sx++) {
                    const uint8_t* texel = &sprite.rgba[((size_t)sy * sprite.width + sx) * 4];
                    const float alpha = texel[3] / 255.0f;

                    sum[0] += texel[0] * alpha;
                    sum[1] += texel[1] * alpha;
                    sum[2] += texel[2] * alpha;
                    sum[3] += texel[3];
                    samples++;
                }
            }
            if (samples == 0 || sum[3] == 0.0f) {
                continue;
            }

            uint8_t* out = &icon[((size_t)y * ICON_SIZE + x) * 4];
            const float coverage = sum[3] / 255.0f;

            out[0] = (uint8_t)(sum[0] / coverage);
            out[1] = (uint8_t)(sum[1] / coverage);
            out[2] = (uint8_t)(sum[2] / coverage);
            out[3] = (uint8_t)(sum[3] / samples);
        }
    }
}

static bool PaintSprite(int32_t spriteId, uint8_t* icon) {
    BtTexture sprite;

    if (!bt_get_sprite(spriteId, 0, &sprite) || sprite.width == 0 || sprite.height == 0) {
        return false;
    }
    ShrinkPicture(sprite, icon);
    return true;
}

typedef struct Bounds {
    float min[2];
    float max[2];
} Bounds;

static Bounds MeasureFront(const BtMesh* mesh) {
    Bounds bounds = { { FLT_MAX, FLT_MAX }, { -FLT_MAX, -FLT_MAX } };

    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = mesh->triangles[index].vertices[corner].position;

            bounds.min[0] = fminf(bounds.min[0], position[0]);
            bounds.min[1] = fminf(bounds.min[1], position[1]);
            bounds.max[0] = fmaxf(bounds.max[0], position[0]);
            bounds.max[1] = fmaxf(bounds.max[1], position[1]);
        }
    }
    return bounds;
}

typedef struct IconCanvas {
    uint8_t rgba[CANVAS_SIZE * CANVAS_SIZE * 4];
    float depth[CANVAS_SIZE * CANVAS_SIZE];
    Bounds bounds;
    float scale;
} IconCanvas;

static void ProjectCorner(const IconCanvas* canvas, const float* position, float* outX, float* outY) {
    const float centerX = (canvas->bounds.min[0] + canvas->bounds.max[0]) * 0.5f;
    const float centerY = (canvas->bounds.min[1] + canvas->bounds.max[1]) * 0.5f;

    *outX = CANVAS_SIZE * 0.5f + (position[0] - centerX) * canvas->scale;
    *outY = CANVAS_SIZE * 0.5f - (position[1] - centerY) * canvas->scale;
}

static int32_t WrapTexel(float coordinate, uint32_t size, bool isClamped, bool isMirrored) {
    const int32_t texel = (int32_t)floorf(coordinate * size);
    const int32_t wrapped = ((texel % (int32_t)size) + (int32_t)size) % (int32_t)size;

    if (isClamped) {
        return CLAMP(texel, 0, (int32_t)size - 1);
    }
    if (isMirrored && ((texel - wrapped) / (int32_t)size) % 2 != 0) {
        return (int32_t)size - 1 - wrapped;
    }
    return wrapped;
}

static const uint8_t* FindTexel(const BtTexture* texture, float u, float v) {
    const int32_t x = WrapTexel(u, texture->width, (texture->wrapFlags & BT_TEXTURE_CLAMP_S) != 0,
                                (texture->wrapFlags & BT_TEXTURE_MIRROR_S) != 0);
    const int32_t y = WrapTexel(v, texture->height, (texture->wrapFlags & BT_TEXTURE_CLAMP_T) != 0,
                                (texture->wrapFlags & BT_TEXTURE_MIRROR_T) != 0);

    return &texture->rgba[((size_t)y * texture->width + x) * 4];
}

// Front view (+z towards the viewer): vertex colours times the texture, cut out, with the depth test.
static void RasterizeTriangle(IconCanvas* canvas, const BtMeshTriangle* triangle, const BtTexture* texture) {
    float x[3];
    float y[3];

    for (int32_t corner = 0; corner < 3; corner++) {
        ProjectCorner(canvas, triangle->vertices[corner].position, &x[corner], &y[corner]);
    }

    const float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);

    // The screen's y points down, so a triangle that faces the viewer has a negative area.
    const bool isBack = area > 0.0f && (triangle->flags & BT_MESH_DOUBLE_SIDED) == 0;

    if (fabsf(area) < FLT_EPSILON || isBack) {
        return;
    }
    for (int32_t py = 0; py < CANVAS_SIZE; py++) {
        for (int32_t px = 0; px < CANVAS_SIZE; px++) {
            const float sampleX = px + 0.5f;
            const float sampleY = py + 0.5f;
            const float w0 = ((x[1] - sampleX) * (y[2] - sampleY) - (x[2] - sampleX) * (y[1] - sampleY)) / area;
            const float w1 = ((x[2] - sampleX) * (y[0] - sampleY) - (x[0] - sampleX) * (y[2] - sampleY)) / area;
            const float w2 = 1.0f - w0 - w1;

            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) {
                continue;
            }

            const BtMeshVertex* v = triangle->vertices;
            const float depth = w0 * v[0].position[2] + w1 * v[1].position[2] + w2 * v[2].position[2];
            const size_t pixel = (size_t)py * CANVAS_SIZE + px;

            if (depth <= canvas->depth[pixel]) {
                continue;
            }

            const uint8_t* texel = NULL;

            if (texture != NULL) {
                texel = FindTexel(texture, w0 * v[0].uv[0] + w1 * v[1].uv[0] + w2 * v[2].uv[0],
                                  w0 * v[0].uv[1] + w1 * v[1].uv[1] + w2 * v[2].uv[1]);
                if (texel[3] < CUTOUT_ALPHA) {
                    continue;
                }
            }
            canvas->depth[pixel] = depth;
            for (int32_t channel = 0; channel < 3; channel++) {
                const float shade = w0 * v[0].color[channel] + w1 * v[1].color[channel] + w2 * v[2].color[channel];

                canvas->rgba[pixel * 4 + channel] =
                    (uint8_t)(CLAMP(shade, 0.0f, 1.0f) * (texel != NULL ? texel[channel] : 255));
            }
            canvas->rgba[pixel * 4 + 3] = 255;
        }
    }
}

static bool PaintModel(int32_t modelId, uint8_t* icon) {
    static IconCanvas sCanvas;
    BtMesh mesh = { 0 };
    bool isPainted = false;

    mesh.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
    mesh.capacity = (mesh.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    if (mesh.triangles != NULL && TooieFx_ReadModel(modelId, &mesh) && mesh.triangleCount > 0) {
        sCanvas.bounds = MeasureFront(&mesh);
        sCanvas.scale = (CANVAS_SIZE - 2.0f * MODEL_MARGIN) / fmaxf(sCanvas.bounds.max[0] - sCanvas.bounds.min[0],
                                                                    sCanvas.bounds.max[1] - sCanvas.bounds.min[1]);
        memset(sCanvas.rgba, 0, sizeof(sCanvas.rgba));
        for (size_t pixel = 0; pixel < CANVAS_SIZE * CANVAS_SIZE; pixel++) {
            sCanvas.depth[pixel] = -FLT_MAX;
        }
        for (uint32_t index = 0; index < mesh.triangleCount; index++) {
            const BtMeshTriangle* triangle = &mesh.triangles[index];
            BtTexture texture;
            const bool isTextured = triangle->textureIndex >= 0 &&
                                    bt_get_model_texture(modelId, (uint32_t)triangle->textureIndex, &texture) &&
                                    texture.width > 0 && texture.height > 0;

            RasterizeTriangle(&sCanvas, triangle, isTextured ? &texture : NULL);
        }
        ShrinkPicture((BtTexture){ CANVAS_SIZE, CANVAS_SIZE, 0, sCanvas.rgba }, icon);
        isPainted = true;
    }
    free(mesh.triangles);
    return isPainted;
}

bool TooieItemIcons_Paint(int32_t spriteId, uint8_t* outRgba) {
    switch (spriteId) {
        case TOOIE_NO_SPRITE:
            return PaintModel(TOOIE_GLOWBO_MODEL, outRgba);
        case TOOIE_BK_MUMBO_TOKEN_SPRITE:
            return BkTokenIcon_Paint(outRgba) || PaintSprite(SPRITE_DOUBLOON, outRgba);
        default:
            return PaintSprite(spriteId, outRgba);
    }
}

static void PaintIcon(ItemIcon* icon) {
    WritePath(icon);

    const char* resource = icon->path + strlen(OTR_PREFIX);
    uint8_t* texels = ResourceGetDataByName(resource);

    if (texels == NULL || ResourceGetTexSizeByName(resource) < ICON_BYTES) {
        return;
    }
    TooieItemIcons_Paint(icon->spriteId, texels);
}

void TooieItemIcons_PaintOnce(void) {
    static bool sArePainted = false;

    if (sArePainted || !bt_is_rom_loaded()) {
        return;
    }
    sArePainted = true;
    for (size_t index = 0; index < ARRAY_COUNT(sIcons); index++) {
        PaintIcon(&sIcons[index]);
    }
}
